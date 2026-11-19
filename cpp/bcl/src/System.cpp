#include "stubs/stubs.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>

using ::cs::String;

namespace {
std::string& BaseDir()
{
    static std::string dir;
    return dir;
}
}  // namespace

namespace bcl {
void SetBaseDirectory(const char* path)
{
    std::string p = path ? path : "";
    if (!p.empty() && p.back() != '/' && p.back() != '\\') p.push_back('/');
    BaseDir() = p;
}

namespace {

std::string Lower(std::string s)
{
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Lower-cased name -> real name, per directory (full path with a trailing '/').
struct Listings
{
    std::mutex mutex;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> dirs;
};

Listings& Cache()
{
    static Listings* cache = new Listings();  // never destroyed: loader threads may still look up at exit
    return *cache;
}

const std::unordered_map<std::string, std::string>& Listing(Listings& cache, const std::string& dir)
{
    auto it = cache.dirs.find(dir);
    if (it != cache.dirs.end()) return it->second;
    std::unordered_map<std::string, std::string> names;
    std::error_code ec;
    for (auto& entry : std::filesystem::directory_iterator(std::filesystem::u8path(dir), ec))
    {
        auto u8 = entry.path().filename().u8string();
        std::string name(u8.begin(), u8.end());
        names.emplace(Lower(name), name);
    }
    return cache.dirs.emplace(dir, std::move(names)).first->second;
}

}  // namespace

::cs::String ResolveDataPath(const ::cs::String& relative)
{
    std::string rel = relative.IsNull() ? std::string() : relative.ToUtf8();
    for (auto& c : rel)
        if (c == '\\') c = '/';
    std::string base = BaseDir().empty() ? System::AppContext::BaseDirectory().ToUtf8() : BaseDir();
    std::error_code ec;
    if (std::filesystem::exists(std::filesystem::u8path(base + rel), ec)) return ::cs::String::FromUtf8(base + rel);

    Listings& cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    std::string path = base;
    size_t start = 0;
    while (start <= rel.size())
    {
        size_t slash = rel.find('/', start);
        std::string part = rel.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        start = slash == std::string::npos ? rel.size() + 1 : slash + 1;
        if (part.empty() || part == ".") continue;
        const auto& names = Listing(cache, path);
        auto it = names.find(Lower(part));
        if (it == names.end()) return ::cs::String::Empty;
        path += it->second;
        if (slash != std::string::npos) path.push_back('/');
    }
    return ::cs::String::FromUtf8(path);
}
}  // namespace bcl

namespace System {

String AppContext::BaseDirectory()
{
    if (BaseDir().empty())
    {
        std::error_code ec;
        std::string cwd = std::filesystem::current_path(ec).generic_string();
        bcl::SetBaseDirectory(ec ? "./" : cwd.c_str());
    }
    return String::FromUtf8(BaseDir());
}

String Environment::CurrentDirectory()
{
    std::error_code ec;
    auto p = std::filesystem::current_path(ec);
    return ec ? String::Empty : String::FromUtf8(p.generic_string());
}

void Environment::SetCurrentDirectory(const String& path)
{
    if (path.IsNull()) ::cs::ThrowArgumentNull("value");
    std::error_code ec;
    std::filesystem::current_path(std::filesystem::path(path.ToUtf8()), ec);
    if (ec) ::cs::Throw(::cs::New<::cs::IOException>());
}

String Environment::GetEnvironmentVariable(const String& name)
{
    if (name.IsNull()) ::cs::ThrowArgumentNull("variable");
    const char* v = std::getenv(name.ToUtf8().c_str());
    return v ? String::FromUtf8(v) : String();
}

}  // namespace System
