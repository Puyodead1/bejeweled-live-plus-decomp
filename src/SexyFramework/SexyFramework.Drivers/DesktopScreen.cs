// Desktop port: maps the phone's fixed 480x800 portrait screen onto a resizable window.
using System;
using Microsoft.Xna.Framework;

namespace SexyFramework.Drivers;

public static class DesktopScreen
{
	/// <summary>Native phone screen size the game was designed to render to.</summary>
	public const int PhoneWidth = 480;

	public const int PhoneHeight = 800;

	/// <summary>Area of the back buffer the game is drawn into (letterboxed, aspect preserved).</summary>
	public static Rectangle GameRect { get; private set; } = new Rectangle(0, 0, PhoneWidth, PhoneHeight);

	public static int BackBufferWidth { get; private set; } = PhoneWidth;

	public static int BackBufferHeight { get; private set; } = PhoneHeight;

	/// <summary>Picks a starting window size that fits comfortably on the primary display.</summary>
	public static Point GetInitialWindowSize(int displayWidth, int displayHeight)
	{
		int height = (int)(displayHeight * 0.85f);
		if (height <= 0)
		{
			height = PhoneHeight;
		}
		int width = height * PhoneWidth / PhoneHeight;
		if (width > displayWidth && displayWidth > 0)
		{
			width = displayWidth;
			height = width * PhoneHeight / PhoneWidth;
		}
		return new Point(Math.Max(width, 240), Math.Max(height, 400));
	}

	public static void Update(int backBufferWidth, int backBufferHeight)
	{
		if (backBufferWidth <= 0 || backBufferHeight <= 0)
		{
			return;
		}
		BackBufferWidth = backBufferWidth;
		BackBufferHeight = backBufferHeight;
		float scale = Math.Min((float)backBufferWidth / PhoneWidth, (float)backBufferHeight / PhoneHeight);
		int w = Math.Max(1, (int)Math.Round(PhoneWidth * scale));
		int h = Math.Max(1, (int)Math.Round(PhoneHeight * scale));
		GameRect = new Rectangle((backBufferWidth - w) / 2, (backBufferHeight - h) / 2, w, h);
	}

	/// <summary>Converts a window (back buffer) pixel position to phone screen coordinates (480x800 space).</summary>
	public static Vector2 WindowToPhone(int x, int y)
	{
		Rectangle r = GameRect;
		return new Vector2((x - r.X) * (float)PhoneWidth / r.Width, (y - r.Y) * (float)PhoneHeight / r.Height);
	}

	/// <summary>Matrix that maps phone screen coordinates to back buffer pixels (for SpriteBatch).</summary>
	public static Matrix PhoneToWindowMatrix
	{
		get
		{
			Rectangle r = GameRect;
			return Matrix.CreateScale((float)r.Width / PhoneWidth, (float)r.Height / PhoneHeight, 1f) * Matrix.CreateTranslation(r.X, r.Y, 0f);
		}
	}
}
