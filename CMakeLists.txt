cmake_minimum_required(VERSION 3.16)

project(rx_oj LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(antlr4-cpp-runtime CONFIG REQUIRED)

set(RX_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_executable(code
    ${RX_SRC}/main.cpp

    generated/RxLexer.cpp
    generated/RxParser.cpp
    generated/RxParserBaseVisitor.cpp
    generated/RxParserVisitor.cpp

    ${RX_SRC}/AST/ASTBuilder.cpp

    ${RX_SRC}/Semantic/SemanticType.cpp
    ${RX_SRC}/Semantic/ItemChecker.cpp
    ${RX_SRC}/Semantic/BodyChecker.cpp

    ${RX_SRC}/IR/IR.cpp
    ${RX_SRC}/IR/IRGenerator.cpp
    ${RX_SRC}/IR/ASTToIR.cpp

    ${RX_SRC}/Codegen/Codegen.cpp
)

target_include_directories(code PRIVATE
    "${RX_SRC}"
    generated
)

target_link_libraries(code PRIVATE
    antlr4_cpp_runtime
    Threads::Threads
)