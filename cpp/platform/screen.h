// Fits the game's fixed portrait screen into whatever the window or TV gives us, keeping its aspect ratio.
#pragma once

#include <algorithm>

namespace bj::platform {

// The game renders at the WP7 resolution in portrait.
inline constexpr int kGameWidth = 480;
inline constexpr int kGameHeight = 800;

struct Letterbox
{
    // Drawable area in pixels and the matching window size in points (they differ on high-DPI displays).
    int drawableWidth = kGameWidth, drawableHeight = kGameHeight;
    int windowWidth = kGameWidth, windowHeight = kGameHeight;

    // The game screen inside the drawable, in pixels, origin top-left.
    int x = 0, y = 0, width = kGameWidth, height = kGameHeight;

    void Update(int newDrawableWidth, int newDrawableHeight, int newWindowWidth, int newWindowHeight)
    {
        drawableWidth = std::max(newDrawableWidth, 1);
        drawableHeight = std::max(newDrawableHeight, 1);
        windowWidth = std::max(newWindowWidth, 1);
        windowHeight = std::max(newWindowHeight, 1);
        float scale = std::min(drawableWidth / float(kGameWidth), drawableHeight / float(kGameHeight));
        width = std::max(1, int(kGameWidth * scale + 0.5f));
        height = std::max(1, int(kGameHeight * scale + 0.5f));
        x = (drawableWidth - width) / 2;
        y = (drawableHeight - height) / 2;
    }

    // GL viewport origin is bottom-left.
    int GlViewportY() const { return drawableHeight - y - height; }

    // Window point (in points) to game coordinates. The result may lie outside the game screen.
    void WindowToGame(float wx, float wy, float& gx, float& gy) const
    {
        float px = wx * drawableWidth / float(windowWidth);
        float py = wy * drawableHeight / float(windowHeight);
        gx = (px - x) * kGameWidth / float(width);
        gy = (py - y) * kGameHeight / float(height);
    }

    // Normalised (0..1) window point, as SDL reports touches, to game coordinates.
    void NormalizedToGame(float nx, float ny, float& gx, float& gy) const
    {
        WindowToGame(nx * windowWidth, ny * windowHeight, gx, gy);
    }
};

}  // namespace bj::platform
