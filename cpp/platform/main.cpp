// Phase 0 entry point: opens a window (desktop) or takes the screen (Switch), creates an OpenGL 3.3 core
// context and draws a letterboxed test scene that echoes input. The game loop replaces the scene in phase 3.
//
// Options:
//   --frames N         quit after N frames
//   --screenshot FILE  save the last frame as a BMP before quitting

#include <SDL.h>

#include "gl/gl.h"
#include "screen.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

#ifdef __SWITCH__
#include <switch.h>
#endif

using namespace bj::gl;
using bj::platform::kGameHeight;
using bj::platform::kGameWidth;
using bj::platform::Letterbox;

namespace {

struct Options
{
    int frames = -1;
    std::string screenshot;
};

Options ParseOptions(int argc, char** argv)
{
    Options o;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
            o.frames = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
            o.screenshot = argv[++i];
    }
    return o;
}

// Draws solid rectangles in game coordinates (origin top-left, 480x800).
class RectRenderer
{
public:
    RectRenderer()
    {
        static const char* vs = R"(#version 330 core
in vec2 aCorner;
uniform vec4 uRect;      // x, y, w, h in game pixels
uniform vec2 uScreen;    // game screen size
void main() {
    vec2 p = uRect.xy + aCorner * uRect.zw;
    vec2 ndc = p / uScreen * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
})";
        static const char* fs = R"(#version 330 core
uniform vec4 uColor;
out vec4 fragColor;
void main() { fragColor = uColor; })";
        static const char* attributes[] = {"aCorner", nullptr};
        program_ = BuildProgram(vs, fs, attributes);
        rectLoc_ = glGetUniformLocation(program_, "uRect");
        screenLoc_ = glGetUniformLocation(program_, "uScreen");
        colorLoc_ = glGetUniformLocation(program_, "uColor");

        static const float corners[] = {0, 0, 1, 0, 0, 1, 1, 1};
        glGenVertexArrays(1, &vao_);
        glBindVertexArray(vao_);
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray(0);
    }

    ~RectRenderer()
    {
        glDeleteBuffers(1, &vbo_);
        glDeleteVertexArrays(1, &vao_);
        glDeleteProgram(program_);
    }

    void Begin()
    {
        glUseProgram(program_);
        glBindVertexArray(vao_);
        glUniform2f(screenLoc_, float(kGameWidth), float(kGameHeight));
    }

    void Fill(float x, float y, float w, float h, unsigned rgba)
    {
        glUniform4f(rectLoc_, x, y, w, h);
        glUniform4f(colorLoc_, ((rgba >> 24) & 255) / 255.0f, ((rgba >> 16) & 255) / 255.0f,
                    ((rgba >> 8) & 255) / 255.0f, (rgba & 255) / 255.0f);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

private:
    GLuint program_ = 0, vao_ = 0, vbo_ = 0;
    GLint rectLoc_ = -1, screenLoc_ = -1, colorLoc_ = -1;
};

struct InputState
{
    float pointerX = kGameWidth / 2.0f, pointerY = kGameHeight / 2.0f;
    bool pointerDown = false;
    bool usingStick = false;
    float stickX = 0, stickY = 0;
    bool buttons[SDL_CONTROLLER_BUTTON_MAX] = {};
};

bool SaveScreenshot(const Letterbox& box, const std::string& path)
{
    int w = box.drawableWidth, h = box.drawableHeight;
    std::vector<unsigned char> pixels(size_t(w) * h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    std::vector<unsigned char> flipped(pixels.size());
    for (int row = 0; row < h; ++row)
        std::memcpy(&flipped[size_t(row) * w * 4], &pixels[size_t(h - 1 - row) * w * 4], size_t(w) * 4);
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(flipped.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
    if (surface == nullptr) return false;
    bool ok = SDL_SaveBMP(surface, path.c_str()) == 0;
    SDL_FreeSurface(surface);
    return ok;
}

const char* ButtonName(int b)
{
    const char* name = SDL_GameControllerGetStringForButton(SDL_GameControllerButton(b));
    return name != nullptr ? name : "?";
}

int Run(const Options& options)
{
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0)
    {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

#ifdef __SWITCH__
    // The Switch screen is landscape; the portrait game is letterboxed into it.
    SDL_Window* window = SDL_CreateWindow("Bejeweled Live+", 0, 0, 1280, 720, SDL_WINDOW_OPENGL);
#else
    SDL_Window* window = SDL_CreateWindow("Bejeweled Live+", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          kGameWidth, kGameHeight,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif
    if (window == nullptr)
    {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return 1;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context == nullptr)
    {
        SDL_Log("SDL_GL_CreateContext failed: %s", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(1);

    if (const char* missing = LoadFunctions())
    {
        SDL_Log("OpenGL entry point missing: %s", missing);
        return 1;
    }
    SDL_Log("GL_VERSION  %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    SDL_Log("GL_RENDERER %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    int exitCode = 0;
    {
        RectRenderer rects;
        Letterbox box;
        InputState input;
        std::vector<SDL_GameController*> controllers;
        bool running = true;
        int frame = 0;
        Uint64 last = SDL_GetPerformanceCounter();

        while (running)
        {
            SDL_Event e;
            while (SDL_PollEvent(&e))
            {
                switch (e.type)
                {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_KEYDOWN:
                    if (e.key.keysym.sym == SDLK_ESCAPE) running = false;
                    SDL_Log("key down %s", SDL_GetKeyName(e.key.keysym.sym));
                    break;
                case SDL_MOUSEMOTION:
                    box.WindowToGame(float(e.motion.x), float(e.motion.y), input.pointerX, input.pointerY);
                    input.usingStick = false;
                    break;
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP:
                    box.WindowToGame(float(e.button.x), float(e.button.y), input.pointerX, input.pointerY);
                    input.pointerDown = e.type == SDL_MOUSEBUTTONDOWN;
                    input.usingStick = false;
                    SDL_Log("mouse %s at game (%.0f, %.0f)", input.pointerDown ? "down" : "up", input.pointerX, input.pointerY);
                    break;
                case SDL_FINGERDOWN:
                case SDL_FINGERUP:
                case SDL_FINGERMOTION:
                    box.NormalizedToGame(e.tfinger.x, e.tfinger.y, input.pointerX, input.pointerY);
                    input.usingStick = false;
                    if (e.type != SDL_FINGERMOTION)
                    {
                        input.pointerDown = e.type == SDL_FINGERDOWN;
                        SDL_Log("touch %s at game (%.0f, %.0f)", input.pointerDown ? "down" : "up", input.pointerX, input.pointerY);
                    }
                    break;
                case SDL_CONTROLLERDEVICEADDED:
                    if (SDL_GameController* c = SDL_GameControllerOpen(e.cdevice.which))
                    {
                        controllers.push_back(c);
                        SDL_Log("controller added: %s", SDL_GameControllerName(c));
                    }
                    break;
                case SDL_CONTROLLERBUTTONDOWN:
                case SDL_CONTROLLERBUTTONUP:
                {
                    bool down = e.type == SDL_CONTROLLERBUTTONDOWN;
                    if (e.cbutton.button < SDL_CONTROLLER_BUTTON_MAX) input.buttons[e.cbutton.button] = down;
                    SDL_Log("button %s %s", ButtonName(e.cbutton.button), down ? "down" : "up");
                    if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A)
                    {
                        input.pointerDown = down;
                        input.usingStick = true;
                    }
                    if (down && e.cbutton.button == SDL_CONTROLLER_BUTTON_START) running = false;
                    break;
                }
                case SDL_CONTROLLERAXISMOTION:
                {
                    float v = e.caxis.value / 32767.0f;
                    if (std::fabs(v) < 0.2f) v = 0;
                    if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) input.stickX = v;
                    if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) input.stickY = v;
                    break;
                }
                default:
                    break;
                }
            }

            Uint64 now = SDL_GetPerformanceCounter();
            float dt = float(now - last) / float(SDL_GetPerformanceFrequency());
            last = now;
            if (dt > 0.1f) dt = 0.1f;

            // Docked controls: the stick or D-pad steers an on-screen pointer.
            float dx = input.stickX, dy = input.stickY;
            if (input.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT]) dx -= 1;
            if (input.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT]) dx += 1;
            if (input.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP]) dy -= 1;
            if (input.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN]) dy += 1;
            if (dx != 0 || dy != 0)
            {
                input.usingStick = true;
                input.pointerX = SDL_clamp(input.pointerX + dx * 600 * dt, 0.0f, float(kGameWidth));
                input.pointerY = SDL_clamp(input.pointerY + dy * 600 * dt, 0.0f, float(kGameHeight));
            }

            int dw, dh, ww, wh;
            SDL_GL_GetDrawableSize(window, &dw, &dh);
            SDL_GetWindowSize(window, &ww, &wh);
            box.Update(dw, dh, ww, wh);

            // Bars outside the game screen.
            glDisable(GL_SCISSOR_TEST);
            glViewport(0, 0, dw, dh);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            glViewport(box.x, box.GlViewportY(), box.width, box.height);
            glEnable(GL_SCISSOR_TEST);
            glScissor(box.x, box.GlViewportY(), box.width, box.height);
            glClearColor(0.10f, 0.05f, 0.18f, 1);
            glClear(GL_COLOR_BUFFER_BIT);

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            rects.Begin();

            // An 8x8 board of gem colours, to check orientation and scaling.
            static const unsigned gemColors[] = {0xE8303AFF, 0xF2F2F2FF, 0x37C440FF, 0xF2D22EFF,
                                                 0xB848E0FF, 0xF08A24FF, 0x2F7BEAFF};
            const float cell = 56, boardX = (kGameWidth - 8 * cell) / 2, boardY = 200;
            rects.Fill(boardX - 4, boardY - 4, 8 * cell + 8, 8 * cell + 8, 0x00000080);
            for (int row = 0; row < 8; ++row)
                for (int col = 0; col < 8; ++col)
                    rects.Fill(boardX + col * cell + 6, boardY + row * cell + 6, cell - 12, cell - 12,
                               gemColors[(row * 3 + col * 5) % 7]);

            // Button lights along the bottom: A B X Y Back Start, then the D-pad.
            static const int shown[] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X,
                                        SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START,
                                        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
                                        SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
            for (int i = 0; i < 10; ++i)
                rects.Fill(20 + i * 45.0f, 720, 35, 35, input.buttons[shown[i]] ? 0x40E0FFFF : 0xFFFFFF30);

            // Corner markers: top-left red, top-right green, bottom-left blue.
            rects.Fill(0, 0, 24, 24, 0xFF0000FF);
            rects.Fill(kGameWidth - 24, 0, 24, 24, 0x00FF00FF);
            rects.Fill(0, kGameHeight - 24, 24, 24, 0x0000FFFF);

            // Pointer.
            unsigned pointerColor = input.pointerDown ? 0xFFFFFFFF : (input.usingStick ? 0xFFFFFFA0 : 0xFFFFFF60);
            float size = input.pointerDown ? 28.0f : 18.0f;
            rects.Fill(input.pointerX - size / 2, input.pointerY - size / 2, size, size, pointerColor);

            ++frame;
            bool lastFrame = options.frames >= 0 && frame >= options.frames;
            if (lastFrame && !options.screenshot.empty())
            {
                if (SaveScreenshot(box, options.screenshot))
                    SDL_Log("saved %s (%dx%d)", options.screenshot.c_str(), dw, dh);
                else
                {
                    SDL_Log("screenshot failed: %s", SDL_GetError());
                    exitCode = 1;
                }
            }
            SDL_GL_SwapWindow(window);
            if (lastFrame) running = false;
        }

        for (SDL_GameController* c : controllers) SDL_GameControllerClose(c);
    }

    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exitCode;
}

}  // namespace

int main(int argc, char** argv)
{
#ifdef __SWITCH__
    // Send stdout/stderr to `nxlink -s` when the app was launched from it; harmless otherwise.
    if (R_SUCCEEDED(socketInitializeDefault()) && nxlinkStdio() < 0) socketExit();
#endif
    int result = 1;
    try
    {
        result = Run(ParseOptions(argc, argv));
    }
    catch (const std::exception& ex)
    {
        SDL_Log("fatal: %s", ex.what());
    }
#ifdef __SWITCH__
    socketExit();
#endif
    return result;
}
