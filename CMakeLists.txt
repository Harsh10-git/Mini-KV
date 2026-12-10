cmake_minimum_required(VERSION 3.14)
project(MiniKV LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC) 
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(kvstore src/store.cpp)
target_include_directories(kvstore PUBLIC src)

add_executable(minikv src/main.cpp)
target_link_libraries(minikv PRIVATE kvstore)

enable_testing()
add_executable(kv_tests tests/tests.cpp)
target_link_libraries(kv_tests PRIVATE kvstore)
add_test(NAME kv_tests COMMAND kv_tests)