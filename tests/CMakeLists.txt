include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(doctest)

add_executable(slides_md_tests
    test_main.cpp
    test_slide_splitter.cpp
    test_html_renderer.cpp
    test_block_parser.cpp
    test_inline_parser.cpp
)
target_link_libraries(slides_md_tests PRIVATE slides_md_core doctest::doctest)
slides_md_set_compiler_options(slides_md_tests)

add_test(NAME slides_md_tests COMMAND slides_md_tests)
