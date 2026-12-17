
cmake_minimum_required(VERSION 3.21)
project(xero LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

set(XERO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

find_package(LLVM REQUIRED CONFIG)
llvm_map_components_to_libnames(XERO_LLVM_LIBS
    core support native passes scalaropts vectorize ipo aggressiveinstcombine analysis
)

add_executable(xero
    xero.cpp

    context/context.cpp
    context/deps/deps.cpp

    lexer/lexer.cpp

    parser/parser.cpp
    parser/rule.cpp

    sema/defs/fn.cpp
    sema/defs/type.cpp
    sema/defs/type_init.cpp
    sema/builtin.cpp
    sema/analyzer/analyzer.cpp
    sema/analyzer/utility.cpp
    
    xcompiler/defs/fn.cpp
    xcompiler/defs/type.cpp
    xcompiler/defs/types_init/bool.cpp
    xcompiler/defs/types_init/number.cpp
    xcompiler/defs/types_init/char.cpp
    xcompiler/defs/types_init/string.cpp
    xcompiler/defs/types_init/array.cpp
    xcompiler/defs/types_init/range.cpp
    xcompiler/defs/types_init/struct.cpp
    xcompiler/defs/types_init/tuple.cpp
    xcompiler/defs/types_init/enum.cpp
    xcompiler/defs/types_init/mem.cpp
    xcompiler/builtin.cpp
    xcompiler/ir/utility.cpp
    xcompiler/ir/gen.cpp
    xcompiler/optimizer/optimizer.cpp
    xcompiler/backend/backend.cpp
)

target_include_directories(xero PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(xero SYSTEM PRIVATE
    ${XERO_ROOT}
    ${LLVM_INCLUDE_DIRS}
)
target_link_libraries(xero PRIVATE ${XERO_LLVM_LIBS} ${LLVM_SYSTEM_LIBS})
target_compile_options(xero PRIVATE
    $<$<CONFIG:Debug>:   -g  -Wall -Wextra  -Werror>
    $<$<CONFIG:Release>: -O3 -flto -s -Wall -Wextra -Werror>
)
target_link_options(xero PRIVATE
    $<$<CONFIG:Release>: -flto -s>
)
