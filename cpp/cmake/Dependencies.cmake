# Third-party dependencies.
#
# Switch: SDL2 and Mesa (EGL + glapi) come from devkitPro's portlibs.
# Desktop: SDL2 is either found locally (-DSDL2_DIR=... or on CMAKE_PREFIX_PATH) or downloaded once as the
# official prebuilt development package.

if(BJ_PLATFORM_SWITCH)
    find_package(SDL2 REQUIRED)
    find_package(OpenGL REQUIRED)
    add_library(bj_sdl2 INTERFACE)
    target_link_libraries(bj_sdl2 INTERFACE SDL2::SDL2 OpenGL::EGL)
    return()
endif()

set(BJ_SDL2_VERSION 2.30.9)
find_package(SDL2 ${BJ_SDL2_VERSION} CONFIG QUIET)
if(NOT SDL2_FOUND)
    if(NOT MSVC)
        message(FATAL_ERROR "SDL2 not found. Install SDL2 development files or pass -DSDL2_DIR=<dir with SDL2Config.cmake>.")
    endif()
    include(FetchContent)
    FetchContent_Declare(sdl2_prebuilt
        URL https://github.com/libsdl-org/SDL/releases/download/release-${BJ_SDL2_VERSION}/SDL2-devel-${BJ_SDL2_VERSION}-VC.zip
        URL_HASH SHA256=8c91d91e5bcb997d062ec2b553c53832ebf95654d4aa35e8c02a954d4ce752ae
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(sdl2_prebuilt)
    find_package(SDL2 CONFIG REQUIRED PATHS "${sdl2_prebuilt_SOURCE_DIR}/cmake" NO_DEFAULT_PATH)
endif()

add_library(bj_sdl2 INTERFACE)
target_link_libraries(bj_sdl2 INTERFACE SDL2::SDL2)
if(TARGET SDL2::SDL2main)
    target_link_libraries(bj_sdl2 INTERFACE SDL2::SDL2main)
endif()

# Copies SDL2.dll next to an executable.
function(bj_copy_runtime_dlls target)
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
            COMMAND_EXPAND_LISTS)
    endif()
endfunction()
