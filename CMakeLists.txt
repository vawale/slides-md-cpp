cmake_minimum_required(VERSION 3.28)
project(reveal-cpp VERSION 0.1.0 LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules yet; scanning adds GCC-only flags that break clang-tidy.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Core library: pure C++, no Emscripten dependency.
add_library(revealcpp_core
    src/core/slide_splitter.cpp
    src/core/block_parser.cpp
    src/core/inline_parser.cpp
    src/core/html_renderer.cpp
)
target_include_directories(revealcpp_core PUBLIC src)
revealcpp_set_compiler_options(revealcpp_core)

if(EMSCRIPTEN)
    add_executable(revealcpp src/wasm/bindings.cpp)
    target_link_libraries(revealcpp PRIVATE revealcpp_core)
    revealcpp_set_compiler_options(revealcpp)
    target_link_options(revealcpp PRIVATE
        -lembind
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sEXPORT_NAME=createRevealCpp
        -sENVIRONMENT=web
        -sALLOW_MEMORY_GROWTH=1
    )
    set_target_properties(revealcpp PROPERTIES
        SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web"
    )
    # Copy static web shell + examples next to the generated module.
    add_custom_command(TARGET revealcpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/web" "${CMAKE_BINARY_DIR}/web"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/examples" "${CMAKE_BINARY_DIR}/web"
    )
else()
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
