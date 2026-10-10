include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(doctest)

add_executable(revealcpp_tests
    test_main.cpp
    test_slide_splitter.cpp
    test_html_renderer.cpp
    test_block_parser.cpp
    test_inline_parser.cpp
)
target_link_libraries(revealcpp_tests PRIVATE revealcpp_core doctest::doctest)
revealcpp_set_compiler_options(revealcpp_tests)

add_test(NAME revealcpp_tests COMMAND revealcpp_tests)
