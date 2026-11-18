#include "gl.h"

#include <SDL.h>

#include <stdexcept>
#include <string>

namespace bj::gl {

#define X(type, name) type name = nullptr;
#include "gl_funcs.inl"
#undef X

const char* LoadFunctions()
{
#define X(type, name)                                                       \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));            \
    if (name == nullptr) return #name;
#include "gl_funcs.inl"
#undef X
    return nullptr;
}

namespace {

GLuint CompileShader(GLenum kind, const char* source)
{
    GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error(std::string(kind == GL_VERTEX_SHADER ? "vertex" : "fragment") +
                                 " shader failed to compile: " + log);
    }
    return shader;
}

}  // namespace

GLuint BuildProgram(const char* vertexSource, const char* fragmentSource, const char* const* attributes)
{
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    for (GLuint i = 0; attributes != nullptr && attributes[i] != nullptr; ++i)
        glBindAttribLocation(program, i, attributes[i]);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        glDeleteProgram(program);
        throw std::runtime_error("shader program failed to link: " + log);
    }
    return program;
}

}  // namespace bj::gl
