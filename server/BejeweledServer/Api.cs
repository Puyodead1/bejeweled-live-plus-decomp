using System.Security.Cryptography;
using System.Text;
using Microsoft.Extensions.Options;

namespace BejeweledServer;

public sealed record CreatePlayerRequest(string? Gamertag);
public sealed record RenamePlayerRequest(string? Gamertag);
public sealed record SubmitScoreRequest(long? Score);

public sealed record PlayerResponse(long Id, string Gamertag, DateTimeOffset CreatedAt);
public sealed record CreatedPlayerResponse(long Id, string Gamertag, DateTimeOffset CreatedAt, string Token);
public sealed record ModeResponse(int Id, string Name);
public sealed record LeaderboardEntryResponse(long Rank, string Gamertag, long Score, DateTimeOffset AchievedAt);
public sealed record LeaderboardResponse(
    int Mode, string ModeName, string Period, long Total, int Offset, IReadOnlyList<LeaderboardEntryResponse> Entries,
    LeaderboardEntryResponse? Me);
public sealed record ScoreStanding(long Rank, long Score);
public sealed record SubmitScoreResponse(ScoreStanding Today, ScoreStanding AllTime);
public sealed record AchievementResponse(string Key, bool Earned, DateTimeOffset? EarnedAt);
public sealed record AchievementListResponse(IReadOnlyList<AchievementResponse> Achievements);

public static class Api
{
    public const string WritePolicy = "writes";
    public const string RegisterPolicy = "register";
    public const int MaxPageSize = 100;

    private const string PlayerItem = "player";

    public static void Map(WebApplication app)
    {
        app.MapGet("/health", () => Results.Ok(new { status = "ok" }));

        var v1 = app.MapGroup("/api/v1");

        v1.MapGet("/modes", () => GameData.Modes.Select(m => new ModeResponse(m.Key, m.Value)));

        v1.MapPost("/players", CreatePlayer).RequireRateLimiting(RegisterPolicy);

        var me = v1.MapGroup("/players/me").AddEndpointFilter(RequirePlayer);
        me.MapGet("", (HttpContext ctx) => ToResponse(CurrentPlayer(ctx)));
        me.MapPatch("", RenamePlayer).RequireRateLimiting(WritePolicy);
        me.MapDelete("", (HttpContext ctx, Database db) =>
        {
            db.DeletePlayer(CurrentPlayer(ctx).Id);
            return Results.NoContent();
        }).RequireRateLimiting(WritePolicy);
        me.MapGet("/achievements", (HttpContext ctx, Database db) => ListAchievements(db, CurrentPlayer(ctx)));
        me.MapPut("/achievements/{key}", AwardAchievement).RequireRateLimiting(WritePolicy);

        v1.MapGet("/leaderboards/{mode:int}", GetLeaderboard);
        v1.MapPost("/leaderboards/{mode:int}/scores", SubmitScore)
            .AddEndpointFilter(RequirePlayer)
            .RequireRateLimiting(WritePolicy);

        var admin = v1.MapGroup("/admin").AddEndpointFilter(RequireAdmin);
        admin.MapDelete("/players/{gamertag}", (string gamertag, Database db) =>
        {
            Player? player = db.FindPlayerByGamertag(gamertag);
            return player != null && db.DeletePlayer(player.Id) ? Results.NoContent() : NotFound("No such player.");
        });
        admin.MapDelete("/players/{gamertag}/scores", (string gamertag, int? mode, Database db) =>
        {
            Player? player = db.FindPlayerByGamertag(gamertag);
            return player == null
                ? NotFound("No such player.")
                : Results.Ok(new { deleted = db.DeleteScores(player.Id, mode) });
        });
    }

    // ---------------------------------------------------------------- players

    private static IResult CreatePlayer(CreatePlayerRequest? body, HttpContext ctx, Database db, IOptions<ServerOptions> options)
    {
        string? key = options.Value.RegistrationKey;
        if (!string.IsNullOrEmpty(key) && !SecretEquals(ctx.Request.Headers["X-Registration-Key"].ToString(), key))
        {
            return Results.Problem(statusCode: StatusCodes.Status403Forbidden, title: "Registration key required",
                detail: "This server only accepts new players that send the right X-Registration-Key header.");
        }
        string? gamertag = body?.Gamertag;
        if (!GameData.IsValidGamertag(gamertag))
        {
            return InvalidGamertag();
        }
        var created = db.CreatePlayer(gamertag!);
        if (created is null)
        {
            return GamertagTaken();
        }
        var (player, token) = created.Value;
        return Results.Created("/api/v1/players/me", new CreatedPlayerResponse(player.Id, player.Gamertag, player.CreatedAt, token));
    }

    private static IResult RenamePlayer(RenamePlayerRequest? body, HttpContext ctx, Database db)
    {
        string? gamertag = body?.Gamertag;
        if (!GameData.IsValidGamertag(gamertag))
        {
            return InvalidGamertag();
        }
        Player player = CurrentPlayer(ctx);
        if (!db.RenamePlayer(player.Id, gamertag!))
        {
            return GamertagTaken();
        }
        return Results.Ok(ToResponse(player with { Gamertag = gamertag! }));
    }

    // ---------------------------------------------------------------- leaderboards

    private static IResult GetLeaderboard(int mode, string? period, int? offset, int? limit, HttpContext ctx, Database db,
        IOptions<ServerOptions> options)
    {
        if (!GameData.Modes.TryGetValue(mode, out string? modeName))
        {
            return NotFound("No such game mode.");
        }
        period ??= "all-time";
        if (!TryGetWindowStart(period, options.Value, out DateTimeOffset since))
        {
            return Results.ValidationProblem(new Dictionary<string, string[]>
            {
                ["period"] = ["Use \"today\" or \"all-time\"."],
            });
        }
        int skip = Math.Max(offset ?? 0, 0);
        int take = Math.Clamp(limit ?? 10, 1, MaxPageSize);
        var (entries, total) = db.GetLeaderboard(mode, since, skip, take);

        // The caller's own standing is included when they send their token, so a client can
        // highlight it even when it is outside the page.
        LeaderboardEntryResponse? me = null;
        if (TryAuthenticate(ctx, db, out Player? player))
        {
            RankedScore? mine = db.GetRank(mode, since, player!.Id);
            me = mine is null ? null : ToResponse(mine);
        }
        return Results.Ok(new LeaderboardResponse(mode, modeName, period, total, skip, entries.Select(ToResponse).ToList(), me));
    }

    private static IResult SubmitScore(int mode, SubmitScoreRequest? body, HttpContext ctx, Database db, IOptions<ServerOptions> options)
    {
        if (!GameData.Modes.ContainsKey(mode))
        {
            return NotFound("No such game mode.");
        }
        long? score = body?.Score;
        if (score is null or < 0 or > int.MaxValue)
        {
            return Results.ValidationProblem(new Dictionary<string, string[]>
            {
                ["score"] = [$"Must be a whole number from 0 to {int.MaxValue}."],
            });
        }
        Player player = CurrentPlayer(ctx);
        db.AddScore(player.Id, mode, score.Value, DateTimeOffset.UtcNow);

        TryGetWindowStart("today", options.Value, out DateTimeOffset todayStart);
        RankedScore today = db.GetRank(mode, todayStart, player.Id)!;
        RankedScore allTime = db.GetRank(mode, DateTimeOffset.UnixEpoch, player.Id)!;
        return Results.Created($"/api/v1/leaderboards/{mode}",
            new SubmitScoreResponse(new ScoreStanding(today.Rank, today.Score), new ScoreStanding(allTime.Rank, allTime.Score)));
    }

    private static bool TryGetWindowStart(string period, ServerOptions options, out DateTimeOffset since)
    {
        switch (period)
        {
            case "today":
                since = DateTimeOffset.UtcNow.AddHours(-Math.Max(options.TodayWindowHours, 1));
                return true;
            case "all-time":
                since = DateTimeOffset.UnixEpoch;
                return true;
            default:
                since = default;
                return false;
        }
    }

    // ---------------------------------------------------------------- achievements

    private static AchievementListResponse ListAchievements(Database db, Player player)
    {
        var earned = db.GetAchievements(player.Id).ToDictionary(a => a.Key, a => a.EarnedAt, StringComparer.Ordinal);
        return new AchievementListResponse(GameData.Achievements
            .Select(key => earned.TryGetValue(key, out var at)
                ? new AchievementResponse(key, true, at)
                : new AchievementResponse(key, false, null))
            .ToList());
    }

    private static IResult AwardAchievement(string key, HttpContext ctx, Database db)
    {
        if (!GameData.IsAchievement(key))
        {
            return NotFound("No such achievement.");
        }
        Player player = CurrentPlayer(ctx);
        bool isNew = db.AwardAchievement(player.Id, key);
        var earnedAt = db.GetAchievements(player.Id).First(a => a.Key == key).EarnedAt;
        var response = new AchievementResponse(key, true, earnedAt);
        return isNew ? Results.Created($"/api/v1/players/me/achievements/{key}", response) : Results.Ok(response);
    }

    // ---------------------------------------------------------------- auth

    private static async ValueTask<object?> RequirePlayer(EndpointFilterInvocationContext context, EndpointFilterDelegate next)
    {
        var ctx = context.HttpContext;
        if (!TryAuthenticate(ctx, ctx.RequestServices.GetRequiredService<Database>(), out Player? player))
        {
            return Results.Problem(statusCode: StatusCodes.Status401Unauthorized, title: "Unauthorized",
                detail: "Send the token from POST /api/v1/players as 'Authorization: Bearer <token>'.");
        }
        ctx.Items[PlayerItem] = player;
        return await next(context);
    }

    private static async ValueTask<object?> RequireAdmin(EndpointFilterInvocationContext context, EndpointFilterDelegate next)
    {
        var ctx = context.HttpContext;
        string? adminKey = ctx.RequestServices.GetRequiredService<IOptions<ServerOptions>>().Value.AdminKey;
        if (string.IsNullOrEmpty(adminKey))
        {
            return NotFound("Admin endpoints are disabled. Set Server:AdminKey to enable them.");
        }
        if (!SecretEquals(GetBearerToken(ctx) ?? string.Empty, adminKey))
        {
            return Results.Problem(statusCode: StatusCodes.Status401Unauthorized, title: "Unauthorized");
        }
        return await next(context);
    }

    private static bool TryAuthenticate(HttpContext ctx, Database db, out Player? player)
    {
        string? token = GetBearerToken(ctx);
        player = string.IsNullOrEmpty(token) ? null : db.FindPlayerByToken(token);
        return player != null;
    }

    private static string? GetBearerToken(HttpContext ctx)
    {
        string header = ctx.Request.Headers.Authorization.ToString();
        const string prefix = "Bearer ";
        return header.StartsWith(prefix, StringComparison.OrdinalIgnoreCase) ? header[prefix.Length..].Trim() : null;
    }

    private static Player CurrentPlayer(HttpContext ctx) => (Player)ctx.Items[PlayerItem]!;

    private static bool SecretEquals(string supplied, string expected) =>
        CryptographicOperations.FixedTimeEquals(
            SHA256.HashData(Encoding.UTF8.GetBytes(supplied)),
            SHA256.HashData(Encoding.UTF8.GetBytes(expected)));

    // ---------------------------------------------------------------- responses

    private static PlayerResponse ToResponse(Player p) => new(p.Id, p.Gamertag, p.CreatedAt);

    private static LeaderboardEntryResponse ToResponse(RankedScore s) => new(s.Rank, s.Gamertag, s.Score, s.AchievedAt);

    private static IResult NotFound(string detail) =>
        Results.Problem(statusCode: StatusCodes.Status404NotFound, title: "Not found", detail: detail);

    private static IResult InvalidGamertag() => Results.ValidationProblem(new Dictionary<string, string[]>
    {
        ["gamertag"] = [$"1-{GameData.MaxGamertagLength} characters: letters, digits, spaces, '_' or '-', not starting or ending with a space."],
    });

    private static IResult GamertagTaken() =>
        Results.Problem(statusCode: StatusCodes.Status409Conflict, title: "Gamertag taken",
            detail: "Another player already uses that gamertag.");
}
