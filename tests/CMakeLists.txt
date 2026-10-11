include(FetchContent)
# Download a release archive rather than a git clone: faster, checksum-verified,
# and no read-only .git objects that make deleting build/ prompt for confirmation.
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
)
FetchContent_MakeAvailable(doctest)

add_executable(slides_md_tests
    test_main.cpp
    test_slide_splitter.cpp
    test_html_renderer.cpp
    test_block_parser.cpp
    test_inline_parser.cpp
    test_containers.cpp
    test_tables.cpp
    test_cli.cpp
    test_point_cloud.cpp
    test_orbit_camera.cpp
)
target_link_libraries(slides_md_tests PRIVATE slides_md_cli_lib slides_md_render doctest::doctest)
slides_md_set_compiler_options(slides_md_tests)

add_test(NAME slides_md_tests COMMAND slides_md_tests)
