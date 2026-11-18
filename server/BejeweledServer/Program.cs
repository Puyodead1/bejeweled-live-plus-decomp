using System.Net;
using System.Threading.RateLimiting;
using BejeweledServer;
using Microsoft.AspNetCore.HttpOverrides;
using Microsoft.Extensions.Options;

// Container health probe: the aspnet runtime image has no curl, so the server binary checks itself.
if (args.Contains("--healthcheck"))
{
    string url = Environment.GetEnvironmentVariable("HEALTHCHECK_URL") ?? "http://127.0.0.1:5080/health";
    try
    {
        using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(3) };
        return (await http.GetAsync(url)).IsSuccessStatusCode ? 0 : 1;
    }
    catch (Exception)
    {
        return 1;
    }
}

// Read appsettings.json from next to the binary, whatever the working directory is.
var builder = WebApplication.CreateBuilder(new WebApplicationOptions { Args = args, ContentRootPath = AppContext.BaseDirectory });

builder.Services.Configure<ServerOptions>(builder.Configuration.GetSection("Server"));
builder.Services.AddSingleton<Database>();
builder.Services.AddProblemDetails();

builder.Services.AddOptions<Microsoft.AspNetCore.RateLimiting.RateLimiterOptions>()
    .Configure<IOptions<ServerOptions>>((limiter, server) =>
    {
        limiter.RejectionStatusCode = StatusCodes.Status429TooManyRequests;
        limiter.AddPolicy(Api.WritePolicy, ctx => RateLimitPartition.GetFixedWindowLimiter(ClientKey(ctx),
            _ => new FixedWindowRateLimiterOptions
            {
                PermitLimit = Math.Max(server.Value.WritesPerMinute, 1),
                Window = TimeSpan.FromMinutes(1),
            }));
        limiter.AddPolicy(Api.RegisterPolicy, ctx => RateLimitPartition.GetFixedWindowLimiter(ClientKey(ctx),
            _ => new FixedWindowRateLimiterOptions
            {
                PermitLimit = Math.Max(server.Value.RegistrationsPerHour, 1),
                Window = TimeSpan.FromHours(1),
            }));
    });
builder.Services.AddRateLimiter(_ => { });

var app = builder.Build();

var serverOptions = app.Services.GetRequiredService<IOptions<ServerOptions>>().Value;
if (serverOptions.TrustForwardedHeaders)
{
    var forwarded = new ForwardedHeadersOptions
    {
        ForwardedHeaders = ForwardedHeaders.XForwardedFor | ForwardedHeaders.XForwardedProto,
    };
    // Trust whichever proxy sits in front; the operator opted in explicitly.
    forwarded.KnownNetworks.Clear();
    forwarded.KnownProxies.Clear();
    app.UseForwardedHeaders(forwarded);
}

app.Services.GetRequiredService<Database>().Initialize();

app.UseExceptionHandler();
app.UseStatusCodePages();
app.UseRateLimiter();

Api.Map(app);

await app.RunAsync();
return 0;

static string ClientKey(HttpContext ctx) => (ctx.Connection.RemoteIpAddress ?? IPAddress.None).ToString();

// Lets the integration tests start the app with WebApplicationFactory<Program>.
public partial class Program;
