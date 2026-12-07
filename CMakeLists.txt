cmake_minimum_required(VERSION 3.20)

project(toysh LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(toysh
    src/main.cpp
    src/parser.cpp
    src/sig_handler.cpp
    src/exec.cpp
    src/builtin.cpp
    src/lexer.cpp
    src/jobs.cpp
    src/shell.cpp
)

target_include_directories(toysh
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)   