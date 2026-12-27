#pragma once
#include <memory>
#include <string>
#include <optional>
#include <vector>
#include <unordered_map>
#include <functional>

#ifdef cppjit_EXPORTS
#define CPPJITAPI __declspec(dllexport)
#else
#define CPPJITAPI 
#endif

namespace cppjit_impl{
	template<typename Ret, typename... Args> using FuncPtr = Ret(*)(Args...);
	template<typename T> struct run_ret_type_t{
		using type = std::optional<T>;
	};
	template<> struct run_ret_type_t<void>{
		using type = bool;
	};
}

class CPPJITAPI cppjit{
public:
	cppjit();
	std::function<void(const std::string&)> errorPrint;
	std::string compilerOutput;
	struct internalStructs;
	std::shared_ptr<internalStructs> internals;
	bool initialize();
	bool tryCompile(const std::string& source, const std::vector<std::string>& funcNames = {"run"} /*cannot be main - that is taken*/);
	std::unordered_map<std::string, void*> opaqueFuncPtrs;
	template<typename Ret = void, typename...Args> typename cppjit_impl::run_ret_type_t<Ret>::type run(const std::string& funcName, const Args&... args){
		auto iter = opaqueFuncPtrs.find(funcName);
		if(iter == opaqueFuncPtrs.end()){
			if constexpr(std::is_same_v<Ret, void>){
				return false;
			}else{
				return std::nullopt;
			}
		}
		void* kernelPtr = iter->second;
		if(!kernelPtr){
			if constexpr(std::is_same_v<Ret, void>){
				return false;
			}else{
				return std::nullopt;
			}
		}
		cppjit_impl::FuncPtr<Ret, Args...> kernel = (cppjit_impl::FuncPtr<Ret, Args...>)kernelPtr;
		if constexpr(std::is_same_v<Ret, void>){
			kernel(args...);
			return true;
		}else{
			return kernel(args...);
		}
	}
	std::unordered_map<std::string, void*> hostFunctionsAddedToJIT;

	//must be called BEFORE tryCompile
	template<typename Ret, typename...Args> void addHostFunctionToJit(const std::string& funcName, cppjit_impl::FuncPtr<Ret, Args...> func){
		hostFunctionsAddedToJIT[funcName] = (void*)func;
	}
	template<typename Func> void addHostFunctionToJit(const std::string& funcName, Func func){
		hostFunctionsAddedToJIT[funcName] = (void*)(+func);
	}
};

