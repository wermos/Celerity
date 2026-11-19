Celerity 
====
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT) [![Windows](https://github.com/wermos/Celerity/actions/workflows/windows.yml/badge.svg)](https://github.com/wermos/Celerity/actions/workflows/windows.yml) [![Linux](https://github.com/wermos/Celerity/actions/workflows/linux.yml/badge.svg)](https://github.com/wermos/Celerity/actions/workflows/linux.yml)

A multi-threaded ray-tracing engine in C++20, written using [this book](https://raytracing.github.io/books/RayTracingInOneWeekend.html) for inspiration and the theory behind the ideas.

![The current rendered scene](assets/images/pic.png)

*A 1920×1080p scene with 487 spheres, and 500 samples per pixel.*

The above picture was rendered on my machine, which has an i5-1135G7 processor with 4 cores (with SMT, so 8 logical cores). It took 36 mins 13 secs to render the image.

# Building the Project

## Pre-Requisites

1. A C++20 compiler. These are the ones CI builds with:

    | Platform | Compilers |
    |----------|-----------|
    | Linux    | GCC 15 and 16, Clang 22 and 23 |
    | Windows  | MSVC v145 (Visual Studio 2026) and v143 (Visual Studio 2022 17.14), clang-cl 23 |

    Older compilers may work, but aren't tested.
2. CMake 3.16 or newer.
3. Git, to fetch the submodules.
4. An internet connection the first time you configure: CMake downloads [stb](https://github.com/nothings/stb) itself (see [Dependencies](#dependencies)).
5. An x86-64 CPU with SSE4.1. The vector math uses SSE intrinsics, and GCC/Clang builds use `-march=native`, so a binary is tuned for (and may only run on) the CPU it was built on.

## Instructions
1. Clone the repository, including its submodules:
    ```bash
    git clone --recursive https://github.com/wermos/Celerity.git
    ```
    If you already cloned it without `--recursive`, run `git submodule update --init` inside the repository.
2. Configure the project with CMake:
    ```bash
    cmake -S. -Bbuild -DCMAKE_BUILD_TYPE=Release
    ```
    - Use `Release` unless you are debugging. Without a build type, single-configuration generators (Makefiles, Ninja) produce an unoptimized build, which renders many times slower. The other choices are `Debug`, `RelWithDebInfo` and `MinSizeRel`.
    - On Linux, CMake uses Makefiles by default; add `-G Ninja` to use Ninja instead.
    - On Windows, CMake picks the newest Visual Studio it finds. To choose one explicitly, add `-G "Visual Studio 18 2026"` or `-G "Visual Studio 17 2022"`. Add `-T v143` to build with the VS 2022 toolset from VS 2026 (if that component is installed), or `-T ClangCL` to use clang-cl. Visual Studio generators ignore `CMAKE_BUILD_TYPE`; pick the configuration when building instead (next step).
    - For more help, see the [CMake generator docs](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html).
3. Build:
    ```bash
    cmake --build build --parallel                   # Makefiles / Ninja
    cmake --build build --config Release --parallel  # Visual Studio
    ```
4. Run the executable from the directory you want the images in:
    - Linux: `build/Celerity/Celerity`
    - Windows (Visual Studio generators): `build\Celerity\Release\Celerity.exe` (or `Debug\`, and so on)
5. The program writes the render as `pic.png`, `pic.jpg` and `pic.ppm` to the current working directory.

## Running the Tests

The math backend (`vec3`, `ray`, `color`, and the helpers in `Celerity/include/shared/utility.hpp`) has a GoogleTest suite in `tests/`. It is built by default; pass `-DCELERITY_BUILD_TESTS=OFF` when configuring to skip it.

```bash
cmake --build build --target math_tests
ctest --test-dir build --output-on-failure                # Makefiles / Ninja
ctest --test-dir build -C Release --output-on-failure     # Visual Studio
```

Tests whose comments start with `KNOWN BUG` or `KNOWN ISSUE` describe the correct behavior and fail until the corresponding defect is fixed.

# Dependencies

| Library | Used for | How it's pulled in |
|---------|----------|--------------------|
| [spdlog](https://github.com/gabime/spdlog) | Logging | Git submodule in `utilities/libs/spdlog` |
| [GoogleTest](https://github.com/google/googletest) | Unit tests | Git submodule in `utilities/libs/googletest` |
| [stb](https://github.com/nothings/stb) (`stb_image_write.h`) | Writing PNG/JPG images | Downloaded by CMake at configure time, pinned to a commit and checked against a SHA-256 hash (`utilities/libs/stb/CMakeLists.txt`) |

To build offline with stb already on disk, configure with `-DFETCHCONTENT_SOURCE_DIR_STB=/path/to/stb`.
