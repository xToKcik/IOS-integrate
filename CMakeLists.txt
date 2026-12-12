cmake_minimum_required(VERSION 3.24)
project(sampmobile_ios LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(sampmobile_ios SHARED
    src/loader.cpp
)
target_include_directories(sampmobile_ios PRIVATE src)
target_compile_options(sampmobile_ios PRIVATE -fvisibility=hidden -Wall -Wextra)
set_target_properties(sampmobile_ios PROPERTIES
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO"
)
