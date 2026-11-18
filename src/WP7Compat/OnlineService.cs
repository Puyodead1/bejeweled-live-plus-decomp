// Client for the self-hosted Bejeweled server (see /server), standing in for Xbox LIVE.
// Enabled when BEJEWELED_SERVER (or "server" in online.json in the save folder) names a server.
// Sign-in happens in the background at startup and is retried until the server answers.
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading.Tasks;
using Microsoft.Xna.Framework.GamerServices;

namespace WP7Compat.Online
{
    /// <summary>
    /// Runs gamer-services callbacks on the game thread, as XNA did, so the game's
    /// callback code never races its update loop. Pumped by GamerServicesComponent.Update.
    /// </summary>
    internal static class GamerDispatcher
    {
        private static readonly ConcurrentQueue<Action> sQueue = new ConcurrentQueue<Action>();

        public static void Post(Action action) => sQueue.Enqueue(action);

        public static void Pump()
        {
            while (sQueue.TryDequeue(out Action action))
            {
                try
                {
                    action();
                }
                catch (Exception e)
                {
                    OnlineService.Log("callback failed: " + e.Message);
                }
            }
        }
    }

    internal sealed class OnlineException : Exception
    {
        public OnlineException(string message, HttpStatusCode? status = null) : base(message) { Status = status; }
        public HttpStatusCode? Status { get; }
    }

    internal static class OnlineService
    {
        private const string SettingsFile = "online.json";
        private const int MaxGamertagLength = 15;

        private static readonly object sLock = new object();
        private static HttpClient sHttp;
        private static string sSettingsPath;
        private static JsonObject sSettings;
        private static string sToken;
        private static bool sStarted;

        public static bool Enabled => sHttp != null;

        public static SignedInGamer CurrentGamer { get; private set; }

        public static event Action<SignedInGamer> SignedIn;

        public static void Log(string message) => Console.Error.WriteLine("[online] " + message);

        /// <summary>Reads the settings and starts signing in. Safe to call more than once.</summary>
        public static void Start()
        {
            lock (sLock)
            {
                if (sStarted)
                {
                    return;
                }
                sStarted = true;
            }
            sSettingsPath = Path.Combine(WP7Compat.Storage.IsolatedStorageFile.GetUserStoreForApplication().RootPath, SettingsFile);
            sSettings = LoadSettings();
            string server = FirstNonEmpty(Environment.GetEnvironmentVariable("BEJEWELED_SERVER"), (string)sSettings["server"]);
            if (string.IsNullOrWhiteSpace(server))
            {
                return; // Offline, as before.
            }
            if (!Uri.TryCreate(server.Trim().TrimEnd('/') + "/", UriKind.Absolute, out Uri baseUri) ||
                (baseUri.Scheme != Uri.UriSchemeHttp && baseUri.Scheme != Uri.UriSchemeHttps))
            {
                Log("ignoring invalid server URL: " + server);
                return;
            }
            // A token belongs to the server that issued it.
            if (!string.Equals((string)sSettings["server"], baseUri.ToString(), StringComparison.OrdinalIgnoreCase))
            {
                sSettings.Remove("token");
            }
            sSettings["server"] = baseUri.ToString();
            sToken = (string)sSettings["token"];
            sHttp = new HttpClient { BaseAddress = baseUri, Timeout = TimeSpan.FromSeconds(10) };
            sHttp.DefaultRequestHeaders.UserAgent.ParseAdd("BejeweledLivePlus-Desktop/1.0");
            Task.Run(SignInLoop);
        }

        // ------------------------------------------------------------ sign-in

        private static async Task SignInLoop()
        {
            TimeSpan delay = TimeSpan.FromSeconds(15);
            while (true)
            {
                try
                {
                    string gamertag = await SignIn();
                    var gamer = new SignedInGamer(gamertag);
                    CurrentGamer = gamer;
                    Log($"signed in to {sHttp.BaseAddress} as \"{gamertag}\"");
                    GamerDispatcher.Post(() => SignedIn?.Invoke(gamer));
                    return;
                }
                catch (Exception e) when (e is HttpRequestException || e is TaskCanceledException || e is OnlineException)
                {
                    Log($"sign-in failed ({e.Message}); retrying in {delay.TotalSeconds:0}s");
                }
                await Task.Delay(delay);
                delay = TimeSpan.FromSeconds(Math.Min(delay.TotalSeconds * 2, 300));
            }
        }

        private static async Task<string> SignIn()
        {
            string wanted = DesiredGamertag(out bool explicitlySet);
            if (!string.IsNullOrEmpty(sToken))
            {
                using HttpResponseMessage me = await Send(HttpMethod.Get, "api/v1/players/me");
                if (me.IsSuccessStatusCode)
                {
                    string current = (string)(await ReadJson(me))["gamertag"];
                    if (explicitlySet && current != wanted)
                    {
                        using HttpResponseMessage renamed = await Send(HttpMethod.Patch, "api/v1/players/me", new JsonObject { ["gamertag"] = wanted });
                        if (renamed.IsSuccessStatusCode)
                        {
                            current = wanted;
                        }
                        else
                        {
                            Log($"could not rename to \"{wanted}\": {await Describe(renamed)}");
                        }
                    }
                    SaveSettings(current);
                    return current;
                }
                if (me.StatusCode != HttpStatusCode.Unauthorized)
                {
                    throw new OnlineException(await Describe(me), me.StatusCode);
                }
                Log("stored token was rejected; registering again");
                sToken = null;
            }
            return await Register(wanted);
        }

        private static async Task<string> Register(string wanted)
        {
            var random = new Random();
            string candidate = wanted;
            for (int attempt = 0; attempt < 10; attempt++)
            {
                var request = new HttpRequestMessage(HttpMethod.Post, "api/v1/players")
                {
                    Content = JsonContent(new JsonObject { ["gamertag"] = candidate }),
                };
                string key = FirstNonEmpty(Environment.GetEnvironmentVariable("BEJEWELED_REGISTRATION_KEY"), (string)sSettings["registrationKey"]);
                if (!string.IsNullOrEmpty(key))
                {
                    request.Headers.Add("X-Registration-Key", key);
                }
                using HttpResponseMessage response = await sHttp.SendAsync(request);
                if (response.IsSuccessStatusCode)
                {
                    JsonNode body = await ReadJson(response);
                    sToken = (string)body["token"];
                    string gamertag = (string)body["gamertag"];
                    SaveSettings(gamertag);
                    return gamertag;
                }
                if (response.StatusCode != HttpStatusCode.Conflict)
                {
                    throw new OnlineException(await Describe(response), response.StatusCode);
                }
                // Taken: try the name with a number on the end.
                string suffix = random.Next(10, 9999).ToString();
                candidate = wanted.Substring(0, Math.Min(wanted.Length, MaxGamertagLength - suffix.Length)).TrimEnd() + suffix;
            }
            throw new OnlineException("could not find a free gamertag");
        }

        private static string DesiredGamertag(out bool explicitlySet)
        {
            string env = Environment.GetEnvironmentVariable("BEJEWELED_GAMERTAG");
            explicitlySet = !string.IsNullOrWhiteSpace(env);
            string name = FirstNonEmpty(env, (string)sSettings["gamertag"], Environment.UserName, "Player");
            var sb = new StringBuilder();
            foreach (char c in name)
            {
                if (sb.Length == MaxGamertagLength)
                {
                    break;
                }
                if ((c < 128 && char.IsLetterOrDigit(c)) || c == '_' || c == '-' || c == ' ')
                {
                    sb.Append(c);
                }
            }
            string cleaned = sb.ToString().Trim();
            return cleaned.Length > 0 ? cleaned : "Player";
        }

        // ------------------------------------------------------------ game operations

        public static async Task<LeaderboardReader> ReadLeaderboard(LeaderboardIdentity id, int pageSize)
        {
            string period = id.Key == LeaderboardKey.BestScoreRecent || id.Key == LeaderboardKey.BestTimeRecent ? "today" : "all-time";
            using HttpResponseMessage response = await Send(HttpMethod.Get,
                $"api/v1/leaderboards/{id.GameMode}?period={period}&limit={Math.Clamp(pageSize, 1, 100)}");
            await EnsureSuccess(response);
            JsonNode body = await ReadJson(response);
            var entries = new List<LeaderboardEntry>();
            foreach (JsonNode e in body["entries"].AsArray())
            {
                var entry = new LeaderboardEntry { Gamer = new LeaderboardGamer((string)e["gamertag"]), Rating = (long)e["score"] };
                entry.Columns.SetValue("BestScore", (int)Math.Min((long)e["score"], int.MaxValue));
                entry.Columns.SetValue("TimeStamp", ((DateTimeOffset)e["achievedAt"]).LocalDateTime);
                entries.Add(entry);
            }
            long total = (long)body["total"];
            return new LeaderboardReader(entries, canPageDown: entries.Count < total);
        }

        public static void SubmitScore(int mode, long score)
        {
            if (CurrentGamer == null || mode < 0 || mode > 6)
            {
                return;
            }
            Task.Run(async () =>
            {
                try
                {
                    using HttpResponseMessage response = await Send(HttpMethod.Post, $"api/v1/leaderboards/{mode}/scores",
                        new JsonObject { ["score"] = score });
                    await EnsureSuccess(response);
                    JsonNode body = await ReadJson(response);
                    Log($"submitted {score} for mode {mode}: today #{body["today"]?["rank"]}, all-time #{body["allTime"]?["rank"]}");
                }
                catch (Exception e)
                {
                    Log($"score {score} for mode {mode} was not submitted: {e.Message}");
                }
            });
        }

        public static async Task<AchievementCollection> GetAchievements()
        {
            using HttpResponseMessage response = await Send(HttpMethod.Get, "api/v1/players/me/achievements");
            await EnsureSuccess(response);
            JsonNode body = await ReadJson(response);
            return new AchievementCollection(body["achievements"].AsArray().Select(a => new Achievement
            {
                Key = (string)a["key"],
                Name = (string)a["key"],
                IsEarned = (bool)a["earned"],
            }).ToList());
        }

        public static async Task AwardAchievement(string key)
        {
            using HttpResponseMessage response = await Send(HttpMethod.Put, "api/v1/players/me/achievements/" + Uri.EscapeDataString(key));
            await EnsureSuccess(response);
            if (response.StatusCode == HttpStatusCode.Created)
            {
                Log("achievement unlocked: " + key);
            }
        }

        // ------------------------------------------------------------ plumbing

        private static async Task<HttpResponseMessage> Send(HttpMethod method, string path, JsonNode body = null)
        {
            var request = new HttpRequestMessage(method, path);
            if (!string.IsNullOrEmpty(sToken))
            {
                request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", sToken);
            }
            if (body != null)
            {
                request.Content = JsonContent(body);
            }
            return await sHttp.SendAsync(request);
        }

        private static StringContent JsonContent(JsonNode body) =>
            new StringContent(body.ToJsonString(), Encoding.UTF8, "application/json");

        private static async Task<JsonNode> ReadJson(HttpResponseMessage response) =>
            JsonNode.Parse(await response.Content.ReadAsStringAsync());

        private static async Task EnsureSuccess(HttpResponseMessage response)
        {
            if (!response.IsSuccessStatusCode)
            {
                throw new OnlineException(await Describe(response), response.StatusCode);
            }
        }

        private static async Task<string> Describe(HttpResponseMessage response)
        {
            string detail = null;
            try
            {
                JsonNode problem = JsonNode.Parse(await response.Content.ReadAsStringAsync());
                detail = (string)problem?["detail"] ?? (string)problem?["title"];
            }
            catch (Exception)
            {
            }
            return $"HTTP {(int)response.StatusCode}" + (detail != null ? ": " + detail : string.Empty);
        }

        private static JsonObject LoadSettings()
        {
            try
            {
                if (File.Exists(sSettingsPath) && JsonNode.Parse(File.ReadAllText(sSettingsPath)) is JsonObject obj)
                {
                    return obj;
                }
            }
            catch (Exception e)
            {
                Log($"could not read {sSettingsPath}: {e.Message}");
            }
            return new JsonObject();
        }

        private static void SaveSettings(string gamertag)
        {
            lock (sLock)
            {
                sSettings["gamertag"] = gamertag;
                sSettings["token"] = sToken;
                try
                {
                    File.WriteAllText(sSettingsPath, sSettings.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
                }
                catch (Exception e)
                {
                    Log($"could not save {sSettingsPath}: {e.Message}");
                }
            }
        }

        private static string FirstNonEmpty(params string[] values) => values.FirstOrDefault(v => !string.IsNullOrWhiteSpace(v));
    }
}
