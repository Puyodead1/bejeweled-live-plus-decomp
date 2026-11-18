using System.Security.Cryptography;
using Microsoft.Data.Sqlite;
using Microsoft.Extensions.Options;

namespace BejeweledServer;

public sealed record Player(long Id, string Gamertag, DateTimeOffset CreatedAt);

public sealed record RankedScore(long Rank, long PlayerId, string Gamertag, long Score, DateTimeOffset AchievedAt);

public sealed record EarnedAchievement(string Key, DateTimeOffset EarnedAt);

/// <summary>SQLite storage. A connection is opened per call; Microsoft.Data.Sqlite pools them.</summary>
public sealed class Database
{
    private readonly string _connectionString;

    public Database(IOptions<ServerOptions> options)
    {
        string path = Path.GetFullPath(options.Value.DatabasePath);
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        _connectionString = new SqliteConnectionStringBuilder
        {
            DataSource = path,
            ForeignKeys = true,
            Cache = SqliteCacheMode.Private,
            DefaultTimeout = 10,
        }.ToString();
    }

    public void Initialize()
    {
        using var db = Open();
        Execute(db, "PRAGMA journal_mode = WAL;");
        Execute(db, """
            CREATE TABLE IF NOT EXISTS players (
                id          INTEGER PRIMARY KEY,
                gamertag    TEXT    NOT NULL UNIQUE COLLATE NOCASE,
                token_hash  BLOB    NOT NULL UNIQUE,
                created_at  INTEGER NOT NULL
            );
            CREATE TABLE IF NOT EXISTS scores (
                id           INTEGER PRIMARY KEY,
                player_id    INTEGER NOT NULL REFERENCES players(id) ON DELETE CASCADE,
                mode         INTEGER NOT NULL,
                score        INTEGER NOT NULL,
                achieved_at  INTEGER NOT NULL
            );
            CREATE INDEX IF NOT EXISTS ix_scores_mode_time   ON scores (mode, achieved_at);
            CREATE INDEX IF NOT EXISTS ix_scores_mode_player ON scores (mode, player_id, score);
            CREATE TABLE IF NOT EXISTS achievements (
                player_id  INTEGER NOT NULL REFERENCES players(id) ON DELETE CASCADE,
                key        TEXT    NOT NULL,
                earned_at  INTEGER NOT NULL,
                PRIMARY KEY (player_id, key)
            );
            """);
    }

    // ---------------------------------------------------------------- players

    /// <summary>Creates a player and returns its new bearer token, or null if the gamertag is taken.</summary>
    public (Player Player, string Token)? CreatePlayer(string gamertag)
    {
        string token = NewToken();
        long now = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = """
            INSERT INTO players (gamertag, token_hash, created_at) VALUES ($tag, $hash, $now)
            ON CONFLICT DO NOTHING
            RETURNING id;
            """;
        cmd.Parameters.AddWithValue("$tag", gamertag);
        cmd.Parameters.AddWithValue("$hash", HashToken(token));
        cmd.Parameters.AddWithValue("$now", now);
        object? id = cmd.ExecuteScalar();
        if (id is null)
        {
            return null;
        }
        return (new Player((long)id, gamertag, DateTimeOffset.FromUnixTimeMilliseconds(now)), token);
    }

    public Player? FindPlayerByToken(string token)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "SELECT id, gamertag, created_at FROM players WHERE token_hash = $hash;";
        cmd.Parameters.AddWithValue("$hash", HashToken(token));
        return ReadPlayer(cmd);
    }

    public Player? FindPlayerByGamertag(string gamertag)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "SELECT id, gamertag, created_at FROM players WHERE gamertag = $tag;";
        cmd.Parameters.AddWithValue("$tag", gamertag);
        return ReadPlayer(cmd);
    }

    /// <summary>Returns false if another player already uses the gamertag.</summary>
    public bool RenamePlayer(long playerId, string gamertag)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "UPDATE OR IGNORE players SET gamertag = $tag WHERE id = $id;";
        cmd.Parameters.AddWithValue("$tag", gamertag);
        cmd.Parameters.AddWithValue("$id", playerId);
        if (cmd.ExecuteNonQuery() == 1)
        {
            return true;
        }
        // Zero rows: either a conflict, or the new name equals the old one apart from case.
        Player? owner = FindPlayerByGamertag(gamertag);
        return owner?.Id == playerId;
    }

    public bool DeletePlayer(long playerId)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "DELETE FROM players WHERE id = $id;";
        cmd.Parameters.AddWithValue("$id", playerId);
        return cmd.ExecuteNonQuery() == 1;
    }

    // ---------------------------------------------------------------- scores

    public void AddScore(long playerId, int mode, long score, DateTimeOffset achievedAt)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "INSERT INTO scores (player_id, mode, score, achieved_at) VALUES ($p, $m, $s, $t);";
        cmd.Parameters.AddWithValue("$p", playerId);
        cmd.Parameters.AddWithValue("$m", mode);
        cmd.Parameters.AddWithValue("$s", score);
        cmd.Parameters.AddWithValue("$t", achievedAt.ToUnixTimeMilliseconds());
        cmd.ExecuteNonQuery();
    }

    public int DeleteScores(long playerId, int? mode)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = mode is null
            ? "DELETE FROM scores WHERE player_id = $p;"
            : "DELETE FROM scores WHERE player_id = $p AND mode = $m;";
        cmd.Parameters.AddWithValue("$p", playerId);
        if (mode is not null)
        {
            cmd.Parameters.AddWithValue("$m", mode.Value);
        }
        return cmd.ExecuteNonQuery();
    }

    // Each player's best score in the window; ties go to whoever got there first.
    private const string RankedCte = """
        WITH best AS (
            SELECT player_id, MAX(score) AS score
            FROM scores
            WHERE mode = $mode AND achieved_at >= $since
            GROUP BY player_id
        ),
        firsts AS (
            SELECT b.player_id, b.score, MIN(s.achieved_at) AS achieved_at
            FROM best b
            JOIN scores s ON s.player_id = b.player_id AND s.mode = $mode
                         AND s.score = b.score AND s.achieved_at >= $since
            GROUP BY b.player_id, b.score
        ),
        ranked AS (
            SELECT ROW_NUMBER() OVER (ORDER BY f.score DESC, f.achieved_at ASC, f.player_id ASC) AS rank,
                   f.player_id, p.gamertag, f.score, f.achieved_at
            FROM firsts f
            JOIN players p ON p.id = f.player_id
        )
        """;

    public (IReadOnlyList<RankedScore> Entries, long Total) GetLeaderboard(int mode, DateTimeOffset since, int offset, int limit)
    {
        using var db = Open();
        var entries = new List<RankedScore>();
        using (var cmd = db.CreateCommand())
        {
            cmd.CommandText = RankedCte + "SELECT rank, player_id, gamertag, score, achieved_at FROM ranked ORDER BY rank LIMIT $limit OFFSET $offset;";
            AddWindow(cmd, mode, since);
            cmd.Parameters.AddWithValue("$limit", limit);
            cmd.Parameters.AddWithValue("$offset", offset);
            using var reader = cmd.ExecuteReader();
            while (reader.Read())
            {
                entries.Add(ReadRanked(reader));
            }
        }
        using (var cmd = db.CreateCommand())
        {
            cmd.CommandText = "SELECT COUNT(DISTINCT player_id) FROM scores WHERE mode = $mode AND achieved_at >= $since;";
            AddWindow(cmd, mode, since);
            return (entries, (long)cmd.ExecuteScalar()!);
        }
    }

    public RankedScore? GetRank(int mode, DateTimeOffset since, long playerId)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = RankedCte + "SELECT rank, player_id, gamertag, score, achieved_at FROM ranked WHERE player_id = $player;";
        AddWindow(cmd, mode, since);
        cmd.Parameters.AddWithValue("$player", playerId);
        using var reader = cmd.ExecuteReader();
        return reader.Read() ? ReadRanked(reader) : null;
    }

    // ---------------------------------------------------------------- achievements

    public IReadOnlyList<EarnedAchievement> GetAchievements(long playerId)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "SELECT key, earned_at FROM achievements WHERE player_id = $p;";
        cmd.Parameters.AddWithValue("$p", playerId);
        using var reader = cmd.ExecuteReader();
        var list = new List<EarnedAchievement>();
        while (reader.Read())
        {
            list.Add(new EarnedAchievement(reader.GetString(0), DateTimeOffset.FromUnixTimeMilliseconds(reader.GetInt64(1))));
        }
        return list;
    }

    /// <summary>Records an achievement; returns false if the player already had it.</summary>
    public bool AwardAchievement(long playerId, string key)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "INSERT OR IGNORE INTO achievements (player_id, key, earned_at) VALUES ($p, $k, $t);";
        cmd.Parameters.AddWithValue("$p", playerId);
        cmd.Parameters.AddWithValue("$k", key);
        cmd.Parameters.AddWithValue("$t", DateTimeOffset.UtcNow.ToUnixTimeMilliseconds());
        return cmd.ExecuteNonQuery() == 1;
    }

    // ---------------------------------------------------------------- helpers

    private SqliteConnection Open()
    {
        var db = new SqliteConnection(_connectionString);
        db.Open();
        return db;
    }

    private static void Execute(SqliteConnection db, string sql)
    {
        using var cmd = db.CreateCommand();
        cmd.CommandText = sql;
        cmd.ExecuteNonQuery();
    }

    private static void AddWindow(SqliteCommand cmd, int mode, DateTimeOffset since)
    {
        cmd.Parameters.AddWithValue("$mode", mode);
        cmd.Parameters.AddWithValue("$since", since.ToUnixTimeMilliseconds());
    }

    private static Player? ReadPlayer(SqliteCommand cmd)
    {
        using var reader = cmd.ExecuteReader();
        return reader.Read()
            ? new Player(reader.GetInt64(0), reader.GetString(1), DateTimeOffset.FromUnixTimeMilliseconds(reader.GetInt64(2)))
            : null;
    }

    private static RankedScore ReadRanked(SqliteDataReader r) => new(
        r.GetInt64(0), r.GetInt64(1), r.GetString(2), r.GetInt64(3), DateTimeOffset.FromUnixTimeMilliseconds(r.GetInt64(4)));

    private static string NewToken() => Base64UrlEncode(RandomNumberGenerator.GetBytes(32));

    private static byte[] HashToken(string token) => SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(token));

    private static string Base64UrlEncode(byte[] bytes) =>
        Convert.ToBase64String(bytes).TrimEnd('=').Replace('+', '-').Replace('/', '_');
}
