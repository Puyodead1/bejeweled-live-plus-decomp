// Microsoft.Xna.Framework.Game on SDL2, following MonoGame 3.8 DesktopGL: the constructor creates the (hidden) window,
// GraphicsDeviceManager registers itself as a service, Run() creates the GL context and the device, calls Initialize
// (components, then LoadContent) and one zero-time Update, then runs the fixed- or variable-step loop until Exit().
//
// Input: the window's mouse buttons reach the game as WinForms Control.MouseDown/MouseUp (what the desktop C# port
// hooks); touch (Switch, touch screens) is turned into the same left-button events. Keys raise GameWindow.KeyDown and
// feed Keyboard.GetState; a controller's Back/B buttons are GamePad Back.
#include "stubs/stubs.h"

#include "gl.h"
#include "xna/Audio.h"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef __SWITCH__
#include <switch.h>
#endif

using ::cs::Ref;
namespace xf = ::Microsoft::Xna::Framework;
namespace xg = ::Microsoft::Xna::Framework::Graphics;
namespace xi = ::Microsoft::Xna::Framework::Input;
namespace wf = ::System::Windows::Forms;

namespace {

struct Platform
{
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    SDL_threadID mainThread = 0;
    xf::Game* game = nullptr;
    Ref<wf::Control> control;
    std::vector<SDL_GameController*> controllers;

    // Pointer (mouse or the first finger) in window pixels.
    int pointerX = 0, pointerY = 0;
    bool pointerDown = false;
    SDL_FingerID finger = 0;
    bool fingerActive = false;

    uint8_t keys[32] = {};
};

Platform& P()
{
    static Platform p;
    return p;
}

#ifdef __SWITCH__
constexpr int kDefaultWidth = 1280, kDefaultHeight = 720;
#else
constexpr int kDefaultWidth = 480, kDefaultHeight = 800;
#endif

bool gWindowSizeFixed = false;  // BJ_WINDOW chose the size: the game's preferred back buffer size doesn't change it

// SDL keycode -> XNA Keys (Windows virtual-key codes).
int XnaKey(SDL_Keycode k)
{
    if (k >= SDLK_a && k <= SDLK_z) return 'A' + int(k - SDLK_a);
    if (k >= SDLK_0 && k <= SDLK_9) return '0' + int(k - SDLK_0);
    if (k >= SDLK_F1 && k <= SDLK_F12) return 112 + int(k - SDLK_F1);
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) return 97 + int(k - SDLK_KP_1);
    switch (k)
    {
    case SDLK_BACKSPACE: return 8;
    case SDLK_TAB: return 9;
    case SDLK_RETURN: return 13;
    case SDLK_KP_ENTER: return 13;
    case SDLK_PAUSE: return 19;
    case SDLK_CAPSLOCK: return 20;
    case SDLK_ESCAPE: return 27;
    case SDLK_SPACE: return 32;
    case SDLK_PAGEUP: return 33;
    case SDLK_PAGEDOWN: return 34;
    case SDLK_END: return 35;
    case SDLK_HOME: return 36;
    case SDLK_LEFT: return 37;
    case SDLK_UP: return 38;
    case SDLK_RIGHT: return 39;
    case SDLK_DOWN: return 40;
    case SDLK_INSERT: return 45;
    case SDLK_DELETE: return 46;
    case SDLK_KP_0: return 96;
    case SDLK_LSHIFT: return 160;
    case SDLK_RSHIFT: return 161;
    case SDLK_LCTRL: return 162;
    case SDLK_RCTRL: return 163;
    case SDLK_LALT: return 164;
    case SDLK_RALT: return 165;
    default: return 0;
    }
}

void SetKey(int key, bool down)
{
    if (key <= 0 || key >= 256) return;
    uint8_t bit = uint8_t(1 << (key & 7));
    if (down) P().keys[key >> 3] |= bit;
    else P().keys[key >> 3] &= uint8_t(~bit);
}

void RaiseMouse(bool down, int x, int y)
{
    Platform& p = P();
    p.pointerX = x;
    p.pointerY = y;
    p.pointerDown = down;
    if (!p.control) return;
    auto args = ::cs::New<wf::MouseEventArgs>(wf::MouseButtons::Left, x, y);
    auto& handler = down ? p.control->MouseDown : p.control->MouseUp;
    if (handler) handler->Invoke(Ref<::cs::Object>(p.control), args);
}

void DrawableSize(int& w, int& h)
{
    SDL_GL_GetDrawableSize(P().window, &w, &h);
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
}

std::vector<long> ParseFrames(const char* list, long fallback)
{
    std::vector<long> frames;
    for (const char* s = list; s != nullptr && *s;)
    {
        char* end = nullptr;
        long v = std::strtol(s, &end, 10);
        if (end == s) break;
        frames.push_back(v);
        s = *end == ',' ? end + 1 : end;
    }
    if (frames.empty()) frames.push_back(fallback);
    return frames;
}

// Debug aid: BJ_AUTOINPUT="<frame>:<x>,<y>[><x2>,<y2>][;...]" presses the left button at the given drawn frame and
// releases it 6 frames later, dragging to x2,y2 in between when given. Coordinates are fractions of the drawable
// size (0..1), so one script fits any window.
void MaybeAutoInput()
{
    constexpr long kHold = 6;
    struct Tap
    {
        long frame;
        float x, y, x2, y2;
    };
    static const std::vector<Tap> taps = [] {
        std::vector<Tap> list;
        const char* s = std::getenv("BJ_AUTOINPUT");
        while (s != nullptr && *s)
        {
            Tap t{};
            int used = 0;
            if (std::sscanf(s, " %ld : %f , %f%n", &t.frame, &t.x, &t.y, &used) != 3) break;
            s += used;
            t.x2 = t.x;
            t.y2 = t.y;
            if (std::sscanf(s, " > %f , %f%n", &t.x2, &t.y2, &used) == 2) s += used;
            list.push_back(t);
            while (*s == ';' || *s == ' ') ++s;
        }
        return list;
    }();
    static long frame = 0;
    ++frame;
    for (const Tap& t : taps)
    {
        if (frame < t.frame || frame > t.frame + kHold) continue;
        int w = 0, h = 0;
        DrawableSize(w, h);
        float f = float(frame - t.frame) / float(kHold);
        int x = int((t.x + (t.x2 - t.x) * f) * float(w)), y = int((t.y + (t.y2 - t.y) * f) * float(h));
        if (frame == t.frame || frame == t.frame + kHold)
        {
            SDL_Log("autoinput @%ld: %s %d,%d", frame, frame == t.frame ? "down" : "up", x, y);
            RaiseMouse(frame == t.frame, x, y);
        }
        else
        {
            P().pointerX = x;
            P().pointerY = y;
        }
    }
}

// Debug aid: BJ_SCREENSHOT=<file.bmp> saves the back buffer once BJ_SCREENSHOT_FRAME frames (default 600; a comma
// list takes several, named <file>-<frame>.bmp) have been drawn, so a run can be checked without watching the window.
// BJ_EXIT_AFTER_SCREENSHOT=1 then quits after the last one. BJ_SCREENSHOT_UPDATE=a,b,... counts Update calls instead of
// drawn frames (the first draw at or after each), as the C# build's GameMain does, for side-by-side comparisons.
long gUpdateCount = 0;  // Game::Update calls so far

// Returns true when the run should end (the last screenshot was taken and BJ_EXIT_AFTER_SCREENSHOT is set).
bool MaybeScreenshot(SDL_Window* window, long updates)
{
    static const char* path = std::getenv("BJ_SCREENSHOT");
    static const char* byUpdate = std::getenv("BJ_SCREENSHOT_UPDATE");
    static const std::vector<long> frames = ParseFrames(byUpdate && *byUpdate ? byUpdate : std::getenv("BJ_SCREENSHOT_FRAME"), 600L);
    static long drawn = 0;
    static size_t taken = 0;
    if (path == nullptr || *path == 0) return false;
    ++drawn;
    long at = drawn;
    if (byUpdate && *byUpdate)
    {
        if (taken >= frames.size() || updates < frames[taken]) return false;
        at = frames[taken++];
    }
    else if (std::find(frames.begin(), frames.end(), drawn) == frames.end())
        return false;
    std::string file = path;
    if (frames.size() > 1)
    {
        size_t dot = file.find_last_of('.');
        file.insert(dot == std::string::npos ? file.size() : dot, "-" + std::to_string(at));
    }
    const long frame = at;
    const bool last = at == *std::max_element(frames.begin(), frames.end());
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(window, &w, &h);
    std::vector<uint8_t> pixels(size_t(w) * size_t(h) * 4);
    bj::gl::glBindFramebuffer(GL_FRAMEBUFFER, 0);
    bj::gl::glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
    if (surface == nullptr) return false;
    for (int y = 0; y < h; ++y)  // GL rows are bottom-up
        std::memcpy(static_cast<uint8_t*>(surface->pixels) + size_t(y) * size_t(surface->pitch),
                    pixels.data() + size_t(h - 1 - y) * size_t(w) * 4, size_t(w) * 4);
    SDL_SaveBMP(surface, file.c_str());
    SDL_FreeSurface(surface);
    SDL_Log("screenshot: %s (%dx%d, frame %ld)", file.c_str(), w, h, frame);
    if (!last) return false;
    if (const char* e = std::getenv("BJ_EXIT_AFTER_SCREENSHOT"); e && *e && *e != '0') return true;
    return false;
}

}  // namespace

namespace Microsoft::Xna::Framework {

// ---- services ------------------------------------------------------------------------------------------------------

void GameServiceContainer::AddService(const Ref<::cs::Type>& type, const Ref<::cs::Object>& provider)
{
    if (!type) ::cs::ThrowArgumentNull("type");
    for (auto& s : services_)
        if (s.first.get() == type.get()) ::cs::ThrowArgument("A service of this type is already registered");
    services_.emplace_back(type, provider);
}

Ref<::cs::Object> GameServiceContainer::GetService(const Ref<::cs::Type>& type)
{
    if (!type) ::cs::ThrowArgumentNull("type");
    for (auto& s : services_)
        if (s.first.get() == type.get()) return s.second;
    return nullptr;
}

// ---- window --------------------------------------------------------------------------------------------------------

void GameWindow::SetAllowUserResizing(bool v)
{
    allowResizing_ = v;
#ifndef __SWITCH__
    if (P().window) SDL_SetWindowResizable(P().window, v ? SDL_TRUE : SDL_FALSE);
#endif
}

Rectangle GameWindow::ClientBounds()
{
    if (!P().window) return {};
    int x = 0, y = 0, w = 0, h = 0;
    SDL_GetWindowPosition(P().window, &x, &y);
    DrawableSize(w, h);
    return {x, y, w, h};
}

void GameWindow::SetTitle(const ::cs::String& v)
{
    title_ = v;
    if (P().window) SDL_SetWindowTitle(P().window, v.IsNull() ? "" : v.ToUtf8().c_str());
}

// ---- main thread (declared in gl.h) -------------------------------------------------------------------------------

}  // namespace Microsoft::Xna::Framework

bool bj::gl::IsMainThread()
{
    return P().mainThread == 0 || SDL_ThreadID() == P().mainThread;
}

namespace Microsoft::Xna::Framework {

// ---- graphics device manager ---------------------------------------------------------------------------------------

GraphicsDeviceManager::GraphicsDeviceManager(const Ref<xf::Game>& game) : game_(game.get())
{
    if (!game) ::cs::ThrowArgumentNull("game");
    game->Services()->AddService(::cs::TypeOf<xf::IGraphicsDeviceManager>(), Ref<::cs::Object>(this));
    game->SetGraphicsDeviceManager(this);
}

void GraphicsDeviceManager::CreateDevice()
{
    Platform& p = P();
    if (device_) return;
    p.context = SDL_GL_CreateContext(p.window);
    if (p.context == nullptr) throw std::runtime_error(std::string("SDL_GL_CreateContext failed: ") + SDL_GetError());
    if (const char* missing = bj::gl::LoadFunctions())
        throw std::runtime_error(std::string("OpenGL entry point missing: ") + missing);
    SDL_Log("GL_VERSION  %s", reinterpret_cast<const char*>(bj::gl::glGetString(GL_VERSION)));
    SDL_Log("GL_RENDERER %s", reinterpret_cast<const char*>(bj::gl::glGetString(GL_RENDERER)));
    p.mainThread = SDL_ThreadID();
    device_ = ::cs::New<xg::GraphicsDevice>();
    ApplyChanges();
}

void GraphicsDeviceManager::ApplyChanges()
{
    Platform& p = P();
    if (p.window == nullptr) return;
#ifndef __SWITCH__
    if (fullScreen_)
        SDL_SetWindowFullscreen(p.window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    else
    {
        SDL_SetWindowFullscreen(p.window, 0);
        int w = 0, h = 0;
        SDL_GetWindowSize(p.window, &w, &h);
        if (!gWindowSizeFixed && preferredWidth_ > 0 && preferredHeight_ > 0 && (w != preferredWidth_ || h != preferredHeight_))
            SDL_SetWindowSize(p.window, preferredWidth_, preferredHeight_);
    }
#endif
    if (p.context != nullptr) SDL_GL_SetSwapInterval(vsync_ ? 1 : 0);
    if (device_)
    {
        int w = 0, h = 0;
        DrawableSize(w, h);
        device_->ResizeBackBuffer(w, h);
    }
}

// ---- game ----------------------------------------------------------------------------------------------------------

Game* Game::Instance() { return P().game; }

Game::Game()
{
    Platform& p = P();
    if (p.game != nullptr) ::cs::ThrowInvalidOperation("only one Game can exist");
    p.game = this;
    components_ = ::cs::New<xf::GameComponentCollection>();
    services_ = ::cs::New<xf::GameServiceContainer>();
    window_ = ::cs::New<xf::GameWindow>();
    content_ = ::cs::New<::Microsoft::Xna::Framework::Content::ContentManager>(Ref<::System::IServiceProvider>(services_));
    gameTime_ = ::cs::New<xf::GameTime>();

    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0)
        throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());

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
    p.window = SDL_CreateWindow("Bejeweled Live+", 0, 0, kDefaultWidth, kDefaultHeight, SDL_WINDOW_OPENGL);
#else
    // BJ_WINDOW=<w>x<h> sets the window size; BJ_WINDOW=switch is the console's handheld screen (1280x720), so the
    // desktop build shows what the NRO shows (both go through the same letterbox and touch mapping).
    int width = kDefaultWidth, height = kDefaultHeight;
    if (const char* w = std::getenv("BJ_WINDOW"); w && *w)
    {
        int ww = 0, hh = 0;
        if (std::strcmp(w, "switch") == 0) ww = 1280, hh = 720;
        else if (std::sscanf(w, "%dx%d", &ww, &hh) != 2) ww = hh = 0;
        if (ww > 0 && hh > 0) width = ww, height = hh, gWindowSizeFixed = true;
    }
    p.window = SDL_CreateWindow("Bejeweled Live+", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
                                SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
#endif
    if (p.window == nullptr) throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
    p.control = ::cs::New<wf::Control>();
}

Game::~Game()
{
    Platform& p = P();
    if (p.game == this) p.game = nullptr;
}

void Game::Dispose() {}

Ref<xg::GraphicsDevice> Game::GraphicsDevice()
{
    return graphics_ != nullptr ? graphics_->GraphicsDevice() : Ref<xg::GraphicsDevice>();
}

void Game::SetIsMouseVisible(bool v)
{
    mouseVisible_ = v;
    SDL_ShowCursor(v ? SDL_ENABLE : SDL_DISABLE);
}

void Game::Initialize()
{
    for (auto& c : *components_)
        if (c) c->Initialize();
    LoadContent();
}

void Game::Update(const Ref<xf::GameTime>& gameTime)
{
    for (auto& c : *components_)
        if (auto component = ::cs::as<xf::GameComponent>(c))
            if (component->Enabled()) component->Update(gameTime);
}

void Game::SetActive(bool active)
{
    if (active == active_) return;
    active_ = active;
    auto args = ::cs::New<::System::EventArgs>();
    if (active) OnActivated(Ref<::cs::Object>(this), args);
    else OnDeactivated(Ref<::cs::Object>(this), args);
}

void Game::PumpEvents()
{
    Platform& p = P();
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        switch (e.type)
        {
        case SDL_QUIT:
            exitRequested_ = true;
            break;
        case SDL_WINDOWEVENT:
            switch (e.window.event)
            {
            case SDL_WINDOWEVENT_SIZE_CHANGED:
            {
                int w = 0, h = 0;
                DrawableSize(w, h);
                if (auto device = GraphicsDevice()) device->ResizeBackBuffer(w, h);
                if (window_->ClientSizeChanged)
                    window_->ClientSizeChanged->Invoke(Ref<::cs::Object>(window_), ::cs::New<::System::EventArgs>());
                break;
            }
            case SDL_WINDOWEVENT_FOCUS_GAINED:
            case SDL_WINDOWEVENT_FOCUS_LOST:
            {
                // Debug aid: BJ_KEEP_ACTIVE=1 ignores focus changes, so scripted runs don't pause in the background.
                static const bool keepActive = [] {
                    const char* k = std::getenv("BJ_KEEP_ACTIVE");
                    return k && *k && *k != '0';
                }();
                if (!keepActive) SetActive(e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED);
                break;
            }
            default: break;
            }
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
        {
            int key = XnaKey(e.key.keysym.sym);
            SetKey(key, e.type == SDL_KEYDOWN);
            if (e.type == SDL_KEYDOWN && key != 0 && window_->KeyDown)
                window_->KeyDown->Invoke(Ref<::cs::Object>(window_), xf::InputKeyEventArgs(xi::Keys(key)));
            break;
        }
        case SDL_MOUSEMOTION:
            if (e.motion.which == SDL_TOUCH_MOUSEID) break;
            p.pointerX = e.motion.x;
            p.pointerY = e.motion.y;
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (e.button.which == SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT) break;
            RaiseMouse(e.type == SDL_MOUSEBUTTONDOWN, e.button.x, e.button.y);
            break;
        case SDL_FINGERDOWN:
        case SDL_FINGERUP:
        case SDL_FINGERMOTION:
        {
            if (e.type == SDL_FINGERDOWN && !p.fingerActive)
            {
                p.fingerActive = true;
                p.finger = e.tfinger.fingerId;
            }
            else if (!p.fingerActive || e.tfinger.fingerId != p.finger)
                break;
            int w = 0, h = 0;
            DrawableSize(w, h);
            int x = int(e.tfinger.x * float(w)), y = int(e.tfinger.y * float(h));
            if (e.type == SDL_FINGERMOTION)
            {
                p.pointerX = x;
                p.pointerY = y;
            }
            else
            {
                if (e.type == SDL_FINGERUP) p.fingerActive = false;
                RaiseMouse(e.type == SDL_FINGERDOWN, x, y);
            }
            break;
        }
        case SDL_CONTROLLERDEVICEADDED:
            if (SDL_GameController* c = SDL_GameControllerOpen(e.cdevice.which)) p.controllers.push_back(c);
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            for (size_t i = 0; i < p.controllers.size(); ++i)
                if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(p.controllers[i])) == e.cdevice.which)
                {
                    SDL_GameControllerClose(p.controllers[i]);
                    p.controllers.erase(p.controllers.begin() + ptrdiff_t(i));
                    break;
                }
            break;
        default:
            break;
        }
    }
}

void Game::Tick()
{
    const int64_t maxElapsed = ::cs::TimeSpan::FromSeconds(0.5).Ticks();
    for (;;)
    {
        int64_t now = int64_t(double(SDL_GetPerformanceCounter()) * 1e7 / double(SDL_GetPerformanceFrequency()));
        accumulated_ = accumulated_ + ::cs::TimeSpan::FromTicks(now - lastTicks_);
        lastTicks_ = now;
        if (!fixedTimeStep_ || accumulated_.Ticks() >= targetElapsed_.Ticks()) break;
        int64_t waitMs = (targetElapsed_.Ticks() - accumulated_.Ticks()) / 10000;
        if (waitMs >= 2) SDL_Delay(Uint32(waitMs - 1));
    }
    if (accumulated_.Ticks() > maxElapsed) accumulated_ = ::cs::TimeSpan::FromTicks(maxElapsed);

    if (fixedTimeStep_)
    {
        int steps = 0;
        gameTime_->SetElapsedGameTime(targetElapsed_);
        while (accumulated_.Ticks() >= targetElapsed_.Ticks() && !exitRequested_)
        {
            total_ = total_ + targetElapsed_;
            accumulated_ = ::cs::TimeSpan::FromTicks(accumulated_.Ticks() - targetElapsed_.Ticks());
            ++steps;
            gameTime_->SetTotalGameTime(total_);
            gameTime_->SetIsRunningSlowly(steps > 1);
            Update(gameTime_);
            ++gUpdateCount;
            ::Microsoft::Xna::Framework::Media::MediaPlayer::Pump();
        }
        gameTime_->SetElapsedGameTime(::cs::TimeSpan::FromTicks(targetElapsed_.Ticks() * steps));
    }
    else
    {
        gameTime_->SetElapsedGameTime(accumulated_);
        total_ = total_ + accumulated_;
        accumulated_ = ::cs::TimeSpan();
        gameTime_->SetTotalGameTime(total_);
        Update(gameTime_);
        ++gUpdateCount;
        ::Microsoft::Xna::Framework::Media::MediaPlayer::Pump();
    }
    if (exitRequested_) return;

    Draw(gameTime_);
    if (MaybeScreenshot(P().window, gUpdateCount)) Exit();
    MaybeAutoInput();
    SDL_GL_SwapWindow(P().window);
}

void Game::Run()
{
    Platform& p = P();
    if (graphics_ == nullptr) ::cs::ThrowInvalidOperation("No Graphics Device Service");
    graphics_->CreateDevice();
    bj::audio::Initialize();
    SDL_ShowWindow(p.window);
    window_->SetTitle(window_->Title());
    window_->SetAllowUserResizing(window_->AllowUserResizing());
    SDL_ShowCursor(mouseVisible_ ? SDL_ENABLE : SDL_DISABLE);

    Initialize();
    running_ = true;
    Update(::cs::New<xf::GameTime>());
    lastTicks_ = int64_t(double(SDL_GetPerformanceCounter()) * 1e7 / double(SDL_GetPerformanceFrequency()));

    while (!exitRequested_)
    {
#ifdef __SWITCH__
        if (!appletMainLoop()) break;
#endif
        PumpEvents();
        if (exitRequested_) break;
        Tick();
    }
    running_ = false;
    OnExiting(Ref<::cs::Object>(this), ::cs::New<xf::ExitingEventArgs>());
    UnloadContent();
    bj::audio::Shutdown();
}

// ---- content files -------------------------------------------------------------------------------------------------

Ref<::cs::Stream> TitleContainer::OpenStream(const ::cs::String& name)
{
    if (name.IsNull()) ::cs::ThrowArgumentNull("name");
    ::cs::String full = bcl::ResolveDataPath(name);  // ignores case, as the game's own filesystem did
    if (::cs::String::IsNullOrEmpty(full))
        ::cs::Throw(::cs::New<::cs::FileNotFoundException>(::cs::String::Concat(
            ::cs::String(u"Could not find file "), ::System::AppContext::BaseDirectory(), name)));
    return ::cs::New<::cs::FileStream>(full, ::cs::FileMode::Open, ::cs::FileAccess::Read);
}

}  // namespace Microsoft::Xna::Framework

// ---- input ---------------------------------------------------------------------------------------------------------

namespace Microsoft::Xna::Framework::Input {

KeyboardState Keyboard::GetState()
{
    KeyboardState s;
    std::memcpy(s.down_, P().keys, sizeof(s.down_));
    return s;
}

MouseState Mouse::GetState()
{
    MouseState s;
    s.x_ = P().pointerX;
    s.y_ = P().pointerY;
    s.left_ = P().pointerDown ? ButtonState::Pressed : ButtonState::Released;
    return s;
}

GamePadState GamePad::GetState(xf::PlayerIndex index)
{
    GamePadState s;
    if (index != xf::PlayerIndex::One) return s;
    for (SDL_GameController* c : P().controllers)
    {
        // Back, or B (the button that goes back everywhere on Switch).
        if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK) ||
            SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B))
            s.buttons_.back_ = ButtonState::Pressed;
    }
    return s;
}

}  // namespace Microsoft::Xna::Framework::Input

namespace System::Windows::Forms {

Ref<Control> Control::FromHandle(intptr_t handle)
{
    return handle != 0 ? P().control : Ref<Control>();
}

}  // namespace System::Windows::Forms
