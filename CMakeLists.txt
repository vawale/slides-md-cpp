cmake_minimum_required(VERSION 3.28)
project(slides-md-cpp VERSION 0.1.0 LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules yet; scanning adds GCC-only flags that break clang-tidy.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Core library: pure C++, no Emscripten dependency.
add_library(slides_md_core
    src/core/attributes.cpp
    src/core/fence.cpp
    src/core/slide_splitter.cpp
    src/core/table.cpp
    src/core/block_parser.cpp
    src/core/inline_parser.cpp
    src/core/point_cloud.cpp
    src/core/html_renderer.cpp
)
target_include_directories(slides_md_core PUBLIC src)
slides_md_set_compiler_options(slides_md_core)

# Renderer-independent math (camera, matrices), also built natively for tests.
add_library(slides_md_render src/render/orbit_camera.cpp)
target_link_libraries(slides_md_render PUBLIC slides_md_core)
slides_md_set_compiler_options(slides_md_render)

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

    # C++ WebGL2 point cloud renderer, a separate module so that decks without
    # point clouds, or using another renderer, never load it. SINGLE_FILE
    # inlines the .wasm into the .js, so it can also be embedded in CLI output.
    add_executable(slides_md_webgl2
        src/render/webgl2/point_cloud_view.cpp
        src/render/webgl2/bindings.cpp
    )
    target_link_libraries(slides_md_webgl2 PRIVATE slides_md_render)
    slides_md_set_compiler_options(slides_md_webgl2)
    target_link_options(slides_md_webgl2 PRIVATE
        -lembind
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sEXPORT_NAME=createWebgl2Renderer
        -sENVIRONMENT=web
        -sALLOW_MEMORY_GROWTH=1
        -sMIN_WEBGL_VERSION=2
        -sMAX_WEBGL_VERSION=2
        -sSINGLE_FILE=1
    )
    set_target_properties(slides_md_webgl2 PROPERTIES
        SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web"
    )

    # Copy the static web shell and example decks next to the generated module.
    # One rule per file, so editing only HTML/JS/CSS/markdown still updates build/.
    # CONFIGURE_DEPENDS re-globs on each build, picking up added or removed files.
    file(GLOB web_assets LIST_DIRECTORIES false CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/web/*"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/*"
    )
    set(copied_web_assets)
    foreach(asset IN LISTS web_assets)
        cmake_path(GET asset FILENAME name)
        set(output "${CMAKE_BINARY_DIR}/web/${name}")
        add_custom_command(
            OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${asset}" "${output}"
            DEPENDS "${asset}"
            COMMENT "Copying ${name}"
        )
        list(APPEND copied_web_assets "${output}")
    endforeach()
    add_custom_target(slides_md_web_assets ALL DEPENDS ${copied_web_assets})
else()
    # Native CLI. Its web assets are compiled in with C++26 #embed.
    add_library(slides_md_cli_lib
        src/cli/assets.cpp
        src/cli/base64.cpp
        src/cli/cli_options.cpp
        src/cli/embed_assets.cpp
        src/cli/presentation.cpp
    )
    target_link_libraries(slides_md_cli_lib PUBLIC slides_md_core)
    slides_md_set_compiler_options(slides_md_cli_lib)
    target_compile_features(slides_md_cli_lib PUBLIC cxx_std_26)
    set(embedded_web_assets
        "${CMAKE_CURRENT_SOURCE_DIR}/web/theme.css"
        "${CMAKE_CURRENT_SOURCE_DIR}/web/presenter.js"
    )
    set_source_files_properties(src/cli/assets.cpp PROPERTIES OBJECT_DEPENDS "${embedded_web_assets}")

    # Content hash of the embedded files, compiled into assets.cpp so that
    # ccache and similar caches notice when they change.
    set(web_assets_hash_header "${CMAKE_BINARY_DIR}/generated/web_assets_hash.hpp")
    list(JOIN embedded_web_assets "|" embedded_web_assets_arg)
    add_custom_command(
        OUTPUT "${web_assets_hash_header}"
        COMMAND ${CMAKE_COMMAND} "-DOUTPUT=${web_assets_hash_header}" "-DINPUTS=${embedded_web_assets_arg}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WebAssetsHash.cmake"
        DEPENDS ${embedded_web_assets} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WebAssetsHash.cmake"
        COMMENT "Hashing embedded web assets"
        VERBATIM
    )
    target_sources(slides_md_cli_lib PRIVATE "${web_assets_hash_header}")
    target_include_directories(slides_md_cli_lib PRIVATE "${CMAKE_BINARY_DIR}/generated")

    add_executable(slides-md src/cli/main.cpp)
    target_link_libraries(slides-md PRIVATE slides_md_cli_lib)
    slides_md_set_compiler_options(slides-md)
    # Link the C++ runtime statically so the binary runs on systems with an
    # older libstdc++ (only glibc is needed).
    option(SLIDES_MD_STATIC_RUNTIME "Link libstdc++/libgcc statically into slides-md" OFF)
    if(SLIDES_MD_STATIC_RUNTIME AND NOT MSVC)
        target_link_options(slides-md PRIVATE -static-libstdc++ -static-libgcc)
    endif()
    install(TARGETS slides-md)

    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
