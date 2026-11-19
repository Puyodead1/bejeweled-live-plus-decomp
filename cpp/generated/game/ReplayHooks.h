// Parity aid for phase 4 (docs/cpp-port/PLAN.md). Hand-written twin of src/BejeweledLivePlus/BejeweledLivePlus/ReplayHooks.cs;
// keep the two in step, down to the order of floating-point operations. The environment variables are described there.
#pragma once

#include <cstdint>
#include <functional>

namespace BejeweledLivePlus {
class Board;

namespace ReplayHooks {
inline constexpr int TOUCH_BEGAN = 0;
inline constexpr int TOUCH_MOVED = 1;
inline constexpr int TOUCH_ENDED = 3;  // _TouchPhase values

bool Active();
int AppUpdate();
void OnNewGame(Board* board);
void OnBoardUpdate(Board* board);
void OnAppUpdate();
// Called once per app update, before the app updates. send(x, y, phase, timeMs, game) delivers a touch, in phone
// coordinates or, when game is set, in the app's touch space.
void Poll(const std::function<void(float, float, int, double, bool)>& send);
}  // namespace ReplayHooks
}  // namespace BejeweledLivePlus
