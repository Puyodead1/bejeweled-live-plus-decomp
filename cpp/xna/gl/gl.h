// OpenGL 3.3 core entry points, loaded at run time through SDL on both Windows and Switch.
//
// The function pointers live in namespace bj::gl so they can't clash with GL symbols that a platform library
// exports (Mesa's glapi on Switch, opengl32 on Windows). Code that draws says `using namespace bj::gl;`.
#pragma once

#include <GL/glcorearb.h>

namespace bj::gl {

#define X(type, name) extern type name;
#include "gl_funcs.inl"
#undef X

// Loads every entry point listed in gl_funcs.inl from the current context.
// Returns the name of the first missing one, or nullptr when all were found.
const char* LoadFunctions();

// Compiles and links a program from GLSL 330 core sources. Attribute locations are bound in order from
// `attributes` (a nullptr-terminated list). Throws std::runtime_error with the info log on failure.
GLuint BuildProgram(const char* vertexSource, const char* fragmentSource, const char* const* attributes);

// True on the thread that created the graphics device, the only one that makes GL calls (src/Game.cpp). Textures
// made on other threads wait for it; see Texture2D in xna/Graphics.h.
bool IsMainThread();

}  // namespace bj::gl
