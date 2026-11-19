cmake_minimum_required(VERSION 3.16)

# set the project name
project(stb_image VERSION 1.18)

# Download stb at configure time instead of vendoring it. stb has no
# releases, so it is pinned to a commit, and the archive's hash is checked
# so a changed upstream tarball can't slip in unnoticed.
#
# To bump: pick a new commit from https://github.com/nothings/stb/commits,
# update STB_COMMIT, and replace the hash with the output of
#   curl -sL https://github.com/nothings/stb/archive/<commit>.tar.gz | sha256sum
#
# To build offline against an existing checkout, configure with
#   -DFETCHCONTENT_SOURCE_DIR_STB=/path/to/stb
set(STB_COMMIT 9600522de53973336fa033a289858a4354cbb04c)

# Use the extraction time as the timestamp of downloaded files, so that
# changing STB_COMMIT reliably triggers a rebuild.
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include(FetchContent)
FetchContent_Declare(
    stb
    URL https://github.com/nothings/stb/archive/${STB_COMMIT}.tar.gz
    URL_HASH SHA256=8546b1281cf61e4b5229e9eb05055d765f1b076f6ba03aab377df09a20fb613b
)
# stb has no CMakeLists.txt, so this only downloads and extracts it.
FetchContent_MakeAvailable(stb)

add_library(stb_image INTERFACE)

# This directory provides stb_image_library.hpp (which compiles the
# stb_image_write implementation); the fetched sources provide the stb
# headers themselves. SYSTEM keeps stb's own warnings out of our builds.
target_include_directories(stb_image INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(stb_image SYSTEM INTERFACE ${stb_SOURCE_DIR})
