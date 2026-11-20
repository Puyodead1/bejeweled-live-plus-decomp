// Entry point of the native port: finds the game data, runs the translated static initialisers, registers the
// game's own content reader and hands over to the translated BejeweledLivePlus.Program.Main (which creates GameMain
// and runs the XNA loop in cpp/xna/src/Game.cpp).
//
// Game data (the Content folder of the original game, music converted by tools/convert-music.py):
//   BEJEWELED_DATA=<folder holding Content/>, else the executable's folder, else the nearest GameData/ above it
//   (development builds).
#include "game/all.h"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include <typeinfo>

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
    return result;
}
