# Unit tests for the math backend (vec3, ray, color and the shared utility
# helpers). Uses the GoogleTest submodule in utilities/libs/googletest.

# Keep GoogleTest's own targets out of `install` and, on MSVC, make it use the
# same CRT as the rest of the project.
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

add_subdirectory(${PROJECT_SOURCE_DIR}/utilities/libs/googletest
                 ${CMAKE_BINARY_DIR}/googletest EXCLUDE_FROM_ALL)

add_executable(math_tests
    math/vec3_test.cxx
    math/vec3_constexpr_test.cxx
    math/vec3_random_test.cxx
    math/ray_test.cxx
    math/color_test.cxx
    math/utility_test.cxx
)

target_compile_features(math_tests PRIVATE cxx_std_20)
target_include_directories(math_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/Celerity/include
)
target_link_libraries(math_tests PRIVATE utilities GTest::gtest_main)

# vec3.hpp uses SSE4.1 intrinsics (_mm_dp_ps), so the tests need the same ISA
# flags the renderer is built with (see Celerity/CMakeLists.txt).
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR CMAKE_COMPILER_IS_GNUCXX)
    target_compile_options(math_tests PRIVATE -march=native -Wall -Wextra)
endif()

include(GoogleTest)
gtest_discover_tests(math_tests)
