cmake_minimum_required(VERSION 3.20)
project(cppjit LANGUAGES C CXX)

option(CPPJIT_BUILD_SHARED "Build as shared lib" OFF)

if (NOT CPPJIT_LLVM_ROOT)
    if (WIN32)
        set(CPPJIT_LLVM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/clang_bins/win")
    else()
        set(CPPJIT_LLVM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/clang_bins/linux")
    endif()
endif()

message(STATUS "Using LLVM from: ${CPPJIT_LLVM_ROOT}")

list(APPEND CMAKE_PREFIX_PATH
    "${CPPJIT_LLVM_ROOT}"
    "${CPPJIT_LLVM_ROOT}/lib/cmake/llvm"
    "${CPPJIT_LLVM_ROOT}/lib/cmake/clang"
)

set(LLVM_DIR "${CPPJIT_LLVM_ROOT}/lib/cmake/llvm")
set(Clang_DIR "${CPPJIT_LLVM_ROOT}/lib/cmake/clang")

find_package(LLVM REQUIRED CONFIG)
find_package(Clang REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Found Clang ${Clang_PACKAGE_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CPPJIT_BUILD_SHARED)
	add_library(cppjit SHARED)
else()
	add_library(cppjit STATIC)
endif()

target_sources(cppjit PRIVATE src/cppjit.cpp)

target_include_directories(cppjit PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}/src
        ${LLVM_INCLUDE_DIRS}
        ${CLANG_INCLUDE_DIRS}
)

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND "${LLVM_DEFINITIONS}")

target_compile_options(cppjit
    PRIVATE
        ${LLVM_DEFINITIONS_LIST}
)

set_target_properties(cppjit PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_options(cppjit PRIVATE
    "LINKER:--exclude-libs,ALL"
)

if(WIN32)
target_link_options(cppjit PRIVATE
    "LINKER:--export-all-symbols"
)
endif()

target_link_libraries(cppjit
    PUBLIC
    	LLVMCore
        LLVMOrcJIT
        LLVMExecutionEngine
        LLVMRuntimeDyld
        LLVMSupport
        LLVMTarget
        LLVMX86CodeGen
        LLVMX86AsmParser
        LLVMX86Desc
        LLVMX86Info
	LLVMTargetParser

        clangFrontend
        clangDriver
        clangSerialization
        clangParse
        clangSema
        clangAnalysis
        clangEdit
        clangAST
        clangLex
        clangBasic
        clangCodeGen
)


