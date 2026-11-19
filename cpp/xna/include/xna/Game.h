// Microsoft.Xna.Framework: Game and its loop (MonoGame DesktopGL behaviour on SDL2), GameTime, GameWindow,
// components and services, GraphicsDeviceManager, TitleContainer; the WinForms Control the desktop port hooks for
// mouse buttons; Microsoft.Xna.Framework.Input.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "bcl/Collections.h"
#include "bcl/System.h"
#include "xna/Graphics.h"
#include "xna/Input.h"
#include "xna/Math.h"

namespace Microsoft::Xna::Framework::Content { class ContentManager; }

namespace Microsoft::Xna::Framework {

namespace xf = ::Microsoft::Xna::Framework;
namespace xg = ::Microsoft::Xna::Framework::Graphics;

class ExitingEventArgs : public ::System::EventArgs
{
public:
    ExitingEventArgs() {}
};

class GameTime : public virtual ::cs::Object
{
public:
    GameTime() {}
    GameTime(::cs::TimeSpan total, ::cs::TimeSpan elapsed) : total_(total), elapsed_(elapsed) {}
    ::cs::TimeSpan ElapsedGameTime() { return elapsed_; }
    void SetElapsedGameTime(const ::cs::TimeSpan& v) { elapsed_ = v; }
    ::cs::TimeSpan TotalGameTime() { return total_; }
    void SetTotalGameTime(const ::cs::TimeSpan& v) { total_ = v; }
    bool IsRunningSlowly() { return slow_; }
    void SetIsRunningSlowly(bool v) { slow_ = v; }

private:
    ::cs::TimeSpan total_, elapsed_;
    bool slow_ = false;
};

class IGameComponent : public virtual ::cs::Object
{
public:
    virtual void Initialize() {}
};

class Game;

class GameComponent : public virtual ::cs::Object, public virtual xf::IGameComponent, public virtual ::cs::IDisposable
{
public:
    GameComponent() {}
    explicit GameComponent(const ::cs::Ref<xf::Game>& game) : game_(game.get()) {}
    void Dispose() override {}
    bool Enabled() { return enabled_; }
    void SetEnabled(bool v) { enabled_ = v; }
    void Initialize() override {}
    virtual void Update(const ::cs::Ref<xf::GameTime>&) {}

protected:
    xf::Game* game_ = nullptr;
    bool enabled_ = true;
};

class GameComponentCollection : public ::System::Collections::ObjectModel::Collection<::cs::Ref<xf::IGameComponent>>
{
public:
    GameComponentCollection() {}
    ::cs::Ref<xf::IGameComponent>* begin() { return Collection::begin(); }
    ::cs::Ref<xf::IGameComponent>* end() { return Collection::end(); }
};

class GameServiceContainer : public virtual ::cs::Object, public virtual ::System::IServiceProvider
{
public:
    GameServiceContainer() {}
    void AddService(const ::cs::Ref<::cs::Type>& type, const ::cs::Ref<::cs::Object>& provider);
    ::cs::Ref<::cs::Object> GetService(const ::cs::Ref<::cs::Type>& type);

private:
    std::vector<std::pair<::cs::Ref<::cs::Type>, ::cs::Ref<::cs::Object>>> services_;
};

class GameWindow : public virtual ::cs::Object
{
public:
    GameWindow() {}
    virtual bool AllowUserResizing() { return allowResizing_; }
    virtual void SetAllowUserResizing(bool v);
    // Client area in back-buffer pixels.
    virtual xf::Rectangle ClientBounds();
    virtual intptr_t Handle() { return intptr_t(1); }
    ::cs::String Title() { return title_; }
    void SetTitle(const ::cs::String& v);

    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<::System::EventArgs>)>> ClientSizeChanged{};
    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, xf::InputKeyEventArgs)>> KeyDown{};

private:
    bool allowResizing_ = false;
    ::cs::String title_;
};

class IGraphicsDeviceManager : public virtual ::cs::Object
{
public:
};

class GraphicsDeviceManager : public virtual ::cs::Object, public virtual ::cs::IDisposable, public virtual xf::IGraphicsDeviceManager
{
public:
    GraphicsDeviceManager() {}
    explicit GraphicsDeviceManager(const ::cs::Ref<xf::Game>& game);
    void Dispose() override {}

    // Applies the preferred size and full-screen setting to the window (and creates the device the first time).
    void ApplyChanges();
    ::cs::Ref<xg::GraphicsDevice> GraphicsDevice() { return device_; }

    bool HardwareModeSwitch() { return hardwareModeSwitch_; }
    void SetHardwareModeSwitch(bool v) { hardwareModeSwitch_ = v; }
    bool IsFullScreen() { return fullScreen_; }
    void SetIsFullScreen(bool v) { fullScreen_ = v; }
    bool PreferMultiSampling() { return false; }
    void SetPreferMultiSampling(bool) {}
    int32_t PreferredBackBufferWidth() { return preferredWidth_; }
    void SetPreferredBackBufferWidth(int32_t v) { preferredWidth_ = v; }
    int32_t PreferredBackBufferHeight() { return preferredHeight_; }
    void SetPreferredBackBufferHeight(int32_t v) { preferredHeight_ = v; }
    xf::DisplayOrientation SupportedOrientations() { return orientations_; }
    void SetSupportedOrientations(xf::DisplayOrientation v) { orientations_ = v; }
    bool SynchronizeWithVerticalRetrace() { return vsync_; }
    void SetSynchronizeWithVerticalRetrace(bool v) { vsync_ = v; }

    // ---- used by Game ----
    void CreateDevice();

private:
    xf::Game* game_ = nullptr;
    ::cs::Ref<xg::GraphicsDevice> device_;
    bool hardwareModeSwitch_ = true, fullScreen_ = false, vsync_ = true;
    int32_t preferredWidth_ = 800, preferredHeight_ = 480;
    xf::DisplayOrientation orientations_ = xf::DisplayOrientation::Default;
};

class Game : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    Game();
    ~Game() override;
    void Dispose() override;

    ::cs::Ref<xf::GameComponentCollection> Components() { return components_; }
    ::cs::Ref<::Microsoft::Xna::Framework::Content::ContentManager> Content() { return content_; }
    void SetContent(const ::cs::Ref<::Microsoft::Xna::Framework::Content::ContentManager>& v) { content_ = v; }
    ::cs::Ref<xg::GraphicsDevice> GraphicsDevice();
    ::cs::Ref<xf::GameServiceContainer> Services() { return services_; }
    ::cs::Ref<xf::GameWindow> Window() { return window_; }
    bool IsFixedTimeStep() { return fixedTimeStep_; }
    void SetIsFixedTimeStep(bool v) { fixedTimeStep_ = v; }
    bool IsMouseVisible() { return mouseVisible_; }
    void SetIsMouseVisible(bool v);
    ::cs::TimeSpan TargetElapsedTime() { return targetElapsed_; }
    void SetTargetElapsedTime(const ::cs::TimeSpan& v) { targetElapsed_ = v; }
    bool IsActive() { return active_; }

    void Run();
    void Exit() { exitRequested_ = true; }

    virtual void Initialize();
    virtual void LoadContent() {}
    virtual void UnloadContent() {}
    virtual void Update(const ::cs::Ref<xf::GameTime>& gameTime);
    virtual void Draw(const ::cs::Ref<xf::GameTime>&) {}
    virtual void OnActivated(const ::cs::Ref<::cs::Object>&, const ::cs::Ref<::System::EventArgs>&) {}
    virtual void OnDeactivated(const ::cs::Ref<::cs::Object>&, const ::cs::Ref<::System::EventArgs>&) {}
    virtual void OnExiting(const ::cs::Ref<::cs::Object>&, const ::cs::Ref<xf::ExitingEventArgs>&) {}

    // ---- used by the rest of the XNA layer ----
    static xf::Game* Instance();
    void SetGraphicsDeviceManager(xf::GraphicsDeviceManager* manager) { graphics_ = manager; }

private:
    void Tick();
    void PumpEvents();
    void SetActive(bool active);

    ::cs::Ref<xf::GameComponentCollection> components_;
    ::cs::Ref<xf::GameServiceContainer> services_;
    ::cs::Ref<xf::GameWindow> window_;
    ::cs::Ref<::Microsoft::Xna::Framework::Content::ContentManager> content_;
    xf::GraphicsDeviceManager* graphics_ = nullptr;
    ::cs::TimeSpan targetElapsed_ = ::cs::TimeSpan::FromTicks(166667);
    ::cs::TimeSpan accumulated_, total_;
    ::cs::Ref<xf::GameTime> gameTime_;
    int64_t lastTicks_ = 0;
    bool fixedTimeStep_ = true, mouseVisible_ = false, exitRequested_ = false, active_ = true, running_ = false;
    int updatesSinceDraw_ = 0;
};

// Content paths are relative to AppContext.BaseDirectory.
class TitleContainer : public virtual ::cs::Object
{
public:
    static ::cs::Ref<::cs::Stream> OpenStream(const ::cs::String& name);
};

}  // namespace Microsoft::Xna::Framework

namespace System::Windows::Forms {

class MouseEventArgs : public ::System::EventArgs
{
public:
    MouseEventArgs() {}
    MouseEventArgs(MouseButtons button, int32_t x, int32_t y) : button_(button), x_(x), y_(y) {}
    MouseButtons Button() { return button_; }
    int32_t X() { return x_; }
    int32_t Y() { return y_; }

private:
    MouseButtons button_ = MouseButtons::None;
    int32_t x_ = 0, y_ = 0;
};

// The game window as a WinForms control: the desktop port takes mouse button events from it.
class Control : public ::System::ComponentModel::Component
{
public:
    Control() {}
    void Dispose() override {}
    static ::cs::Ref<::System::Windows::Forms::Control> FromHandle(intptr_t handle);

    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<::System::Windows::Forms::MouseEventArgs>)>> MouseDown{};
    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<::System::Windows::Forms::MouseEventArgs>)>> MouseUp{};
};

}  // namespace System::Windows::Forms
