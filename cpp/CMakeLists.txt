# Native C++ build of Bejeweled Live+ for Windows (MSVC + SDL2).
#
#   cmake -S cpp -B build/cpp-win -G "Visual Studio 18 2026" -A x64
#   cmake --build build/cpp-win --config Release
# Runtime tests: build/cpp-win/runtime/tests/Release/bj_runtime_tests.exe (or ctest -C Release).
cmake_minimum_required(VERSION 3.24)

project(BejeweledLivePlus VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/Dependencies.cmake)

# Flags shared by every target that holds translated C# code: C# integer arithmetic wraps.
add_library(bj_options INTERFACE)
if(MSVC)
    target_compile_options(bj_options INTERFACE /W4 /utf-8 /permissive- /Zc:__cplusplus /EHsc)
    target_compile_definitions(bj_options INTERFACE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    # Release keeps symbols (embedded in the objects, so parallel builds never share a PDB): crash and
    # BJ_THROW_TRACE stacks get names and lines.
    add_compile_options($<$<CONFIG:Release>:/Z7>)
    add_link_options($<$<CONFIG:Release>:/DEBUG:FULL> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
else()
    target_compile_options(bj_options INTERFACE -Wall -Wextra -fwrapv -fno-strict-aliasing)
endif()

enable_testing()
add_subdirectory(runtime)
include(cmake/Generated.cmake)
add_subdirectory(bcl)
add_subdirectory(xna)
add_subdirectory(platform)
