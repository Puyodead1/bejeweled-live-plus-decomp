// Entry point of the native port: finds the game data, runs the translated static initialisers, registers the
// game's own content reader and hands over to the translated BejeweledLivePlus.Program.Main (which creates GameMain
// and runs the XNA loop in cpp/xna/src/Game.cpp).
//
// Game data (the Content folder of the original game, music converted by tools/convert-music.py):
//   BEJEWELED_DATA=<folder holding Content/>, else the executable's folder, else the nearest GameData/ above it
//   (development builds). On Switch the NRO's RomFS (romfs:/Content, packed by cpp/platform/CMakeLists.txt), else
//   sdmc:/switch/bejeweled/; BEJEWELED_DATA can be set in sdmc:/switch/bejeweled/env.txt.
#include "game/all.h"
#include "bcl/Globalization.h"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <typeinfo>

#ifdef __SWITCH__
#include <switch.h>
// newlib has it, but strict C++20 mode hides the POSIX declarations.
extern "C" int setenv(const char* name, const char* value, int overwrite);
#endif

void cs2cpp_StaticInit_sexy();
void cs2cpp_StaticInit_game();

namespace {

namespace fs = std::filesystem;

bool HasContent(const fs::path& dir)
{
    std::error_code ec;
    return fs::is_directory(dir / "Content", ec);
}

std::string DataDirectory()
{
#ifdef __SWITCH__
    // The NRO's own RomFS; an SD card copy is the fallback (an NRO built without game data, or trying out new data).
    if (const char* env = std::getenv("BEJEWELED_DATA"); env && *env) return std::string(env) + "/";
    if (HasContent("romfs:/")) return "romfs:/";
    return "sdmc:/switch/bejeweled/";
#else
    if (const char* env = std::getenv("BEJEWELED_DATA"); env && *env) return std::string(env) + "/";
    fs::path base;
    if (char* p = SDL_GetBasePath())
    {
        base = fs::u8path(p);
        SDL_free(p);
    }
    else
        base = fs::current_path();
    if (HasContent(base)) return base.u8string().empty() ? "./" : (base / "").string();
    for (fs::path dir = base; !dir.empty(); dir = dir.parent_path())
    {
        if (HasContent(dir / "GameData")) return (dir / "GameData" / "").string();
        if (dir == dir.parent_path()) break;
    }
    return (base / "").string();
#endif
}

void ShowError(const std::string& message)
{
    std::fprintf(stderr, "%s\n", message.c_str());
    // Tracing from a console (BJ_THROW_TRACE, see cpp/runtime/src/Trace.cpp): no modal box.
    if (const char* trace = std::getenv("BJ_THROW_TRACE"); trace && *trace && *trace != '0') return;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bejeweled Live+", message.c_str(), nullptr);
}

}  // namespace

int main(int, char**)
{
#ifdef __SWITCH__
    // Send stdout/stderr to `nxlink -s` when the app was launched from it, else to a log file next to the data.
    bool nxlink = false;
    if (R_SUCCEEDED(socketInitializeDefault()))
    {
        nxlink = nxlinkStdio() >= 0;
        if (!nxlink) socketExit();
    }
    {
        // With the data in RomFS the folder may not exist yet; it also holds the saves.
        std::error_code ec;
        fs::create_directory("sdmc:/switch", ec);
        fs::create_directory("sdmc:/switch/bejeweled", ec);
    }
    if (!nxlink && std::freopen("sdmc:/switch/bejeweled/bejeweled.log", "w", stdout) != nullptr)
    {
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        if (std::freopen("sdmc:/switch/bejeweled/bejeweled.log", "a", stderr) != nullptr) std::setvbuf(stderr, nullptr, _IONBF, 0);
    }
    // The debug switches of the desktop build (BJ_SCREENSHOT, BJ_AUDIO_DUMP...) come from KEY=VALUE lines in env.txt.
    if (std::FILE* env = std::fopen("sdmc:/switch/bejeweled/env.txt", "r"))
    {
        char line[512];
        while (std::fgets(line, sizeof line, env))
        {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            size_t eq = s.find('=');
            if (eq != std::string::npos && eq > 0 && s[0] != '#') setenv(s.substr(0, eq).c_str(), s.substr(eq + 1).c_str(), 1);
        }
        std::fclose(env);
    }
    // The console's language becomes the system culture, so the game picks its strings by it as on the phone (BJ_LANG
    // in env.txt still wins). The code is a short tag such as "en-US", "ja" or "zh-Hans", NUL-padded in a u64.
    if (R_SUCCEEDED(setInitialize()))
    {
        u64 code = 0;
        if (R_SUCCEEDED(setGetSystemLanguage(&code)))
        {
            char name[sizeof code + 1] = {};
            std::memcpy(name, &code, sizeof code);
            bcl::SetSystemCultureName(name);
        }
        setExit();
    }
    const bool romfs = R_SUCCEEDED(romfsInit());
    if (!romfs) std::fprintf(stderr, "romfs: not mounted\n");
#endif
    int result = 0;
    try
    {
        std::string data = DataDirectory();
        bcl::SetBaseDirectory(data.c_str());
        SDL_Log("data: %s", data.c_str());

        cs2cpp_StaticInit_sexy();
        cs2cpp_StaticInit_game();
        ::Microsoft::Xna::Framework::Content::ContentManager::RegisterReader(
            "SexyFramework.Resource.ResourceXmlReader", []() -> ::cs::Ref<::Microsoft::Xna::Framework::Content::ContentTypeReader> {
                return ::cs::New<::SexyFramework::Resource::ResourceXmlReader>();
            });

        ::BejeweledLivePlus::Program::Main();
    }
    catch (const ::cs::Ref<::cs::Exception>& e)
    {
        std::string what = std::string("Unhandled ") + typeid(*e.get()).name() + ": " + e->Message().ToUtf8();
        ShowError(what);
        result = 1;
    }
    catch (const std::exception& e)
    {
        ShowError(std::string("Fatal error: ") + e.what());
        result = 1;
    }
    SDL_Quit();
#ifdef __SWITCH__
    if (romfs) romfsExit();
    if (nxlink) socketExit();
#endif
    return result;
}
