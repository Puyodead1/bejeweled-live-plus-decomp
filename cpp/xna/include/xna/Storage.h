// WP7Compat.Storage: the phone's per-app IsolatedStorage as a plain folder. Desktop: BEJEWELED_SAVE_DIR, else the
// SDL pref path (%APPDATA%/BejeweledLivePlus); Switch: sdmc:/switch/bejeweled/save/.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "cs/IO.h"

namespace WP7Compat::Storage {

class IsolatedStorageFileStream : public ::cs::FileStream
{
public:
    IsolatedStorageFileStream(const ::cs::String& path, ::cs::FileMode mode, ::cs::FileAccess access)
        : ::cs::FileStream(path, mode, access)
    {
    }
    void Dispose() override { ::cs::FileStream::Dispose(); }
};

class IsolatedStorageFile : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    IsolatedStorageFile();
    void Dispose() override {}
    void CreateDirectory(const ::cs::String& dir);
    void DeleteDirectory(const ::cs::String& dir);
    void DeleteFile(const ::cs::String& file);
    bool DirectoryExists(const ::cs::String& path);
    bool FileExists(const ::cs::String& path);
    // "dir/*" lists the subdirectories of dir (names only).
    ::cs::Ref<::cs::Array<::cs::String>> GetDirectoryNames(const ::cs::String& searchPattern);
    ::cs::Ref<::cs::Array<::cs::String>> GetFileNames();
    static ::cs::Ref<IsolatedStorageFile> GetUserStoreForApplication();
    void MoveFile(const ::cs::String& source, const ::cs::String& dest);
    ::cs::Ref<IsolatedStorageFileStream> OpenFile(const ::cs::String& path, ::cs::FileMode mode);
    ::cs::Ref<IsolatedStorageFileStream> OpenFile(const ::cs::String& path, ::cs::FileMode mode, ::cs::FileAccess access);

    ::cs::String RootPath() const { return root_; }

private:
    ::cs::String Resolve(const ::cs::String& path);
    ::cs::String root_;
};

}  // namespace WP7Compat::Storage
