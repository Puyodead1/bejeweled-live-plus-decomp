// See ReplayHooks.h.
#include "game/all.h"
#include "game/ReplayHooks.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace BejeweledLivePlus::ReplayHooks {
namespace {
struct TouchEvent
{
    bool Menu = false;
    int When = 0;
    float X = 0, Y = 0, X2 = 0, Y2 = 0;
    bool Game = false;  // coordinates are in the app's touch space rather than phone coordinates
};

uint32_t ParseSeed(const char* s)
{
    if (s == nullptr || *s == 0) return 0;
    char* end = nullptr;
    unsigned long v = std::strtoul(s, &end, 10);
    return (end != s && *end == 0) ? static_cast<uint32_t>(v) : 0;
}

void ParsePoint(const std::string& s, float& x, float& y)
{
    size_t comma = s.find(',');
    x = std::strtof(s.substr(0, comma).c_str(), nullptr);
    y = std::strtof(s.substr(comma + 1).c_str(), nullptr);
}

std::vector<TouchEvent> ParseEvents(const char* s)
{
    std::vector<TouchEvent> list;
    if (s == nullptr) return list;
    std::string all(s);
    size_t pos = 0;
    while (pos <= all.size())
    {
        size_t semi = all.find(';', pos);
        if (semi == std::string::npos) semi = all.size();
        std::string item = all.substr(pos, semi - pos);
        pos = semi + 1;
        size_t colon = item.find(':');
        if (item.empty() || colon == std::string::npos) continue;
        std::string when = item.substr(0, colon);
        TouchEvent e;
        e.Menu = !when.empty() && when[0] == 'm';
        e.When = std::atoi(when.c_str() + (e.Menu ? 1 : 0));
        std::string rest = item.substr(colon + 1);
        size_t gt = rest.find('>');
        ParsePoint(rest.substr(0, gt), e.X, e.Y);
        if (gt != std::string::npos)
            ParsePoint(rest.substr(gt + 1), e.X2, e.Y2);
        else
        {
            e.X2 = e.X;
            e.Y2 = e.Y;
        }
        list.push_back(e);
    }
    return list;
}

std::FILE* OpenLog(const char* path)
{
    if (path == nullptr || *path == 0) return nullptr;
    std::FILE* f = std::fopen(path, "wb");
    if (f) std::setvbuf(f, nullptr, _IOLBF, 1 << 16);
    return f;
}

const uint32_t gSeed = ParseSeed(std::getenv("BJ_SEED"));
const std::vector<TouchEvent> gEvents = ParseEvents(std::getenv("BJ_REPLAY"));
std::FILE* const gLog = OpenLog(std::getenv("BJ_STATE_LOG"));
int gAutoplayLeft = static_cast<int>(ParseSeed(std::getenv("BJ_AUTOPLAY")));
const int gAutoplayPerGame = static_cast<int>(ParseSeed(std::getenv("BJ_AUTOPLAY_GAME")));
int gAutoplayMoves = 0;
int gAutoplayNextTick = 0;
TouchEvent gCur;
int gBoardTick = -1;
int gAppUpdate = 0;
size_t gNext = 0;
bool gActive = false;
int gGames = 0;  // NewGame calls so far
int gStart = 0;

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
}  // namespace

bool Active() { return !gEvents.empty() || gAutoplayLeft > 0 || gAutoplayPerGame > 0; }
int AppUpdate() { return gAppUpdate; }

void OnNewGame(Board* board)
{
    gBoardTick = 0;
    gAutoplayNextTick = 0;
    gGames++;
    if (gAutoplayPerGame > 0) gAutoplayLeft = gAutoplayPerGame;
    auto& app = (::BejeweledLivePlus::GlobalMembers::EnsureCctor_(), ::BejeweledLivePlus::GlobalMembers::gApp);
    if (gAutoplayLeft > 0 && app && app->mProfile)
    {
        // Tutorial tips stop play until dismissed; autoplay has them all marked as seen.
        app->mProfile->mTutorialFlags = UINT64_MAX;
    }
    if (gSeed != 0)
    {
        board->mRand->SRand(gSeed);
        ::BejeweledLivePlus::Misc::Common::SRand(gSeed);
        ::SexyFramework::Common::SRand(gSeed);
    }
    if (gLog)
    {
        std::string name = typeid(*board).name();
        size_t colons = name.rfind("::");
        if (colons != std::string::npos) name = name.substr(colons + 2);
        std::fprintf(gLog, "newgame %s\n", name.c_str());
        // C++ only (the comparison skips "live" lines): objects alive, for leak checks across games.
        // effectpool: released effects kept for reuse (a pool that grows per game holds objects as C# does).
        auto& pool = ::BejeweledLivePlus::Bej3Graphics::Effect::thePool_;
        std::fprintf(gLog, "live %lld effectpool %d\n", static_cast<long long>(::cs::Object::LiveObjects()),
                     pool && pool->deadObjects_ ? pool->deadObjects_->Count() : -1);
        std::fflush(gLog);
    }
}

void OnBoardUpdate(Board* board)
{
    if (gBoardTick < 0) return;
    if (gLog)
    {
        std::string line = std::to_string(gBoardTick) + " " + std::to_string(board->mPoints);
        char buf[96];
        for (int i = 0; i < 8; i++)
            for (int j = 0; j < 8; j++)
            {
                Piece* p = board->mBoard->at(i, j).get();
                if (p == nullptr)
                {
                    line += " -";
                    continue;
                }
                std::snprintf(buf, sizeof buf, " %d:%d:%d:%08x:%08x", p->mId, p->mColor, p->mFlags, Bits(p->mX), Bits(p->mY));
                line += buf;
            }
        line += '\n';
        if (gBoardTick % 1000 == 0) line += "live " + std::to_string(::cs::Object::LiveObjects()) + "\n";
        // BJ_CENSUS=<prefix> (with BJ_TRACK_OBJECTS=1): live objects by type, every 3000 ticks, to <prefix>-<game>-<tick>.txt.
        static const char* census = std::getenv("BJ_CENSUS");
        if (census && *census && gBoardTick % 3000 == 0)
            ::cs::Object::WriteCensus((std::string(census) + "-" + std::to_string(gGames) + "-" + std::to_string(gBoardTick) + ".txt").c_str());
        std::fputs(line.c_str(), gLog);
        std::fflush(gLog);
    }
    gBoardTick++;
}

void OnAppUpdate() { gAppUpdate++; }

namespace {
bool NextAutoplayMove()
{
    if (gAutoplayLeft <= 0 || gBoardTick < 0 || gBoardTick < gAutoplayNextTick) return false;
    ::cs::Ref<Board> b = (::BejeweledLivePlus::GlobalMembers::EnsureCctor_(), ::BejeweledLivePlus::GlobalMembers::gApp)->mBoard;
    if (!b || !b->IsBoardStill() || !b->CanPlay() || b->IsGameSuspended()) return false;
    auto c = ::cs::New<::cs::Array<int32_t>>(4);
    if (!b->FindMove(c, gAutoplayMoves % 4, true, true) && !b->FindMove(c, 0, true, true)) return false;
    float s = ::BejeweledLivePlus::GlobalMembers::S(1.0f);
    gCur = TouchEvent();
    gCur.Game = true;
    gCur.When = gBoardTick;
    gCur.X = static_cast<float>(b->GetColScreenX((*c)[0]) + 50) * s + static_cast<float>(b->mX);
    gCur.Y = static_cast<float>(b->GetRowScreenY((*c)[1]) + 50) * s + static_cast<float>(b->mY);
    gCur.X2 = static_cast<float>(b->GetColScreenX((*c)[2]) + 50) * s + static_cast<float>(b->mX);
    gCur.Y2 = static_cast<float>(b->GetRowScreenY((*c)[3]) + 50) * s + static_cast<float>(b->mY);
    if (gLog)
    {
        std::fprintf(gLog, "move %d %d,%d>%d,%d\n", gBoardTick, (*c)[0], (*c)[1], (*c)[2], (*c)[3]);
        std::fflush(gLog);
    }
    gAutoplayLeft--;
    gAutoplayMoves++;
    return true;
}
}  // namespace

void Poll(const std::function<void(float, float, int, double, bool)>& send)
{
    double ms = gAppUpdate * 33.0;
    if (!gActive)
    {
        // A scripted touch that is due goes first; until then autoplay may move.
        bool due = false;
        if (gNext < gEvents.size())
        {
            const TouchEvent& n = gEvents[gNext];
            int now = n.Menu ? gAppUpdate : gBoardTick;
            due = now >= 0 && now >= n.When;
        }
        if (due)
            gCur = gEvents[gNext++];
        else if (!NextAutoplayMove())
            return;
        gActive = true;
        gStart = gCur.Menu ? gAppUpdate : gBoardTick;
        send(gCur.X, gCur.Y, TOUCH_BEGAN, ms, gCur.Game);
        return;
    }
    int cur = gCur.Menu ? gAppUpdate : gBoardTick;
    int len = gCur.Menu ? 6 : 12;
    int elapsed = cur - gStart;
    float t = (elapsed >= len) ? 1.0f : (static_cast<float>(elapsed) / static_cast<float>(len));
    float x = gCur.X + (gCur.X2 - gCur.X) * t;
    float y = gCur.Y + (gCur.Y2 - gCur.Y) * t;
    if (elapsed >= len)
    {
        send(x, y, TOUCH_ENDED, ms, gCur.Game);
        gActive = false;
        gAutoplayNextTick = gBoardTick + 20;
    }
    else
        send(x, y, TOUCH_MOVED, ms, gCur.Game);
}
}  // namespace BejeweledLivePlus::ReplayHooks
