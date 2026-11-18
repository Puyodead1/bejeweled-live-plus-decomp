# Build:  docker build -t bejeweled-server .
# Run:    docker run -d -p 5080:5080 -v bejeweled-data:/data bejeweled-server
FROM mcr.microsoft.com/dotnet/sdk:8.0 AS build
WORKDIR /src
COPY BejeweledServer/BejeweledServer.csproj BejeweledServer/
RUN dotnet restore BejeweledServer/BejeweledServer.csproj
COPY BejeweledServer/ BejeweledServer/
RUN dotnet publish BejeweledServer/BejeweledServer.csproj -c Release -o /app --no-restore

FROM mcr.microsoft.com/dotnet/aspnet:8.0
WORKDIR /app
COPY --from=build /app .
RUN mkdir /data && chown app:app /data
USER app
ENV Urls=http://0.0.0.0:5080 \
    Server__DatabasePath=/data/bejeweled.db
VOLUME /data
EXPOSE 5080
HEALTHCHECK --interval=30s --timeout=3s CMD ["dotnet", "BejeweledServer.dll", "--healthcheck"]
ENTRYPOINT ["dotnet", "BejeweledServer.dll"]
