cmake_minimum_required(VERSION 3.16)
project(php_compiler CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(FLEX REQUIRED)
find_package(BISON REQUIRED)

FLEX_TARGET(Lexer ${CMAKE_SOURCE_DIR}/lexer.l ${CMAKE_BINARY_DIR}/lex.yy.cpp)
BISON_TARGET(Parser ${CMAKE_SOURCE_DIR}/parser.y ${CMAKE_BINARY_DIR}/parser.tab.cpp
        DEFINES_FILE ${CMAKE_BINARY_DIR}/parser.tab.hpp)
ADD_FLEX_BISON_DEPENDENCY(Lexer Parser)

add_executable(php_compiler
        main.cpp
        core/helpers/Console.cpp
        core/helpers/Buffer.cpp
        core/nodes/DeclNode.cpp
        core/nodes/ExprNode.cpp
        core/nodes/StmtNode.cpp
        core/nodes/TreePrinter.cpp
        core/semantic/Semantic.cpp
        core/semantic/ConstantPool.cpp
        ${FLEX_Lexer_OUTPUTS}
        ${BISON_Parser_OUTPUTS}
)

target_compile_definitions(php_compiler PRIVATE
        CONSOLE_LEXER_LOG_ENABLED
        CONSOLE_PARSER_LOG_ENABLED
        CONSOLE_SEMANTIC_LOG_ENABLED
)

target_include_directories(php_compiler PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR})


add_executable(run_tests tests/run_tests.cpp)
add_dependencies(run_tests php_compiler)
target_compile_definitions(run_tests PRIVATE
        PARSER_EXE="$<TARGET_FILE:php_compiler>"
        TESTS_DIR="${CMAKE_SOURCE_DIR}/tests/parser")