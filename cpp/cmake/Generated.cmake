# C++ translated from the C# sources by tools/cs2cpp (see cpp/generated/README or tools/cs2cpp/Program.cs).
#
#   dotnet run --project tools/cs2cpp -c Release -- <repoRoot> sexy [game]
#
# Each module is an OBJECT library with all.h as its precompiled header. bj_<module>_linkcheck links every object
# file into an executable, which proves the module links against the stubs (whose bodies throw).
set(BJ_GENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/generated)

function(bj_generated_module name)
    string(TOUPPER ${name} upper)
    set(list ${BJ_GENERATED_DIR}/${name}/sources.cmake)
    if(NOT EXISTS ${list})
        return()
    endif()
    include(${list})
    add_library(bj_${name} OBJECT ${BJ_GENERATED_${upper}_SOURCES})
    target_include_directories(bj_${name} PUBLIC ${BJ_GENERATED_DIR})
    # bj_bcl provides the hand-written external types that stubs/stubs.h includes (tools/cs2cpp/provided.json).
    target_link_libraries(bj_${name} PUBLIC bj_runtime bj_bcl bj_xna ${ARGN})
    # <...> form: resolved through the include path, so the msys build never writes a /t/... path into the PCH wrapper.
    target_precompile_headers(bj_${name} PRIVATE "<${name}/all.h>")
    if(MSVC)
        # unused parameters/locals, unreachable code after throws, shadowed names, constant conditions:
        # all normal in translated code.
        target_compile_options(bj_${name} PRIVATE /bigobj /wd4100 /wd4189 /wd4702 /wd4456 /wd4457 /wd4458 /wd4459 /wd4127 /wd4505)
    else()
        target_compile_options(bj_${name} PRIVATE -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable
                                                  -Wno-unused-function -Wno-shadow)
    endif()
    set_property(GLOBAL APPEND PROPERTY BJ_GENERATED_OBJECTS $<TARGET_OBJECTS:bj_${name}>)
endfunction()

bj_generated_module(sexy)
bj_generated_module(game bj_sexy)

if(TARGET bj_sexy)
    get_property(objs GLOBAL PROPERTY BJ_GENERATED_OBJECTS)
    add_executable(bj_generated_linkcheck ${CMAKE_CURRENT_SOURCE_DIR}/cmake/linkcheck.cpp ${objs})
    target_link_libraries(bj_generated_linkcheck PRIVATE bj_xna bj_bcl bj_runtime)
    target_include_directories(bj_generated_linkcheck PRIVATE ${BJ_GENERATED_DIR})
    if(TARGET bj_game)
        target_compile_definitions(bj_generated_linkcheck PRIVATE BJ_HAVE_GAME)
    endif()
endif()
