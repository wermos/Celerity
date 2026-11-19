cmake_minimum_required(VERSION 3.16)
project(Celerity)

# Sanitizers. Pass a semicolon-separated list when configuring, e.g.
#   -DCELERITY_SANITIZERS="asan;ubsan"
#   -DCELERITY_SANITIZERS=tsan
#
#   asan   AddressSanitizer: out-of-bounds accesses, use-after-free, leaks
#   ubsan  UndefinedBehaviorSanitizer: signed overflow, bad casts, NaN -> int, ...
#   tsan   ThreadSanitizer: data races (can't be combined with asan or lsan)
#   lsan   LeakSanitizer on its own (asan already includes it on Linux)
#
# They are applied to every target, including the libraries in
# utilities/libs, because ThreadSanitizer in particular needs the whole
# program instrumented to avoid false positives.
set(CELERITY_SANITIZERS "" CACHE STRING
    "Sanitizers to build with: any of asan, ubsan, tsan, lsan (semicolon-separated)")

if(CELERITY_SANITIZERS)
    # Map our names to the compiler's -fsanitize= names.
    set(_celerity_sanitizer_flags "")
    foreach(_san IN LISTS CELERITY_SANITIZERS)
        if(_san STREQUAL "asan")
            list(APPEND _celerity_sanitizer_flags address)
        elseif(_san STREQUAL "ubsan")
            list(APPEND _celerity_sanitizer_flags undefined)
        elseif(_san STREQUAL "tsan")
            list(APPEND _celerity_sanitizer_flags thread)
        elseif(_san STREQUAL "lsan")
            list(APPEND _celerity_sanitizer_flags leak)
        else()
            message(FATAL_ERROR
                "Unknown sanitizer '${_san}' in CELERITY_SANITIZERS. "
                "Use any of: asan, ubsan, tsan, lsan.")
        endif()
    endforeach()

    if("tsan" IN_LIST CELERITY_SANITIZERS AND
       ("asan" IN_LIST CELERITY_SANITIZERS OR "lsan" IN_LIST CELERITY_SANITIZERS))
        message(FATAL_ERROR
            "tsan can't be combined with asan or lsan; use separate builds.")
    endif()

    if(MSVC)
        # MSVC (and clang-cl) only support AddressSanitizer.
        if(NOT CELERITY_SANITIZERS STREQUAL "asan")
            message(FATAL_ERROR "MSVC only supports CELERITY_SANITIZERS=asan.")
        endif()
        add_compile_options(/fsanitize=address /Zi)
    else()
        list(JOIN _celerity_sanitizer_flags "," _celerity_sanitizer_flags)
        # Frame pointers and debug info give readable stack traces in reports.
        add_compile_options(-fsanitize=${_celerity_sanitizer_flags}
                            -fno-omit-frame-pointer -g)
        add_link_options(-fsanitize=${_celerity_sanitizer_flags})
    endif()
    message(STATUS "Celerity: building with sanitizers: ${CELERITY_SANITIZERS}")
endif()

add_subdirectory(Celerity)

option(CELERITY_BUILD_TESTS "Build the Celerity unit tests" ON)
if(CELERITY_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
