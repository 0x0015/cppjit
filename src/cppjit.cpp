#include "cppjit.hpp"
#include <string>
#include <iostream>
#include <memory>
#include <sstream>

#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Basic/TargetInfo.h"
#include "clang/CodeGen/CodeGenAction.h"
#include "clang/Lex/PreprocessorOptions.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/ExecutionEngine/Orc/LLJIT.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/IntrusiveRefCntPtr.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/ExecutionEngine/Orc/ThreadSafeModule.h"

cppjit::cppjit(){
	errorPrint = [](const std::string& str){
		llvm::errs()<<str<<"\n";
	};
}

struct cppjit::internalStructs{
	std::unique_ptr<clang::TextDiagnosticPrinter> textDiagPrinter;
	clang::CompilerInstance clang;
	std::unique_ptr<llvm::orc::LLJIT> jit;
};

bool cppjit::initialize(){
	llvm::InitializeNativeTarget();
	llvm::InitializeNativeTargetAsmPrinter();
	llvm::InitializeNativeTargetAsmParser();

	return true;
}

bool cppjit::tryCompile(const std::string& source, const std::vector<std::string>& funcNames){
	internals = std::make_shared<internalStructs>();
	clang::DiagnosticOptions diagOpts;
	compilerOutput.clear();
	llvm::raw_string_ostream rawOstream(compilerOutput);
	internals->textDiagPrinter = std::make_unique<clang::TextDiagnosticPrinter>(rawOstream, diagOpts);

	llvm::IntrusiveRefCntPtr<clang::DiagnosticIDs> pDiagIDs = llvm::makeIntrusiveRefCnt<clang::DiagnosticIDs>();
	clang::DiagnosticsEngine DE(pDiagIDs, diagOpts, internals->textDiagPrinter.get(), false);

	std::vector<const char *> args = {"-O3", 
	    "-std=c++20",
	    "-nostdinc++",
	    "main.cpp"};


	auto& CI = internals->clang.getInvocation();
	clang::CompilerInvocation::CreateFromArgs(CI, args, DE);

	auto& langOpts = CI.getLangOpts();
	langOpts.CPlusPlus = true;
	langOpts.CPlusPlus20 = true;

	CI.getTargetOpts().Triple = llvm::sys::getProcessTriple();

	CI.getFrontendOpts().Inputs.clear();
	CI.getFrontendOpts().Inputs.push_back(clang::FrontendInputFile{"main.cpp", clang::InputKind{clang::Language::CXX}});

	internals->clang.createFileManager();
	internals->clang.createDiagnostics(internals->clang.getFileManager().getVirtualFileSystem(), internals->textDiagPrinter.get(), false);
	internals->clang.createSourceManager(internals->clang.getFileManager());

	clang::TargetOptions& targetOptions = internals->clang.getInvocation().getTargetOpts();
	auto *pTI = clang::TargetInfo::CreateTargetInfo(internals->clang.getDiagnostics(), targetOptions);
	internals->clang.setTarget(pTI);

	auto buffer = llvm::MemoryBuffer::getMemBuffer(source);
	CI.getPreprocessorOpts().addRemappedFile("main.cpp", buffer.release());

	clang::EmitCodeGenOnlyAction compilerAction;
	if(!internals->clang.ExecuteAction(compilerAction)){
		errorPrint("Clang failed to emit IR");
		return false;
	}

	auto ir_module = compilerAction.takeModule();
	if(!ir_module){
		errorPrint("Clang failed to emit IR");
		return false;
	}
	auto ctx = std::unique_ptr<llvm::LLVMContext> (compilerAction.takeLLVMContext());

	auto jit_try = llvm::orc::LLJITBuilder().create();
	if(auto jiterror = jit_try.takeError()){
		std::cerr << "Failed to build JIT : " << toString(std::move(jiterror)) << std::endl;
		return false;
	}
	internals->jit = std::move(jit_try.get());

	llvm::orc::SymbolMap symMap;
	for(const auto& [funcName, ptr] : hostFunctionsAddedToJIT){
		symMap[internals->jit->mangleAndIntern(funcName)] = llvm::orc::ExecutorSymbolDef(llvm::orc::ExecutorAddr((uint64_t)ptr), llvm::JITSymbolFlags::Exported);
			//llvm::JITEvaluatedSymbol(llvm::pointerToJITTargetAddress(&ptr), llvm::JITSymbolFlags::Exported);
	}
	if(auto err = internals->jit->getMainJITDylib().define(llvm::orc::absoluteSymbols(std::move(symMap)))){
		errorPrint("Error registering host symbols");
		return false;
	}

	if(auto err = internals->jit->addIRModule(llvm::orc::ThreadSafeModule(std::move(ir_module), llvm::orc::ThreadSafeContext(std::move(ctx))))){
		errorPrint(llvm::toString(std::move(err)));
		return false;
	}

	for(const auto& funcName : funcNames){
		auto entryLookup = internals->jit->lookup(funcName);
		if(!entryLookup){
			errorPrint("Error: jit could not lookup symbol " + funcName);
			return false;
		}
		auto entry = std::move(entryLookup).get();
		opaqueFuncPtrs[funcName] = (void*)entry.toPtr<void(*)()>();
	}

	return true;
}

