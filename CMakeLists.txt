cmake_minimum_required(VERSION 3.16)
project(Celerity)

add_subdirectory(Celerity)

option(CELERITY_BUILD_TESTS "Build the Celerity unit tests" ON)
if(CELERITY_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
