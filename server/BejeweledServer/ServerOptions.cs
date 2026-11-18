namespace BejeweledServer;

/// <summary>Settings bound from the "Server" configuration section (appsettings.json or Server__* env vars).</summary>
public sealed class ServerOptions
{
    /// <summary>SQLite database file. Relative paths are resolved against the working directory.</summary>
    public string DatabasePath { get; set; } = "data/bejeweled.db";

    /// <summary>
    /// When set, creating a player requires the header <c>X-Registration-Key</c> with this value.
    /// Use it to keep a server private to friends.
    /// </summary>
    public string? RegistrationKey { get; set; }

    /// <summary>When set, enables the /api/v1/admin endpoints with <c>Authorization: Bearer &lt;AdminKey&gt;</c>.</summary>
    public string? AdminKey { get; set; }

    /// <summary>Length of the "Today" leaderboard window, in hours (rolling).</summary>
    public int TodayWindowHours { get; set; } = 24;

    /// <summary>Requests per minute per client IP for write endpoints.</summary>
    public int WritesPerMinute { get; set; } = 60;

    /// <summary>Player registrations per hour per client IP.</summary>
    public int RegistrationsPerHour { get; set; } = 10;

    /// <summary>Honour X-Forwarded-For / X-Forwarded-Proto. Enable only behind a reverse proxy you control.</summary>
    public bool TrustForwardedHeaders { get; set; }
}
