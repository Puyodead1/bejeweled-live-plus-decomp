# XNA subset on SDL2 + OpenGL 3.3 core. For now only the GL loader; the rest arrives in phase 3.
add_library(bj_xna STATIC
    gl/gl.cpp
    gl/gl.h
    gl/gl_funcs.inl
)
target_include_directories(bj_xna PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} gl/include)
target_link_libraries(bj_xna PUBLIC bj_sdl2 PRIVATE bj_options)
