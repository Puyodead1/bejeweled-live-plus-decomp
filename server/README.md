# Bejeweled Live+ server

A small self-hostable server that stands in for Xbox LIVE in the desktop port. It provides:

- **Leaderboards**, one per game mode, with *Today* (rolling 24 h) and *All time* views.
- **Achievements**, the game's 20 badges, synced per player.
- **Players**: a gamertag plus a bearer token, created automatically by the game the first time it connects.

It's a single ASP.NET Core 8 process that keeps everything in one SQLite file, with no other services.

## Running it

### Docker

```sh
cd server
docker compose up -d --build
```

The server listens on port 5080 and stores its database in the `bejeweled-data` volume (`/data/bejeweled.db`).

### Directly (.NET 8 SDK)

```powershell
dotnet run --project server/BejeweledServer -c Release
```

To deploy, run `dotnet publish server/BejeweledServer -c Release -o <dir>` and start it with `dotnet <dir>/BejeweledServer.dll`.

## Pointing the game at it

Set these before starting `BejeweledLivePlus.exe`:

| Environment variable | Meaning |
| --- | --- |
| `BEJEWELED_SERVER` | Server base URL, e.g. `http://192.168.1.10:5080` or `https://bejeweled.example.com` |
| `BEJEWELED_GAMERTAG` | Your gamertag. Defaults to your Windows user name. Changing it renames your player. |
| `BEJEWELED_REGISTRATION_KEY` | Only needed if the server sets `RegistrationKey` |

The game registers on first launch. It saves the server URL, gamertag and token to `online.json` in its save folder (`%APPDATA%\BejeweledLivePlus`), so later launches need no environment variables. You can also write that file by hand: `{"server": "http://…:5080"}`.

Without a server configured, the game stays offline, as before.

Sign-in happens in the background and is retried if the server is down. The leaderboard screen shows the game's own "Xbox LIVE" error dialog until sign-in succeeds. Badges you already unlocked are uploaded on sign-in.

## Configuration

Settings go in `appsettings.json` (next to the binary) or in environment variables. Use `__` for nesting, e.g. `Server__AdminKey`.

| Setting | Default | Meaning |
| --- | --- | --- |
| `Urls` | `http://0.0.0.0:5080` | Listen address(es) |
| `Server:DatabasePath` | `data/bejeweled.db` | SQLite file; relative to the working directory |
| `Server:RegistrationKey` | *(empty)* | If set, new players must send it as `X-Registration-Key` (keeps a server private to friends) |
| `Server:AdminKey` | *(empty)* | If set, enables the admin endpoints below |
| `Server:TodayWindowHours` | `24` | Length of the *Today* leaderboard window |
| `Server:WritesPerMinute` | `60` | Per-IP limit for score, achievement and profile writes |
| `Server:RegistrationsPerHour` | `10` | Per-IP limit for creating players |
| `Server:TrustForwardedHeaders` | `false` | Use `X-Forwarded-For` for client IPs (only behind your own reverse proxy) |

The server speaks plain HTTP. If it is reachable from the internet, put it behind a TLS reverse proxy (Caddy, nginx, …) so tokens aren't sent in the clear. Enable `TrustForwardedHeaders` there so rate limits apply per player and not per proxy.

To back up, copy the SQLite file. Run `sqlite3 bejeweled.db ".backup backup.db"` while the server is running, since it uses WAL mode.

## API

JSON over HTTP. Errors are [RFC 9457 problem details](https://www.rfc-editor.org/rfc/rfc9457). Authenticated calls send `Authorization: Bearer <token>`.

| Method and path | Auth | Description |
| --- | --- | --- |
| `GET /health` | – | `{"status":"ok"}` |
| `GET /api/v1/modes` | – | Leaderboard ids. They are the game's `GameMode` values: 0 classic, 1 lightning, 2 diamond-mine, 3 zen, 4 butterfly, 5 ice-storm, 6 poker |
| `POST /api/v1/players` | reg. key* | `{"gamertag":"Gem Master"}` returns **201** `{id, gamertag, createdAt, token}`. **409** if the gamertag is taken. The token is shown only once. |
| `GET /api/v1/players/me` | player | `{id, gamertag, createdAt}` |
| `PATCH /api/v1/players/me` | player | `{"gamertag":"New Name"}` renames. **409** if taken. |
| `DELETE /api/v1/players/me` | player | Deletes the player, their scores and achievements |
| `GET /api/v1/leaderboards/{mode}?period=today\|all-time&offset=0&limit=10` | optional | `{mode, modeName, period, total, offset, entries:[{rank, gamertag, score, achievedAt}], me}`. Each player's best score in the period, ties going to whoever got it first. `me` is the caller's own standing when a token is sent. `limit` is at most 100. |
| `POST /api/v1/leaderboards/{mode}/scores` | player | `{"score":12345}` (0 to 2147483647) returns **201** `{today:{rank,score}, allTime:{rank,score}}` |
| `GET /api/v1/players/me/achievements` | player | `{achievements:[{key, earned, earnedAt}]}`, listing all 20 |
| `PUT /api/v1/players/me/achievements/{key}` | player | Unlocks the achievement: **201** the first time, **200** after that |
| `DELETE /api/v1/admin/players/{gamertag}` | admin | Removes a player entirely |
| `DELETE /api/v1/admin/players/{gamertag}/scores?mode=0` | admin | Wipes a player's scores, for one mode or all of them. Returns `{deleted}`. |

\* Only when `Server:RegistrationKey` is set.

Gamertags are 1–15 characters: ASCII letters, digits, spaces, `_` and `-`, with no leading or trailing space. They are unique regardless of case.

### Example

```sh
TOKEN=$(curl -s -X POST localhost:5080/api/v1/players -H 'Content-Type: application/json' \
  -d '{"gamertag":"Ruby"}' | jq -r .token)
curl -s -X POST localhost:5080/api/v1/leaderboards/0/scores -H "Authorization: Bearer $TOKEN" \
  -H 'Content-Type: application/json' -d '{"score":41000}'
curl -s 'localhost:5080/api/v1/leaderboards/0?period=today'
```

## Limitations

- **No anti-cheat.** Scores are whatever the client reports, as with any client-trusted leaderboard. Use a registration key and the admin endpoints to keep a server tidy.
- **Lost scores are not retried.** A score submitted while the server is unreachable is lost. Achievements are not affected, because they resync on the next sign-in.
- **No gamer pictures, friends or paging.** The game shows the top 10.

## Tests

```powershell
dotnet test server
```

These are integration tests that run the real HTTP pipeline against a temporary SQLite database.
