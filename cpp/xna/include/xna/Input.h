// Microsoft.Xna.Framework.Input: polled keyboard, mouse and game-pad state fed by the SDL event loop in Game.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"

namespace Microsoft::Xna::Framework::Input {

namespace xf = ::Microsoft::Xna::Framework;

struct GamePadButtons
{
    ButtonState back_ = ButtonState::Released;
    ButtonState Back() const { return back_; }
};

struct GamePadState
{
    GamePadButtons buttons_;
    GamePadButtons Buttons() const { return buttons_; }
};

class GamePad : public virtual ::cs::Object
{
public:
    static GamePadState GetState(xf::PlayerIndex index);
};

struct KeyboardState
{
    uint8_t down_[32] = {};  // bit per Keys value (0..255)
    bool IsKeyDown(Keys key) const
    {
        int k = int(key);
        return k >= 0 && k < 256 && (down_[k >> 3] & (1 << (k & 7))) != 0;
    }
    bool IsKeyUp(Keys key) const { return !IsKeyDown(key); }
};

class Keyboard : public virtual ::cs::Object
{
public:
    static KeyboardState GetState();
};

struct MouseState
{
    int32_t x_ = 0, y_ = 0;
    ButtonState left_ = ButtonState::Released;
    int32_t X() const { return x_; }
    int32_t Y() const { return y_; }
    ButtonState LeftButton() const { return left_; }
};

class Mouse : public virtual ::cs::Object
{
public:
    static MouseState GetState();
};

}  // namespace Microsoft::Xna::Framework::Input

namespace Microsoft::Xna::Framework {

struct InputKeyEventArgs
{
    ::Microsoft::Xna::Framework::Input::Keys Key{};

    InputKeyEventArgs() = default;
    explicit InputKeyEventArgs(::Microsoft::Xna::Framework::Input::Keys key) : Key(key) {}
    bool Equals(const InputKeyEventArgs& o) const { return Key == o.Key; }
    int32_t GetHashCode() const { return int32_t(Key); }
};

}  // namespace Microsoft::Xna::Framework

