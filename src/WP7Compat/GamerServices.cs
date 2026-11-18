// Desktop stand-ins for the Windows Phone 7 Xbox LIVE GamerServices API.
// There is no Xbox LIVE on desktop. The game is always the full (non-trial) version.
// With no server configured, nobody is ever signed in and online features fail exactly
// as they did on an offline phone (the game already handles that). When BEJEWELED_SERVER
// points at a self-hosted server (see /server), the leaderboard and achievement calls
// below are backed by it instead; see WP7Compat.Online.OnlineService.
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using WP7Compat.Online;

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

    /// <summary>An operation running against the server; its callback runs on the game thread.</summary>
    internal sealed class GamerAsyncResult : IAsyncResult
    {
        private readonly ManualResetEvent mDone = new ManualResetEvent(false);
        private object mResult;
        private Exception mError;

        private GamerAsyncResult(object state) { AsyncState = state; }

        public object AsyncState { get; }
        public WaitHandle AsyncWaitHandle => mDone;
        public bool CompletedSynchronously => false;
        public bool IsCompleted { get; private set; }

        public static GamerAsyncResult Start<T>(Func<Task<T>> operation, AsyncCallback callback, object state)
        {
            var ar = new GamerAsyncResult(state);
            Task.Run(async () =>
            {
                try
                {
                    ar.mResult = await operation();
                }
                catch (Exception e)
                {
                    ar.mError = e;
                }
                ar.IsCompleted = true;
                ar.mDone.Set();
                if (callback != null)
                {
                    GamerDispatcher.Post(() => callback(ar));
                }
            });
            return ar;
        }

        public static T End<T>(IAsyncResult result)
        {
            if (!(result is GamerAsyncResult ar))
            {
                throw new ArgumentException("Not a gamer services operation.", nameof(result));
            }
            ar.mDone.WaitOne();
            if (ar.mError != null)
            {
                throw new GamerPrivilegeException(ar.mError.Message, ar.mError);
            }
            return (T)ar.mResult;
        }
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

    /// <summary>Starts the online service and runs its callbacks on the game thread each update.</summary>
    public class GamerServicesComponent : GameComponent
    {
        public GamerServicesComponent(Game game) : base(game)
        {
            OnlineService.Start();
        }

        public override void Update(GameTime gameTime)
        {
            GamerDispatcher.Pump();
            base.Update(gameTime);
        }
    }

    public class GameUpdateRequiredException : Exception
    {
        public GameUpdateRequiredException() { }
        public GameUpdateRequiredException(string message) : base(message) { }
    }

    public class GamerPrivilegeException : Exception
    {
        public GamerPrivilegeException() { }
        public GamerPrivilegeException(string message, Exception inner = null) : base(message, inner) { }
    }

    public class GamerProfile
    {
        public Stream GetGamerPicture() => null;
    }

    public abstract class Gamer
    {
        protected Gamer(string gamertag) { Gamertag = gamertag ?? string.Empty; }

        public string Gamertag { get; }
        public static SignedInGamerCollection SignedInGamers { get; } = new SignedInGamerCollection();

        // The server has no gamer pictures.
        public IAsyncResult BeginGetProfile(AsyncCallback callback, object state) => throw new GamerPrivilegeException();
        public GamerProfile EndGetProfile(IAsyncResult result) => throw new GamerPrivilegeException();

        public override string ToString() => Gamertag;
    }

    /// <summary>A gamer that appears in a leaderboard.</summary>
    public sealed class LeaderboardGamer : Gamer
    {
        public LeaderboardGamer(string gamertag) : base(gamertag) { }
    }

    public class SignedInGamerCollection : ReadOnlyCollection<SignedInGamer>
    {
        public SignedInGamerCollection() : base(new List<SignedInGamer>()) { }
        public SignedInGamer this[PlayerIndex index] => index == PlayerIndex.One ? OnlineService.CurrentGamer : null;
    }

    public class SignedInEventArgs : EventArgs
    {
        public SignedInEventArgs(SignedInGamer gamer) { Gamer = gamer; }
        public SignedInGamer Gamer { get; }
    }

    public sealed class SignedInGamer : Gamer
    {
        private static readonly object sLock = new object();
        private static EventHandler<SignedInEventArgs> sSignedIn;

        static SignedInGamer()
        {
            OnlineService.SignedIn += gamer =>
            {
                EventHandler<SignedInEventArgs> handlers;
                lock (sLock)
                {
                    handlers = sSignedIn;
                }
                handlers?.Invoke(null, new SignedInEventArgs(gamer));
            };
        }

        internal SignedInGamer(string gamertag) : base(gamertag) { }

        /// <summary>
        /// Raised on the game thread when sign-in completes. A handler added after that
        /// still hears about the signed-in gamer, as XNA did for gamers signed in at startup.
        /// </summary>
        public static event EventHandler<SignedInEventArgs> SignedIn
        {
            add
            {
                lock (sLock)
                {
                    sSignedIn += value;
                }
                SignedInGamer current = OnlineService.CurrentGamer;
                if (current != null && value != null)
                {
                    GamerDispatcher.Post(() => value(null, new SignedInEventArgs(current)));
                }
            }
            remove
            {
                lock (sLock)
                {
                    sSignedIn -= value;
                }
            }
        }

        public static event EventHandler<EventArgs> SignedOut { add { } remove { } }

        public LeaderboardWriter LeaderboardWriter { get; } = new LeaderboardWriter();

        public IAsyncResult BeginAwardAchievement(string key, AsyncCallback callback, object state) =>
            GamerAsyncResult.Start(async () => { await OnlineService.AwardAchievement(key); return true; }, callback, state);

        public void EndAwardAchievement(IAsyncResult result) => GamerAsyncResult.End<bool>(result);

        public IAsyncResult BeginGetAchievements(AsyncCallback callback, object state) =>
            GamerAsyncResult.Start(OnlineService.GetAchievements, callback, state);

        public AchievementCollection EndGetAchievements(IAsyncResult result) => GamerAsyncResult.End<AchievementCollection>(result);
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
        public AchievementCollection(IList<Achievement> achievements) : base(achievements) { }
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
        public DateTime GetValueDateTime(string key) => mValues.TryGetValue(key, out var v) ? (DateTime)v : default;
        public void SetValue(string key, int value) => mValues[key] = value;
        public void SetValue(string key, DateTime value) => mValues[key] = value;
    }

    public class LeaderboardEntry
    {
        private readonly Action<long> mOnRatingWritten;
        private long mRating;

        public LeaderboardEntry() { }
        internal LeaderboardEntry(Action<long> onRatingWritten) { mOnRatingWritten = onRatingWritten; }

        public Gamer Gamer { get; set; }

        /// <summary>Writing the rating of an entry from a LeaderboardWriter submits it as a score.</summary>
        public long Rating
        {
            get => mRating;
            set
            {
                mRating = value;
                mOnRatingWritten?.Invoke(value);
            }
        }

        public PropertyDictionary Columns { get; } = new PropertyDictionary();
    }

    public class LeaderboardWriter
    {
        public LeaderboardEntry GetLeaderboard(LeaderboardIdentity id) =>
            new LeaderboardEntry(score => OnlineService.SubmitScore(id.GameMode, score));
    }

    public sealed class LeaderboardReader : IDisposable
    {
        internal LeaderboardReader(IList<LeaderboardEntry> entries, bool canPageDown)
        {
            Entries = new ReadOnlyCollection<LeaderboardEntry>(entries);
            CanPageDown = canPageDown;
        }

        public ReadOnlyCollection<LeaderboardEntry> Entries { get; }

        /// <summary>
        /// Reads the top <paramref name="pageSize"/> entries. The game numbers its rows 1..n, so
        /// the page always starts at the top rather than around <paramref name="pivot"/>.
        /// </summary>
        public static IAsyncResult BeginRead(LeaderboardIdentity id, Gamer pivot, int pageSize,
            AsyncCallback callback, object state)
        {
            if (!OnlineService.Enabled)
            {
                throw new GamerPrivilegeException();
            }
            return GamerAsyncResult.Start(() => OnlineService.ReadLeaderboard(id, pageSize), callback, state);
        }

        public static LeaderboardReader EndRead(IAsyncResult result) => GamerAsyncResult.End<LeaderboardReader>(result);

        public bool CanPageUp => false;
        public bool CanPageDown { get; }
        public void Dispose() { }
    }
}
