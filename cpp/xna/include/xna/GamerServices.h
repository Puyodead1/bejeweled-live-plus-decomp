// Microsoft.Xna.Framework.GamerServices without Xbox LIVE: the full (non-trial) game, nobody signed in, so online
// features fail the way they did on an offline phone, which the game handles. Message boxes are dismissed at once.
// (The desktop C# port can use a self-hosted server here; see server/. Not wired up in the C++ port yet.)
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "bcl/Collections.h"
#include "bcl/System.h"
#include "xna/Game.h"

namespace Microsoft::Xna::Framework::GamerServices {

namespace xgs = ::Microsoft::Xna::Framework::GamerServices;
using AsyncCallback = ::cs::Delegate<void(::cs::Ref<::System::IAsyncResult>)>;

class CompletedAsyncResult : public ::System::IAsyncResult
{
public:
    explicit CompletedAsyncResult(const ::cs::Ref<::cs::Object>& state) : state_(state) {}
    ::cs::Ref<::cs::Object> AsyncState() override { return state_; }

private:
    ::cs::Ref<::cs::Object> state_;
};

class GameUpdateRequiredException : public ::cs::Exception
{
public:
    GameUpdateRequiredException() {}
};

class GamerPrivilegeException : public ::cs::Exception
{
public:
    GamerPrivilegeException() {}
};

class GamerProfile : public virtual ::cs::Object
{
public:
    GamerProfile() {}
    ::cs::Ref<::cs::Stream> GetGamerPicture() { return nullptr; }
};

class SignedInGamerCollection;

class Gamer : public virtual ::cs::Object
{
public:
    Gamer() {}
    explicit Gamer(const ::cs::String& gamertag) : gamertag_(gamertag) {}
    ::cs::Ref<::System::IAsyncResult> BeginGetProfile(const ::cs::Ref<AsyncCallback>&, const ::cs::Ref<::cs::Object>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    ::cs::Ref<GamerProfile> EndGetProfile(const ::cs::Ref<::System::IAsyncResult>&) { ::cs::Throw(::cs::New<GamerPrivilegeException>()); }
    ::cs::String Gamertag() { return gamertag_.IsNull() ? ::cs::String::Empty : gamertag_; }
    static ::cs::Ref<SignedInGamerCollection> SignedInGamers();
    ::cs::String ToString() override { return Gamertag(); }

private:
    ::cs::String gamertag_;
};

class Achievement : public virtual ::cs::Object
{
public:
    Achievement() {}
    bool IsEarned() { return earned_; }
    void SetIsEarned(bool v) { earned_ = v; }
    ::cs::String Key() { return key_; }
    void SetKey(const ::cs::String& v) { key_ = v; }

private:
    bool earned_ = false;
    ::cs::String key_ = ::cs::String::Empty;
};

class AchievementCollection : public ::System::Collections::ObjectModel::ReadOnlyCollection<::cs::Ref<Achievement>>
{
public:
    AchievementCollection() {}
    ::cs::Ref<Achievement>* begin() { return ReadOnlyCollection::begin(); }
    ::cs::Ref<Achievement>* end() { return ReadOnlyCollection::end(); }
};

struct LeaderboardIdentity
{
    LeaderboardKey Key{};
    int32_t GameMode = 0;

    LeaderboardIdentity() = default;
    static LeaderboardIdentity Create(LeaderboardKey key, int32_t gameMode)
    {
        LeaderboardIdentity id;
        id.Key = key;
        id.GameMode = gameMode;
        return id;
    }
    bool Equals(const LeaderboardIdentity& o) const { return Key == o.Key && GameMode == o.GameMode; }
    int32_t GetHashCode() const { return int32_t(Key) * 31 + GameMode; }
};

class PropertyDictionary : public virtual ::cs::Object
{
public:
    PropertyDictionary() {}
    int32_t GetValueInt32(const ::cs::String& key);
    void SetValue(const ::cs::String& key, const ::cs::DateTime& value);
    void SetValue(const ::cs::String& key, int32_t value);

private:
    std::vector<std::pair<std::u16string, int64_t>> values_;
};

class LeaderboardEntry : public virtual ::cs::Object
{
public:
    LeaderboardEntry() {}
    ::cs::Ref<PropertyDictionary> Columns() { return columns_; }
    ::cs::Ref<xgs::Gamer> Gamer() { return gamer_; }
    void SetGamer(const ::cs::Ref<xgs::Gamer>& v) { gamer_ = v; }
    int64_t Rating() { return rating_; }
    void SetRating(int64_t v) { rating_ = v; }

private:
    ::cs::Ref<PropertyDictionary> columns_ = ::cs::New<PropertyDictionary>();
    ::cs::Ref<xgs::Gamer> gamer_;
    int64_t rating_ = 0;
};

class LeaderboardReader : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    LeaderboardReader() {}
    void Dispose() override {}
    static ::cs::Ref<::System::IAsyncResult> BeginRead(const LeaderboardIdentity&, const ::cs::Ref<xgs::Gamer>&, int32_t,
                                                       const ::cs::Ref<AsyncCallback>&, const ::cs::Ref<::cs::Object>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    static ::cs::Ref<LeaderboardReader> EndRead(const ::cs::Ref<::System::IAsyncResult>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    bool CanPageDown() { return false; }
    bool CanPageUp() { return false; }
    ::cs::Ref<::System::Collections::ObjectModel::ReadOnlyCollection<::cs::Ref<LeaderboardEntry>>> Entries() { return entries_; }

private:
    ::cs::Ref<::System::Collections::ObjectModel::ReadOnlyCollection<::cs::Ref<LeaderboardEntry>>> entries_ =
        ::cs::New<::System::Collections::ObjectModel::ReadOnlyCollection<::cs::Ref<LeaderboardEntry>>>();
};

class LeaderboardWriter : public virtual ::cs::Object
{
public:
    LeaderboardWriter() {}
    ::cs::Ref<LeaderboardEntry> GetLeaderboard(const LeaderboardIdentity&) { return ::cs::New<LeaderboardEntry>(); }
};

class SignedInGamer;

class SignedInEventArgs : public ::System::EventArgs
{
public:
    SignedInEventArgs() {}
    explicit SignedInEventArgs(const ::cs::Ref<SignedInGamer>& gamer) : gamer_(gamer) {}
    ::cs::Ref<SignedInGamer> Gamer() { return gamer_; }

private:
    ::cs::Ref<SignedInGamer> gamer_;
};

class SignedInGamer : public xgs::Gamer
{
public:
    SignedInGamer() {}
    ::cs::Ref<::System::IAsyncResult> BeginAwardAchievement(const ::cs::String&, const ::cs::Ref<AsyncCallback>&, const ::cs::Ref<::cs::Object>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    ::cs::Ref<::System::IAsyncResult> BeginGetAchievements(const ::cs::Ref<AsyncCallback>&, const ::cs::Ref<::cs::Object>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    void EndAwardAchievement(const ::cs::Ref<::System::IAsyncResult>&) { ::cs::Throw(::cs::New<GamerPrivilegeException>()); }
    ::cs::Ref<AchievementCollection> EndGetAchievements(const ::cs::Ref<::System::IAsyncResult>&)
    {
        ::cs::Throw(::cs::New<GamerPrivilegeException>());
    }
    ::cs::Ref<xgs::LeaderboardWriter> LeaderboardWriter() { return writer_; }
    static inline ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<SignedInEventArgs>)>> SignedIn{};

private:
    ::cs::Ref<xgs::LeaderboardWriter> writer_ = ::cs::New<xgs::LeaderboardWriter>();
};

class SignedInGamerCollection : public ::System::Collections::ObjectModel::ReadOnlyCollection<::cs::Ref<SignedInGamer>>
{
public:
    SignedInGamerCollection() {}
    ::cs::Ref<SignedInGamer>* begin() { return ReadOnlyCollection::begin(); }
    ::cs::Ref<SignedInGamer>* end() { return ReadOnlyCollection::end(); }
    ::cs::Ref<SignedInGamer> get_Item(::Microsoft::Xna::Framework::PlayerIndex) { return nullptr; }
};

inline ::cs::Ref<SignedInGamerCollection> Gamer::SignedInGamers()
{
    static ::cs::Ref<SignedInGamerCollection> gamers = ::cs::New<SignedInGamerCollection>();
    return gamers;
}

class GamerServicesComponent : public ::Microsoft::Xna::Framework::GameComponent
{
public:
    GamerServicesComponent() {}
    explicit GamerServicesComponent(const ::cs::Ref<::Microsoft::Xna::Framework::Game>& game) : GameComponent(game) {}
    void Dispose() override {}
};

class Guide : public virtual ::cs::Object
{
public:
    Guide() {}
    // No system message box: behave as if the user dismissed it.
    template <class Seq2_>
    static ::cs::Ref<::System::IAsyncResult> BeginShowMessageBox(const ::cs::String&, const ::cs::String&, const Seq2_&, int32_t,
                                                                 MessageBoxIcon, const ::cs::Ref<AsyncCallback>& callback,
                                                                 const ::cs::Ref<::cs::Object>& state)
    {
        ::cs::Ref<::System::IAsyncResult> result = ::cs::New<CompletedAsyncResult>(state);
        if (callback) callback->Invoke(result);
        return result;
    }
    static ::cs::Nullable<int32_t> EndShowMessageBox(const ::cs::Ref<::System::IAsyncResult>&) { return {}; }
    static bool IsTrialMode() { return false; }
    static bool IsVisible() { return false; }
    static void ShowMarketplace(::Microsoft::Xna::Framework::PlayerIndex) {}
    static bool SimulateTrialMode() { return simulateTrial_; }
    static void SetSimulateTrialMode(bool v) { simulateTrial_ = v; }

private:
    static inline bool simulateTrial_ = false;
};

}  // namespace Microsoft::Xna::Framework::GamerServices
