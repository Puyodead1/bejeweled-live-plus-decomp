using System.Text.RegularExpressions;

namespace BejeweledServer;

/// <summary>Identifiers the game client uses, taken from the decompiled game.</summary>
public static partial class GameData
{
    /// <summary>
    /// Leaderboard ids are the game's <c>GameMode</c> enum values. Names are informational only.
    /// </summary>
    public static readonly IReadOnlyDictionary<int, string> Modes = new Dictionary<int, string>
    {
        [0] = "classic",
        [1] = "lightning",
        [2] = "diamond-mine",
        [3] = "zen",
        [4] = "butterfly",
        [5] = "ice-storm",
        [6] = "poker",
    };

    /// <summary>
    /// Achievement keys, as the game's badges name them (<c>Badge.mName</c>), spelling mistakes included.
    /// </summary>
    public static readonly IReadOnlyList<string> Achievements =
    [
        "Levelord",
        "Bejeweler_Gold",
        "Relic_Silver",
        "Relic_Platinum",
        "Chromatic_Gold",
        "Stellar_Gold",
        "Blaster_Gold",
        "Superstar",
        "Chain_reaction_Gold",
        "Lucky_Streak_Gold",
        "High_volatage_Bronze",
        "High_voltage_Platinum",
        "Bonanza_bronze",
        "Bonanza_Platinum",
        "Final_frenzy_Bronze",
        "Final_frenzy_Platinum",
        "Monarch_Silver",
        "Monarch_Platinum",
        "Bronze",
        "Platinum",
    ];

    private static readonly HashSet<string> AchievementSet = new(Achievements, StringComparer.Ordinal);

    public static bool IsAchievement(string key) => AchievementSet.Contains(key);

    public const int MaxGamertagLength = 15;

    /// <summary>Letters, digits, spaces, '_' and '-'; 1–15 characters; no leading or trailing space.</summary>
    [GeneratedRegex(@"^[A-Za-z0-9_\-](?:[A-Za-z0-9 _\-]{0,13}[A-Za-z0-9_\-])?$")]
    public static partial Regex GamertagPattern();

    public static bool IsValidGamertag(string? gamertag) => gamertag != null && GamertagPattern().IsMatch(gamertag);
}
