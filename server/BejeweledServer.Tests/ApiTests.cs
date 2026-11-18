using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Text.Json;
using Microsoft.AspNetCore.Mvc.Testing;

namespace BejeweledServer.Tests;

public sealed class ServerFixture : IDisposable
{
    private readonly string _dir = Path.Combine(Path.GetTempPath(), "bejeweled-tests-" + Guid.NewGuid().ToString("N"));

    public WebApplicationFactory<Program> Create(params (string Key, string Value)[] settings)
    {
        string db = Path.Combine(_dir, Guid.NewGuid().ToString("N") + ".db");
        return new WebApplicationFactory<Program>().WithWebHostBuilder(b =>
        {
            b.UseSetting("Server:DatabasePath", db);
            b.UseSetting("Server:RegistrationsPerHour", "1000");
            b.UseSetting("Server:WritesPerMinute", "1000");
            foreach (var (key, value) in settings)
            {
                b.UseSetting(key, value);
            }
        });
    }

    public void Dispose()
    {
        Microsoft.Data.Sqlite.SqliteConnection.ClearAllPools();
        try { Directory.Delete(_dir, true); } catch (IOException) { }
    }
}

public sealed class ApiTests(ServerFixture fixture) : IClassFixture<ServerFixture>
{
    private static async Task<(HttpClient Client, string Token)> Register(WebApplicationFactory<Program> app, string gamertag)
    {
        var client = app.CreateClient();
        var response = await client.PostAsJsonAsync("/api/v1/players", new { gamertag });
        Assert.Equal(HttpStatusCode.Created, response.StatusCode);
        var body = await response.Content.ReadFromJsonAsync<JsonElement>();
        Assert.Equal(gamertag, body.GetProperty("gamertag").GetString());
        string token = body.GetProperty("token").GetString()!;
        client.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", token);
        return (client, token);
    }

    private static Task<HttpResponseMessage> Submit(HttpClient client, int mode, long score) =>
        client.PostAsJsonAsync($"/api/v1/leaderboards/{mode}/scores", new { score });

    [Fact]
    public async Task Health_is_ok()
    {
        using var app = fixture.Create();
        var body = await app.CreateClient().GetFromJsonAsync<JsonElement>("/health");
        Assert.Equal("ok", body.GetProperty("status").GetString());
    }

    [Fact]
    public async Task Registration_validates_and_rejects_duplicate_gamertags()
    {
        using var app = fixture.Create();
        await Register(app, "Gem Master");
        var client = app.CreateClient();

        var dup = await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "gem master" });
        Assert.Equal(HttpStatusCode.Conflict, dup.StatusCode);

        foreach (string bad in new[] { "", " lead", "trail ", "this-name-is-way-too-long", "semi;colon" })
        {
            var r = await client.PostAsJsonAsync("/api/v1/players", new { gamertag = bad });
            Assert.Equal(HttpStatusCode.BadRequest, r.StatusCode);
        }
    }

    [Fact]
    public async Task Me_requires_a_valid_token()
    {
        using var app = fixture.Create();
        var anonymous = app.CreateClient();
        Assert.Equal(HttpStatusCode.Unauthorized, (await anonymous.GetAsync("/api/v1/players/me")).StatusCode);

        anonymous.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", "not-a-token");
        Assert.Equal(HttpStatusCode.Unauthorized, (await anonymous.GetAsync("/api/v1/players/me")).StatusCode);

        var (client, _) = await Register(app, "Alice");
        var me = await client.GetFromJsonAsync<JsonElement>("/api/v1/players/me");
        Assert.Equal("Alice", me.GetProperty("gamertag").GetString());
    }

    [Fact]
    public async Task Leaderboard_ranks_each_players_best_score()
    {
        using var app = fixture.Create();
        var (alice, _) = await Register(app, "Alice");
        var (bob, _) = await Register(app, "Bob");
        var (carol, _) = await Register(app, "Carol");

        Assert.Equal(HttpStatusCode.Created, (await Submit(alice, 0, 5000)).StatusCode);
        await Submit(alice, 0, 12000);
        await Submit(alice, 0, 3000);
        await Submit(bob, 0, 9000);
        await Submit(carol, 1, 99999); // different mode

        var board = await bob.GetFromJsonAsync<JsonElement>("/api/v1/leaderboards/0?period=all-time&limit=10");
        Assert.Equal(2, board.GetProperty("total").GetInt64());
        var entries = board.GetProperty("entries").EnumerateArray().ToList();
        Assert.Equal(2, entries.Count);
        Assert.Equal(("Alice", 12000L, 1L), (entries[0].GetProperty("gamertag").GetString(), entries[0].GetProperty("score").GetInt64(), entries[0].GetProperty("rank").GetInt64()));
        Assert.Equal(("Bob", 9000L, 2L), (entries[1].GetProperty("gamertag").GetString(), entries[1].GetProperty("score").GetInt64(), entries[1].GetProperty("rank").GetInt64()));
        Assert.Equal(2, board.GetProperty("me").GetProperty("rank").GetInt64());

        var today = await app.CreateClient().GetFromJsonAsync<JsonElement>("/api/v1/leaderboards/0?period=today");
        Assert.Equal(2, today.GetProperty("entries").GetArrayLength());
        Assert.Equal(JsonValueKind.Null, today.GetProperty("me").ValueKind);
    }

    [Fact]
    public async Task Ties_go_to_whoever_scored_first()
    {
        using var app = fixture.Create();
        var (first, _) = await Register(app, "First");
        var (second, _) = await Register(app, "Second");
        await Submit(first, 2, 777);
        await Task.Delay(5);
        await Submit(second, 2, 777);

        var board = await first.GetFromJsonAsync<JsonElement>("/api/v1/leaderboards/2");
        var names = board.GetProperty("entries").EnumerateArray().Select(e => e.GetProperty("gamertag").GetString()).ToList();
        Assert.Equal(new[] { "First", "Second" }, names);
    }

    [Fact]
    public async Task Submit_returns_standings_and_validates_input()
    {
        using var app = fixture.Create();
        var (client, _) = await Register(app, "Scorer");

        var response = await Submit(client, 0, 4200);
        var body = await response.Content.ReadFromJsonAsync<JsonElement>();
        Assert.Equal(1, body.GetProperty("today").GetProperty("rank").GetInt64());
        Assert.Equal(4200, body.GetProperty("allTime").GetProperty("score").GetInt64());

        Assert.Equal(HttpStatusCode.BadRequest, (await Submit(client, 0, -1)).StatusCode);
        Assert.Equal(HttpStatusCode.BadRequest, (await Submit(client, 0, (long)int.MaxValue + 1)).StatusCode);
        Assert.Equal(HttpStatusCode.NotFound, (await Submit(client, 7, 100)).StatusCode);
        Assert.Equal(HttpStatusCode.BadRequest, (await client.GetAsync("/api/v1/leaderboards/0?period=yesterday")).StatusCode);
        Assert.Equal(HttpStatusCode.Unauthorized, (await Submit(app.CreateClient(), 0, 100)).StatusCode);
    }

    [Fact]
    public async Task Achievements_are_idempotent_and_validated()
    {
        using var app = fixture.Create();
        var (client, _) = await Register(app, "Badger");

        var list = await client.GetFromJsonAsync<JsonElement>("/api/v1/players/me/achievements");
        var all = list.GetProperty("achievements").EnumerateArray().ToList();
        Assert.Equal(20, all.Count);
        Assert.All(all, a => Assert.False(a.GetProperty("earned").GetBoolean()));

        Assert.Equal(HttpStatusCode.Created, (await client.PutAsync("/api/v1/players/me/achievements/Levelord", null)).StatusCode);
        Assert.Equal(HttpStatusCode.OK, (await client.PutAsync("/api/v1/players/me/achievements/Levelord", null)).StatusCode);
        Assert.Equal(HttpStatusCode.NotFound, (await client.PutAsync("/api/v1/players/me/achievements/Nope", null)).StatusCode);

        list = await client.GetFromJsonAsync<JsonElement>("/api/v1/players/me/achievements");
        var earned = list.GetProperty("achievements").EnumerateArray().Where(a => a.GetProperty("earned").GetBoolean())
            .Select(a => a.GetProperty("key").GetString()).ToList();
        Assert.Equal(new[] { "Levelord" }, earned);
    }

    [Fact]
    public async Task Rename_and_delete_self()
    {
        using var app = fixture.Create();
        var (client, _) = await Register(app, "OldName");
        await Register(app, "Taken");
        await Submit(client, 0, 100);

        Assert.Equal(HttpStatusCode.Conflict, (await client.PatchAsJsonAsync("/api/v1/players/me", new { gamertag = "taken" })).StatusCode);
        Assert.Equal(HttpStatusCode.OK, (await client.PatchAsJsonAsync("/api/v1/players/me", new { gamertag = "oldname" })).StatusCode);
        Assert.Equal(HttpStatusCode.OK, (await client.PatchAsJsonAsync("/api/v1/players/me", new { gamertag = "NewName" })).StatusCode);
        var board = await client.GetFromJsonAsync<JsonElement>("/api/v1/leaderboards/0");
        Assert.Equal("NewName", board.GetProperty("entries")[0].GetProperty("gamertag").GetString());

        Assert.Equal(HttpStatusCode.NoContent, (await client.DeleteAsync("/api/v1/players/me")).StatusCode);
        Assert.Equal(HttpStatusCode.Unauthorized, (await client.GetAsync("/api/v1/players/me")).StatusCode);
        board = await app.CreateClient().GetFromJsonAsync<JsonElement>("/api/v1/leaderboards/0");
        Assert.Equal(0, board.GetProperty("total").GetInt64());
    }

    [Fact]
    public async Task Registration_key_gates_new_players()
    {
        using var app = fixture.Create(("Server:RegistrationKey", "friends-only"));
        var client = app.CreateClient();
        Assert.Equal(HttpStatusCode.Forbidden, (await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "Stranger" })).StatusCode);

        client.DefaultRequestHeaders.Add("X-Registration-Key", "friends-only");
        Assert.Equal(HttpStatusCode.Created, (await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "Friend" })).StatusCode);
    }

    [Fact]
    public async Task Admin_can_remove_a_cheater()
    {
        using var app = fixture.Create(("Server:AdminKey", "s3cret"));
        var (cheater, _) = await Register(app, "Cheater");
        await Submit(cheater, 0, int.MaxValue);
        await Submit(cheater, 1, int.MaxValue);

        var admin = app.CreateClient();
        Assert.Equal(HttpStatusCode.Unauthorized, (await admin.DeleteAsync("/api/v1/admin/players/Cheater/scores")).StatusCode);
        admin.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", "s3cret");

        var wiped = await admin.DeleteAsync("/api/v1/admin/players/cheater/scores?mode=0");
        Assert.Equal(1, (await wiped.Content.ReadFromJsonAsync<JsonElement>()).GetProperty("deleted").GetInt32());
        Assert.Equal(HttpStatusCode.NoContent, (await admin.DeleteAsync("/api/v1/admin/players/Cheater")).StatusCode);
        Assert.Equal(HttpStatusCode.NotFound, (await admin.DeleteAsync("/api/v1/admin/players/Cheater")).StatusCode);
    }

    [Fact]
    public async Task Admin_endpoints_are_off_without_a_key()
    {
        using var app = fixture.Create();
        var admin = app.CreateClient();
        admin.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", "");
        Assert.Equal(HttpStatusCode.NotFound, (await admin.DeleteAsync("/api/v1/admin/players/Anyone")).StatusCode);
    }

    [Fact]
    public async Task Registration_is_rate_limited()
    {
        using var app = fixture.Create(("Server:RegistrationsPerHour", "2"));
        var client = app.CreateClient();
        Assert.Equal(HttpStatusCode.Created, (await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "One" })).StatusCode);
        Assert.Equal(HttpStatusCode.Created, (await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "Two" })).StatusCode);
        Assert.Equal(HttpStatusCode.TooManyRequests, (await client.PostAsJsonAsync("/api/v1/players", new { gamertag = "Three" })).StatusCode);
    }
}
