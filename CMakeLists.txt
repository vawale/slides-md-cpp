cmake_minimum_required(VERSION 3.28)
project(slides-md-cpp VERSION 0.2.0 LANGUAGES CXX)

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
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/highlight.js/*"
    )
    set(web_pages ${web_assets})
    list(FILTER web_pages INCLUDE REGEX "\\.html$")
    list(REMOVE_ITEM web_assets ${web_pages})
    set(copied_web_assets)
    foreach(asset IN LISTS web_assets)
        cmake_path(GET asset FILENAME name)
        if(name STREQUAL "LICENSE")
            set(name "highlight.js-LICENSE")
        endif()
        set(output "${CMAKE_BINARY_DIR}/web/${name}")
        add_custom_command(
            OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${asset}" "${output}"
            DEPENDS "${asset}"
            COMMENT "Copying ${name}"
        )
        list(APPEND copied_web_assets "${output}")
    endforeach()
    # The pages refer to the assets by version, so they are written last.
    set(versioned_assets
        ${copied_web_assets}
        "${CMAKE_BINARY_DIR}/web/slides_md.js"
        "${CMAKE_BINARY_DIR}/web/slides_md.wasm"
        "${CMAKE_BINARY_DIR}/web/slides_md_webgl2.js"
    )
    list(JOIN versioned_assets "|" versioned_assets_arg)
    set(version_script "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VersionWebPage.cmake")
    set(versioned_pages)
    foreach(page IN LISTS web_pages)
        cmake_path(GET page FILENAME name)
        set(output "${CMAKE_BINARY_DIR}/web/${name}")
        add_custom_command(
            OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${page}" "-DOUTPUT=${output}" "-DASSETS=${versioned_assets_arg}"
                    -P "${version_script}"
            DEPENDS "${page}" "${version_script}" ${copied_web_assets} slides_md slides_md_webgl2
            COMMENT "Versioning ${name}"
            VERBATIM
        )
        list(APPEND versioned_pages "${output}")
    endforeach()
    add_custom_target(slides_md_web_assets ALL DEPENDS ${copied_web_assets} ${versioned_pages})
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
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/highlight.js/highlight.min.js"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/highlight.js/cmake.min.js"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/highlight.js/github-dark.min.css"
    )

    # Point cloud renderers built into the CLI. three.js is loaded from a CDN
    # by the generated page, so it costs nothing here; webgl2 embeds the C++
    # renderer compiled with Emscripten, which this native build runs as a
    # nested build of this project (or takes prebuilt, see SLIDES_MD_WEBGL2_JS).
    set(SLIDES_MD_CLI_RENDERERS "threejs;webgl2" CACHE STRING
        "Point cloud renderers built into slides-md (threejs, webgl2)")
    set(SLIDES_MD_WEBGL2_JS "" CACHE FILEPATH
        "Prebuilt slides_md_webgl2.js to embed; empty builds it with Emscripten ($EMSDK)")
    if("webgl2" IN_LIST SLIDES_MD_CLI_RENDERERS)
        if(SLIDES_MD_WEBGL2_JS)
            set(webgl2_js "${SLIDES_MD_WEBGL2_JS}")
        else()
            if(NOT DEFINED ENV{EMSDK})
                message(FATAL_ERROR
                    "The webgl2 renderer needs Emscripten: source emsdk_env.sh, pass a prebuilt "
                    "-DSLIDES_MD_WEBGL2_JS=<path>, or build without it: -DSLIDES_MD_CLI_RENDERERS=threejs")
            endif()
            include(ExternalProject)
            set(webgl2_build_dir "${CMAKE_BINARY_DIR}/webgl2")
            set(webgl2_js "${webgl2_build_dir}/web/slides_md_webgl2.js")
            ExternalProject_Add(slides_md_webgl2_build
                SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
                BINARY_DIR "${webgl2_build_dir}"
                CMAKE_ARGS
                    "-DCMAKE_TOOLCHAIN_FILE=$ENV{EMSDK}/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake"
                    -DCMAKE_BUILD_TYPE=Release
                    "-DSLIDES_MD_WARNINGS_AS_ERRORS=${SLIDES_MD_WARNINGS_AS_ERRORS}"
                    "-DSLIDES_MD_ENABLE_WARNINGS=${SLIDES_MD_ENABLE_WARNINGS}"
                BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target slides_md_webgl2
                INSTALL_COMMAND ""
                BUILD_ALWAYS ON # its own build decides what is out of date
                BUILD_BYPRODUCTS "${webgl2_js}"
            )
        endif()
        list(APPEND embedded_web_assets "${webgl2_js}")
    endif()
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
    if(webgl2_js)
        cmake_path(GET webgl2_js PARENT_PATH webgl2_dir)
        target_compile_definitions(slides_md_cli_lib PRIVATE SLIDES_MD_WITH_WEBGL2=1)
        target_compile_options(slides_md_cli_lib PRIVATE "--embed-dir=${webgl2_dir}")
        if(TARGET slides_md_webgl2_build)
            add_dependencies(slides_md_cli_lib slides_md_webgl2_build)
        endif()
    endif()
    target_include_directories(slides_md_cli_lib PRIVATE "${CMAKE_BINARY_DIR}/generated")

    add_executable(slides-md src/cli/main.cpp)
    target_link_libraries(slides-md PRIVATE slides_md_cli_lib)
    target_compile_definitions(slides-md PRIVATE "SLIDES_MD_VERSION=\"${PROJECT_VERSION}\"")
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
