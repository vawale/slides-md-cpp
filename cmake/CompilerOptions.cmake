# Compiler options shared by all slides-md-cpp targets.
# Third-party targets must NOT use this; it is applied per target via
# slides_md_set_compiler_options(<target>).

option(SLIDES_MD_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(SLIDES_MD_ENABLE_ASAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

function(slides_md_set_compiler_options target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        if(SLIDES_MD_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
        if(SLIDES_MD_ENABLE_ASAN)
            target_compile_options(${target} PRIVATE /fsanitize=address)
        endif()
        return()
    endif()

    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Woverloaded-virtual
        -Wnull-dereference
        -Wimplicit-fallthrough
    )

    # Clang's Safe Buffers model (https://clang.llvm.org/docs/SafeBuffers.html):
    # forbid raw pointer arithmetic / unchecked buffer access in our code.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE
            -Wunsafe-buffer-usage
            -Wunsafe-buffer-usage-in-container
            -Wunsafe-buffer-usage-in-unique-ptr-array-access
            -Wunsafe-buffer-usage-in-libc-call
        )
    endif()

    if(SLIDES_MD_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()

    if(SLIDES_MD_ENABLE_ASAN)
        set(_sanitizers -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_compile_options(${target} PRIVATE ${_sanitizers})
        target_link_options(${target} PUBLIC ${_sanitizers})
    endif()
endfunction()
