// Offline stand-ins for the Windows Phone 7 Xbox LIVE GamerServices API.
// On desktop there is no Xbox LIVE: nobody is ever signed in, the game is always
// the full (non-trial) version, and online leaderboards/achievements are unavailable.
// The game already handles the "not signed in" case, so these only need to
// compile and behave like an offline phone.
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Threading;

namespace Microsoft.Xna.Framework.GamerServices
{
    public enum MessageBoxIcon { None, Error, Warning, Alert }

    internal sealed class CompletedAsyncResult : IAsyncResult
    {
        public CompletedAsyncResult(object state, object result = null) { AsyncState = state; Result = result; }
        public object Result { get; }
        public object AsyncState { get; }
        public WaitHandle AsyncWaitHandle { get; } = new ManualResetEvent(true);
        public bool CompletedSynchronously => true;
        public bool IsCompleted => true;
    }

    public static class Guide
    {
        public static bool IsVisible => false;
        public static bool IsTrialMode => false;
        public static bool SimulateTrialMode { get; set; }

        public static void ShowMarketplace(PlayerIndex player) { }

        public static IAsyncResult BeginShowMessageBox(string title, string text, IEnumerable<string> buttons,
            int focusButton, MessageBoxIcon icon, AsyncCallback callback, object state)
        {
            // No system message box on desktop; behave as if the user dismissed it.
            var result = new CompletedAsyncResult(state, null);
            callback?.Invoke(result);
            return result;
        }

        public static int? EndShowMessageBox(IAsyncResult result) => (result as CompletedAsyncResult)?.Result as int?;
    }

    public class GamerServicesComponent : GameComponent
    {
        public GamerServicesComponent(Game game) : base(game) { }
    }

    public class GameUpdateRequiredException : Exception
    {
        public GameUpdateRequiredException() { }
        public GameUpdateRequiredException(string message) : base(message) { }
    }

    public class GamerPrivilegeException : Exception { }

    public class GamerProfile
    {
        public Stream GetGamerPicture() => null;
    }

    public abstract class Gamer
    {
        public string Gamertag { get; protected set; } = string.Empty;
        public static SignedInGamerCollection SignedInGamers { get; } = new SignedInGamerCollection();

        public IAsyncResult BeginGetProfile(AsyncCallback callback, object state) => throw new GamerPrivilegeException();
        public GamerProfile EndGetProfile(IAsyncResult result) => throw new GamerPrivilegeException();
    }

    public class SignedInGamerCollection : ReadOnlyCollection<SignedInGamer>
    {
        public SignedInGamerCollection() : base(new List<SignedInGamer>()) { }
        public SignedInGamer this[PlayerIndex index] => null;
    }

    public class SignedInEventArgs : EventArgs
    {
        public SignedInEventArgs(SignedInGamer gamer) { Gamer = gamer; }
        public SignedInGamer Gamer { get; }
    }

    public sealed class SignedInGamer : Gamer
    {
        public static event EventHandler<SignedInEventArgs> SignedIn { add { } remove { } }
        public static event EventHandler<EventArgs> SignedOut { add { } remove { } }

        public LeaderboardWriter LeaderboardWriter => null;

        public IAsyncResult BeginAwardAchievement(string key, AsyncCallback callback, object state) => throw new GamerPrivilegeException();
        public void EndAwardAchievement(IAsyncResult result) { }
        public IAsyncResult BeginGetAchievements(AsyncCallback callback, object state) => throw new GamerPrivilegeException();
        public AchievementCollection EndGetAchievements(IAsyncResult result) => new AchievementCollection();
    }

    public class Achievement
    {
        public string Key { get; set; } = string.Empty;
        public string Name { get; set; } = string.Empty;
        public bool IsEarned { get; set; }
    }

    public class AchievementCollection : ReadOnlyCollection<Achievement>
    {
        public AchievementCollection() : base(new List<Achievement>()) { }
    }

    public enum LeaderboardKey { BestScoreLifeTime, BestScoreRecent, BestTimeLifeTime, BestTimeRecent }

    public struct LeaderboardIdentity
    {
        public LeaderboardKey Key { get; set; }
        public int GameMode { get; set; }
        public static LeaderboardIdentity Create(LeaderboardKey key, int gameMode) =>
            new LeaderboardIdentity { Key = key, GameMode = gameMode };
    }

    public class PropertyDictionary
    {
        private readonly Dictionary<string, object> mValues = new Dictionary<string, object>();
        public int GetValueInt32(string key) => mValues.TryGetValue(key, out var v) ? Convert.ToInt32(v) : 0;
        public void SetValue(string key, int value) => mValues[key] = value;
        public void SetValue(string key, DateTime value) => mValues[key] = value;
    }

    public class LeaderboardEntry
    {
        public Gamer Gamer { get; set; }
        public long Rating { get; set; }
        public PropertyDictionary Columns { get; } = new PropertyDictionary();
    }

    public class LeaderboardWriter
    {
        public LeaderboardEntry GetLeaderboard(LeaderboardIdentity id) => new LeaderboardEntry();
    }

    public sealed class LeaderboardReader : IDisposable
    {
        public ReadOnlyCollection<LeaderboardEntry> Entries { get; } =
            new ReadOnlyCollection<LeaderboardEntry>(new List<LeaderboardEntry>());

        public static IAsyncResult BeginRead(LeaderboardIdentity id, Gamer pivot, int pageSize,
            AsyncCallback callback, object state) => throw new GamerPrivilegeException();
        public static LeaderboardReader EndRead(IAsyncResult result) => new LeaderboardReader();
        public bool CanPageUp => false;
        public bool CanPageDown => false;
        public void Dispose() { }
    }
}
