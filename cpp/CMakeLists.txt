# Native C++ build of Bejeweled Live+ for Windows (MSVC + SDL2) and Nintendo Switch (devkitA64 + libnx).
#
# Desktop:  cmake -S cpp -B build/cpp-win -G "Visual Studio 18 2026" -A x64
#           cmake --build build/cpp-win --config Release
# Switch:   devkitPro's toolchain refuses a Windows-native CMake, so run its msys2 CMake:
#           C:/devkitPro/msys2/usr/bin/bash.exe -lc 'cd /t/Workspace/BejeweledLive &&
#             cmake -S cpp -B build/cpp-nx -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
#                   -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake && cmake --build build/cpp-nx -j8'
#           Output: build/cpp-nx/platform/bejeweled.nro (runs in Eden: eden.exe -g <nro>)
# Runtime tests: build/cpp-win/runtime/tests/Release/bj_runtime_tests.exe (or ctest -C Release), and
#           build/cpp-nx/runtime/tests/bj_runtime_tests.nro, which writes sdmc:/bj_runtime_tests.txt.
cmake_minimum_required(VERSION 3.24)

# devkitA64 writes "C:/devkitPro/..." into its dependency files, which msys make reads as target patterns
# ("multiple target patterns") on the second build. CMake's own dependency scanner avoids that. It has to be
# chosen before project().
if(CMAKE_TOOLCHAIN_FILE MATCHES "Switch")
    set(CMAKE_DEPENDS_USE_COMPILER OFF)
endif()

project(BejeweledLivePlus VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NINTENDO_SWITCH)
    set(BJ_PLATFORM_SWITCH ON)
    # The translated modules are OBJECT libraries, so the executable's link line names about a thousand object
    # files: far over the Windows command-line limit the devkitPro make runs under. Pass them in a response file.
    # Libraries stay on the command line: their /opt/devkitpro paths are only translated for the native linker there.
    set(CMAKE_C_USE_RESPONSE_FILE_FOR_OBJECTS ON)
    set(CMAKE_CXX_USE_RESPONSE_FILE_FOR_OBJECTS ON)
    set(CMAKE_CXX_USE_RESPONSE_FILE_FOR_LIBRARIES OFF)
    set(CMAKE_CXX_RESPONSE_FILE_LINK_FLAG "@")
else()
    set(BJ_PLATFORM_DESKTOP ON)
endif()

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
