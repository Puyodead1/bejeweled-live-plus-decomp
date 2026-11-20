add_executable(bejeweled main.cpp)
# The translated modules are OBJECT libraries: linking them adds their object files.
target_link_libraries(bejeweled PRIVATE bj_game bj_sexy bj_xna bj_bcl bj_runtime bj_sdl2 bj_options)
target_precompile_headers(bejeweled PRIVATE "<game/all.h>")
if(MSVC)
    target_compile_options(bejeweled PRIVATE /bigobj)
endif()

bj_copy_runtime_dlls(bejeweled)
