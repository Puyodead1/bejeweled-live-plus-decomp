// Desktop replacement for the phone's per-app IsolatedStorage.
// .NET's own IsolatedStorage keys the store on the executable's path, so moving or rebuilding
// the game would silently "lose" saves. This keeps the same API surface the game uses but stores
// everything under %APPDATA%\BejeweledLivePlus (overridable with BEJEWELED_SAVE_DIR).
using System;
using System.IO;
using System.Linq;

namespace WP7Compat.Storage
{
    public sealed class IsolatedStorageFileStream : FileStream
    {
        public IsolatedStorageFileStream(string path, FileMode mode, FileAccess access, FileShare share)
            : base(path, mode, access, share) { }
    }

    public sealed class IsolatedStorageFile : IDisposable
    {
        private static readonly IsolatedStorageFile sStore = new IsolatedStorageFile();

        public string RootPath { get; }

        private IsolatedStorageFile()
        {
            string root = Environment.GetEnvironmentVariable("BEJEWELED_SAVE_DIR");
            if (string.IsNullOrEmpty(root))
            {
                root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "BejeweledLivePlus");
            }
            RootPath = Path.GetFullPath(root);
            Directory.CreateDirectory(RootPath);
        }

        public static IsolatedStorageFile GetUserStoreForApplication() => sStore;

        private string Resolve(string path)
        {
            path = (path ?? string.Empty).Replace('/', '\\').TrimStart('\\');
            string full = Path.GetFullPath(Path.Combine(RootPath, path));
            if (!full.StartsWith(RootPath, StringComparison.OrdinalIgnoreCase))
            {
                throw new UnauthorizedAccessException("Path escapes the save directory: " + path);
            }
            return full;
        }

        public IsolatedStorageFileStream OpenFile(string path, FileMode mode) =>
            OpenFile(path, mode, mode == FileMode.Append ? FileAccess.Write : FileAccess.ReadWrite);

        public IsolatedStorageFileStream OpenFile(string path, FileMode mode, FileAccess access) =>
            OpenFile(path, mode, access, access == FileAccess.Read ? FileShare.Read : FileShare.None);

        public IsolatedStorageFileStream OpenFile(string path, FileMode mode, FileAccess access, FileShare share)
        {
            string full = Resolve(path);
            if (mode != FileMode.Open && mode != FileMode.Truncate)
            {
                Directory.CreateDirectory(Path.GetDirectoryName(full));
            }
            return new IsolatedStorageFileStream(full, mode, access, share);
        }

        public bool FileExists(string path) => File.Exists(Resolve(path));

        public bool DirectoryExists(string path) => Directory.Exists(Resolve(path));

        public void CreateDirectory(string dir) => Directory.CreateDirectory(Resolve(dir));

        public void DeleteFile(string file) => File.Delete(Resolve(file));

        public void DeleteDirectory(string dir) => Directory.Delete(Resolve(dir));

        public void MoveFile(string source, string dest) => File.Move(Resolve(source), Resolve(dest), true);

        /// <summary>Same semantics as the phone API: "dir\*" lists the subdirectories of dir.</summary>
        public string[] GetDirectoryNames(string searchPattern)
        {
            SplitPattern(searchPattern, out string dir, out string pattern);
            return Directory.Exists(dir)
                ? Directory.GetDirectories(dir, pattern).Select(Path.GetFileName).ToArray()
                : Array.Empty<string>();
        }

        public string[] GetFileNames() => GetFileNames("*");

        public string[] GetFileNames(string searchPattern)
        {
            SplitPattern(searchPattern, out string dir, out string pattern);
            return Directory.Exists(dir)
                ? Directory.GetFiles(dir, pattern).Select(Path.GetFileName).ToArray()
                : Array.Empty<string>();
        }

        private void SplitPattern(string searchPattern, out string dir, out string pattern)
        {
            searchPattern = (searchPattern ?? "*").Replace('/', '\\');
            int slash = searchPattern.LastIndexOf('\\');
            dir = slash >= 0 ? Resolve(searchPattern.Substring(0, slash)) : RootPath;
            pattern = slash >= 0 ? searchPattern.Substring(slash + 1) : searchPattern;
            if (pattern.Length == 0)
            {
                pattern = "*";
            }
        }

        public void Dispose() { }
    }
}
