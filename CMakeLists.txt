cmake_minimum_required(VERSION 3.28)
project(slides-md-cpp VERSION 0.1.0 LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules yet; scanning adds GCC-only flags that break clang-tidy.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Core library: pure C++, no Emscripten dependency.
add_library(slides_md_core
    src/core/fence.cpp
    src/core/slide_splitter.cpp
    src/core/block_parser.cpp
    src/core/inline_parser.cpp
    src/core/html_renderer.cpp
)
target_include_directories(slides_md_core PUBLIC src)
slides_md_set_compiler_options(slides_md_core)

if(EMSCRIPTEN)
    add_executable(slides_md src/wasm/bindings.cpp)
    target_link_libraries(slides_md PRIVATE slides_md_core)
    slides_md_set_compiler_options(slides_md)
    target_link_options(slides_md PRIVATE
        -lembind
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sEXPORT_NAME=createSlidesMd
        -sENVIRONMENT=web
        -sALLOW_MEMORY_GROWTH=1
    )
    set_target_properties(slides_md PROPERTIES
        SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web"
    )
    # Copy static web shell + examples next to the generated module.
    add_custom_command(TARGET slides_md POST_BUILD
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
