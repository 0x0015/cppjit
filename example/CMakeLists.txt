cmake_minimum_required(VERSION 3.20)

project(cppjit_example LANGUAGES CXX)

add_subdirectory(.. cppjit-build)

add_executable(cppjit_example main.cpp)

target_link_libraries(cppjit_example PRIVATE cppjit)

set_target_properties(cppjit_example PROPERTIES 
	CXX_STANDARD 20
	CXX_STANDARD_REQUIRED ON
)


