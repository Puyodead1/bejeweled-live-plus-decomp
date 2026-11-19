# XNA subset on SDL2 + OpenGL 3.3 core (see tools/cs2cpp/provided.json for which headers stand in for which types).
# The headers in include/xna are included by cpp/generated/stubs/stubs.h, so bj_bcl puts include/ on its path too.
add_library(bj_xna STATIC
    gl/gl.cpp
    gl/gl.h
    gl/gl_funcs.inl
    include/xna/Audio.h
    include/xna/Content.h
    include/xna/Game.h
    include/xna/GamerServices.h
    include/xna/Graphics.h
    include/xna/Input.h
    include/xna/Math.h
    include/xna/Phone.h
    include/xna/Storage.h
    src/Audio.cpp
    src/Compat.cpp
    src/Content.cpp
    src/Game.cpp
    src/Graphics.cpp
)
target_include_directories(bj_xna PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} include gl/include PRIVATE gl)
target_link_libraries(bj_xna PUBLIC bj_bcl bj_sdl2 PRIVATE bj_options)
if(MSVC)
    target_compile_options(bj_xna PRIVATE /bigobj /wd4100 /wd4505)
endif()
