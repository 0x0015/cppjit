#include "cppjit.hpp"
#include <iostream>

int main(){
	const std::string source = 
	        "extern \"C\" int add(int a, int b) {\n"
	        "    return a+b;\n"
	        "}";

	//please error check these values
	cppjit jit;
	jit.initialize();
	jit.tryCompile(source, {"add"});
	std::cout<<"3+4="<<*jit.run<int, int, int>("add", 3, 4)<<std::endl;

	cppjit jit2;
	jit2.initialize();
	jit2.addHostFunctionToJit("print", [](const char* str){std::cout<<str;});
	const std::string source2 = 
	        "extern \"C\" void print(const char*);"
	        "extern \"C\" void run(){\n"
	        "    print(\"Hello World!\\n\");\n"
	        "}";
	jit2.tryCompile(source2);
	jit2.run("run");
}

