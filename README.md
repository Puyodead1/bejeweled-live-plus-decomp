# Bejeweled Live+ (Windows Phone 7) — Windows desktop port

The Windows Phone 7.1 XNA game *Bejeweled Live+* (v1.0.0.0), decompiled back to C# with ILSpy and
retargeted from the phone's XNA 4.0 runtime to **MonoGame 3.8 (WindowsDX) on .NET 8**.

The game's assets and original binaries are **not** in this repository. You need your own copy of
the original package.

## Layout

| Path | What |
| --- | --- |
| `src/SexyFramework/` | PopCap's SexyFramework (engine), decompiled from `SexyFramework.dll` |
| `src/BejeweledLivePlus/` | The game, decompiled from `BejeweledLivePlus.dll`, plus the desktop entry point (`Program.cs`) |
| `src/WP7Compat/` | Small stand-ins for phone-only APIs (Xbox LIVE GamerServices, `Microsoft.Phone.*`, IsolatedStorage) |
| `server/` | Optional self-hostable server for online leaderboards and achievements, replacing Xbox LIVE ([server/README.md](server/README.md)) |
| `GameData/` | **Untracked.** The original WP7 package contents (`Content/`, DLLs, `de/ es/ fr/ it/`) |

## Building and running

1. Copy the extracted WP7 package (the folder containing `Content/`, `BejeweledLivePlus.dll`, …) into `GameData/`,
   or pass its location with `-p:GameDataDir=<path>\`.
2. Build and run:

```powershell
dotnet run --project src/BejeweledLivePlus -c Release
```

The build copies `GameData/Content` next to the executable. The original `.xnb` / `.wma` content is
loaded as-is: MonoGame reads the WP7 XNB files directly, and WindowsDX plays the WMA music through
Media Foundation.

## Controls

| Phone | Desktop |
| --- | --- |
| Touch / swipe | Left mouse button (click, or drag to swipe) |
| Hardware Back button | `Esc` or `Backspace` (or a gamepad's Back) |
| — | `F11` or `Alt+Enter` toggles borderless fullscreen |

The window can be resized freely; the 480×800 portrait screen is letterboxed to fit.

## Settings

| Environment variable | Effect |
| --- | --- |
| `BEJEWELED_LANG` | Force a language: `en-US`, `de-DE`, `es-ES`, `fr-FR`, `it-IT` (defaults to the system culture) |
| `BEJEWELED_SAVE_DIR` | Save folder (default `%APPDATA%\BejeweledLivePlus`) |
| `BEJEWELED_DEBUG_INPUT=1` | Log every touch event to stderr |
| `BEJEWELED_SERVER` | URL of a [self-hosted server](server/README.md) for online leaderboards and achievements (remembered in `online.json`) |
| `BEJEWELED_GAMERTAG` | Gamertag to use on that server (defaults to your Windows user name) |
| `BEJEWELED_REGISTRATION_KEY` | Registration key, if the server requires one |

## What changed from the decompiled code

The first commit is the untouched ILSpy output, so `git diff HEAD~1 -- src` shows every port change. In summary:

- **Project files** were retargeted to `net8.0-windows` + `MonoGame.Framework.WindowsDX`.
- **Rendering:** windowed (not fullscreen) and letterboxed into a resizable window (`DesktopScreen.cs`,
  `BaseXNARenderDevice.cs`). A single XNA→MonoGame API rename was needed (`mipMap:` → `mipmap:`).
- **Input:** mouse events are queued and fed into the game's existing single-touch path, so quick clicks
  and key taps aren't lost between 30 Hz ticks. Esc/Backspace map to the Back button (`GameMain.cs`).
- **Timing:** `TargetElapsedTime` is pinned to 30 Hz, the WP7 XNA default the game's logic was tuned for.
- **Xbox LIVE:** GamerServices are replaced, and the game is always the full version. With no server
  configured, nobody is signed in, so online leaderboards are unavailable but local badges still work.
  With `BEJEWELED_SERVER` set, leaderboards and achievements go to the self-hosted server in `server/`,
  and callbacks run on the game thread as they did under XNA (`WP7Compat/OnlineService.cs`).
- **Saves** go to a real folder instead of .NET IsolatedStorage, which is keyed to the exe path.
- **Localisation:** the `de/es/fr/it` satellite resources were decompiled to `.resx` and rebuilt.
