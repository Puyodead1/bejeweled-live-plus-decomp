// The rest of the provided types: WP7Compat.Storage (a plain save folder, as in src/WP7Compat/IsolatedStorage.cs),
// GamerServices.PropertyDictionary, Phone.Tasks.WebBrowserTask, and the XNA math ToString overloads.
#include "stubs/stubs.h"

#include <SDL.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using ::cs::Ref;

namespace {

fs::path ToPath(const ::cs::String& s)
{
    std::string u8 = s.IsNull() ? std::string() : s.ToUtf8();
    return fs::u8path(u8);
}

std::string Utf8(const fs::path& p)
{
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

::cs::String FromPath(const fs::path& p)
{
    return ::cs::String::FromUtf8(Utf8(p));
}

fs::path SaveRoot()
{
    if (const char* env = std::getenv("BEJEWELED_SAVE_DIR"); env && *env) return fs::u8path(env);
#if defined(__SWITCH__)
    return fs::path("sdmc:/switch/bejeweled/save");
#elif defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA"); appData && *appData) return fs::u8path(appData) / "BejeweledLivePlus";
#endif
    if (char* pref = SDL_GetPrefPath(nullptr, "BejeweledLivePlus"))
    {
        fs::path p = fs::u8path(pref);
        SDL_free(pref);
        return p;
    }
    return fs::path("save");
}

// Case-insensitive '*' / '?' match, as Directory.GetFiles patterns (the game only uses "*" and "*.ext").
bool Match(const char* pattern, const char* name)
{
    if (*pattern == 0) return *name == 0;
    if (*pattern == '*') return Match(pattern + 1, name) || (*name != 0 && Match(pattern, name + 1));
    if (*name == 0) return false;
    if (*pattern != '?' && std::tolower(static_cast<unsigned char>(*pattern)) != std::tolower(static_cast<unsigned char>(*name)))
        return false;
    return Match(pattern + 1, name + 1);
}

Ref<::cs::Array<::cs::String>> ToArray(const std::vector<::cs::String>& names)
{
    auto array = ::cs::New<::cs::Array<::cs::String>>(int32_t(names.size()));
    for (size_t i = 0; i < names.size(); ++i) (*array)[int32_t(i)] = names[i];
    return array;
}

}  // namespace

// ---- isolated storage ----------------------------------------------------------------------------------------------

namespace WP7Compat::Storage {

IsolatedStorageFile::IsolatedStorageFile()
{
    std::error_code ec;
#if defined(__SWITCH__)
    // libstdc++ doesn't see "sdmc:/..." as absolute and would put the working directory in front of it.
    fs::path root = SaveRoot().lexically_normal();
#else
    fs::path root = fs::absolute(SaveRoot(), ec).lexically_normal();
#endif
    fs::create_directories(root, ec);
    root_ = FromPath(root);
}

Ref<IsolatedStorageFile> IsolatedStorageFile::GetUserStoreForApplication()
{
    static Ref<IsolatedStorageFile> store = ::cs::New<IsolatedStorageFile>();
    return store;
}

::cs::String IsolatedStorageFile::Resolve(const ::cs::String& path)
{
    std::string rel = path.IsNull() ? std::string() : path.ToUtf8();
    for (auto& c : rel)
        if (c == '\\') c = '/';
    while (!rel.empty() && rel.front() == '/') rel.erase(rel.begin());
    fs::path root = ToPath(root_);
    fs::path full = (root / fs::u8path(rel)).lexically_normal();
    fs::path back = full.lexically_relative(root);
    if (!back.empty() && *back.begin() == "..")
        ::cs::Throw(::cs::New<::cs::UnauthorizedAccessException>(
            ::cs::String::Concat(::cs::String(u"Path escapes the save directory: "), path)));
    return FromPath(full);
}

Ref<IsolatedStorageFileStream> IsolatedStorageFile::OpenFile(const ::cs::String& path, ::cs::FileMode mode)
{
    return OpenFile(path, mode, mode == ::cs::FileMode::Append ? ::cs::FileAccess::Write : ::cs::FileAccess::ReadWrite);
}

Ref<IsolatedStorageFileStream> IsolatedStorageFile::OpenFile(const ::cs::String& path, ::cs::FileMode mode, ::cs::FileAccess access)
{
    ::cs::String full = Resolve(path);
    if (mode != ::cs::FileMode::Open && mode != ::cs::FileMode::Truncate)
    {
        std::error_code ec;
        fs::create_directories(ToPath(full).parent_path(), ec);
    }
    return ::cs::New<IsolatedStorageFileStream>(full, mode, access);
}

bool IsolatedStorageFile::FileExists(const ::cs::String& path)
{
    std::error_code ec;
    return fs::is_regular_file(ToPath(Resolve(path)), ec);
}

bool IsolatedStorageFile::DirectoryExists(const ::cs::String& path)
{
    std::error_code ec;
    return fs::is_directory(ToPath(Resolve(path)), ec);
}

void IsolatedStorageFile::CreateDirectory(const ::cs::String& dir)
{
    std::error_code ec;
    fs::create_directories(ToPath(Resolve(dir)), ec);
    if (ec) ::cs::Throw(::cs::New<::cs::IOException>(::cs::String::FromUtf8(ec.message())));
}

void IsolatedStorageFile::DeleteFile(const ::cs::String& file)
{
    std::error_code ec;
    fs::path p = ToPath(Resolve(file));
    if (fs::is_directory(p, ec)) ::cs::Throw(::cs::New<::cs::UnauthorizedAccessException>());
    fs::remove(p, ec);
    if (ec) ::cs::Throw(::cs::New<::cs::IOException>(::cs::String::FromUtf8(ec.message())));
}

void IsolatedStorageFile::DeleteDirectory(const ::cs::String& dir)
{
    std::error_code ec;
    fs::path p = ToPath(Resolve(dir));
    if (!fs::is_directory(p, ec)) ::cs::Throw(::cs::New<::cs::DirectoryNotFoundException>());
    if (!fs::is_empty(p, ec)) ::cs::Throw(::cs::New<::cs::IOException>(::cs::String(u"The directory is not empty.")));
    fs::remove(p, ec);
    if (ec) ::cs::Throw(::cs::New<::cs::IOException>(::cs::String::FromUtf8(ec.message())));
}

void IsolatedStorageFile::MoveFile(const ::cs::String& source, const ::cs::String& dest)
{
    std::error_code ec;
    fs::path from = ToPath(Resolve(source)), to = ToPath(Resolve(dest));
    if (!fs::is_regular_file(from, ec)) ::cs::Throw(::cs::New<::cs::FileNotFoundException>());
    fs::remove(to, ec);
    fs::rename(from, to, ec);
    if (ec) ::cs::Throw(::cs::New<::cs::IOException>(::cs::String::FromUtf8(ec.message())));
}

Ref<::cs::Array<::cs::String>> IsolatedStorageFile::GetDirectoryNames(const ::cs::String& searchPattern)
{
    std::string pattern = searchPattern.IsNull() ? std::string("*") : searchPattern.ToUtf8();
    for (auto& c : pattern)
        if (c == '\\') c = '/';
    size_t slash = pattern.find_last_of('/');
    fs::path dir = slash == std::string::npos ? ToPath(root_)
                                              : ToPath(Resolve(::cs::String::FromUtf8(pattern.substr(0, slash))));
    std::string leaf = slash == std::string::npos ? pattern : pattern.substr(slash + 1);
    if (leaf.empty()) leaf = "*";
    std::vector<::cs::String> names;
    std::error_code ec;
    if (fs::is_directory(dir, ec))
        for (auto& entry : fs::directory_iterator(dir, ec))
        {
            std::string name = Utf8(entry.path().filename());
            if (entry.is_directory(ec) && Match(leaf.c_str(), name.c_str())) names.push_back(::cs::String::FromUtf8(name));
        }
    return ToArray(names);
}

Ref<::cs::Array<::cs::String>> IsolatedStorageFile::GetFileNames()
{
    std::vector<::cs::String> names;
    std::error_code ec;
    fs::path dir = ToPath(root_);
    if (fs::is_directory(dir, ec))
        for (auto& entry : fs::directory_iterator(dir, ec))
            if (entry.is_regular_file(ec)) names.push_back(FromPath(entry.path().filename()));
    return ToArray(names);
}

}  // namespace WP7Compat::Storage

// ---- gamer services ------------------------------------------------------------------------------------------------

namespace Microsoft::Xna::Framework::GamerServices {

int32_t PropertyDictionary::GetValueInt32(const ::cs::String& key)
{
    std::u16string k = key.IsNull() ? std::u16string() : key.Value();
    for (auto& v : values_)
        if (v.first == k) return int32_t(v.second);
    return 0;
}

void PropertyDictionary::SetValue(const ::cs::String& key, int32_t value)
{
    std::u16string k = key.IsNull() ? std::u16string() : key.Value();
    for (auto& v : values_)
        if (v.first == k)
        {
            v.second = value;
            return;
        }
    values_.emplace_back(std::move(k), value);
}

void PropertyDictionary::SetValue(const ::cs::String& key, const ::cs::DateTime& value)
{
    std::u16string k = key.IsNull() ? std::u16string() : key.Value();
    for (auto& v : values_)
        if (v.first == k)
        {
            v.second = value.Ticks();
            return;
        }
    values_.emplace_back(std::move(k), value.Ticks());
}

}  // namespace Microsoft::Xna::Framework::GamerServices

// ---- phone tasks ---------------------------------------------------------------------------------------------------

namespace Microsoft::Phone::Tasks {

void WebBrowserTask::Show()
{
    if (!uri_) return;
#if SDL_VERSION_ATLEAST(2, 0, 14)
    SDL_OpenURL(uri_->ToString().ToUtf8().c_str());
#endif
}

}  // namespace Microsoft::Phone::Tasks

// ---- math ----------------------------------------------------------------------------------------------------------

namespace Microsoft::Xna::Framework {

::cs::String Vector2::ToString() const
{
    return ::cs::String::Concat(::cs::String(u"{X:"), ::cs::String::Concat(X), ::cs::String(u" Y:"), ::cs::String::Concat(Y),
                                ::cs::String(u"}"));
}

::cs::String Rectangle::ToString() const
{
    return ::cs::String::Concat(::cs::String(u"{X:"), ::cs::String::Concat(X), ::cs::String(u" Y:"), ::cs::String::Concat(Y),
                                ::cs::String(u" Width:"), ::cs::String::Concat(Width), ::cs::String(u" Height:"),
                                ::cs::String::Concat(Height), ::cs::String(u"}"));
}

}  // namespace Microsoft::Xna::Framework
