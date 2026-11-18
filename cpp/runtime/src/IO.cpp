#include "cs/IO.h"

#include "cs/Exceptions.h"
#include "cs/Text.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace cs {

namespace {

#ifdef _WIN32
constexpr char16_t kDirSep = u'\\';
#else
constexpr char16_t kDirSep = u'/';
#endif

bool IsSep(char16_t c) { return c == u'/' || c == u'\\'; }

fs::path ToPath(const String& s)
{
    if (s.IsNull()) ThrowArgumentNull("path");
    if (s.Length() == 0) ThrowArgument("The value cannot be an empty string. (Parameter 'path')");
#ifdef _WIN32
    return fs::path(std::wstring(s.Value().begin(), s.Value().end()));
#else
    return fs::path(s.ToUtf8());
#endif
}

String FromPath(const fs::path& p)
{
#ifdef _WIN32
    const std::wstring& w = p.native();
    return String(std::u16string(w.begin(), w.end()));
#else
    return String::FromUtf8(p.native());
#endif
}

[[noreturn]] void ThrowIO(const char16_t* message, const String& path)
{
    Throw(New<IOException>(Concat(String(message), path, String(u"'."))));
}

[[noreturn]] void ThrowFileNotFound(const String& path)
{
    Throw(New<FileNotFoundException>(Concat(String(u"Could not find file '"), path, String(u"'."))));
}

[[noreturn]] void ThrowDirectoryNotFound(const String& path)
{
    Throw(New<DirectoryNotFoundException>(Concat(String(u"Could not find a part of the path '"), path, String(u"'."))));
}

void CheckBuffer(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count)
{
    if (!buffer) ThrowArgumentNull("buffer");
    if (offset < 0) ThrowArgumentOutOfRange("offset");
    if (count < 0) ThrowArgumentOutOfRange("count");
    if (int64_t(offset) + count > buffer->Length())
        ThrowArgument("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
}

std::FILE* OpenFile(const fs::path& p, const char* mode)
{
#ifdef _WIN32
    std::wstring m(mode, mode + std::strlen(mode));
    return _wfopen(p.c_str(), m.c_str());
#else
    return std::fopen(p.c_str(), mode);
#endif
}

int Seek64(std::FILE* f, int64_t off, int origin)
{
#ifdef _WIN32
    return _fseeki64(f, off, origin);
#else
    static_assert(sizeof(long) == 8, "fseek needs a 64-bit long here");
    return std::fseek(f, long(off), origin);
#endif
}

int64_t Tell64(std::FILE* f)
{
#ifdef _WIN32
    return _ftelli64(f);
#else
    return int64_t(std::ftell(f));
#endif
}

}  // namespace

// ---- Stream -----------------------------------------------------------------------------------------------

void Stream::Write(const Ref<Array<uint8_t>>&, int32_t, int32_t) { ThrowNotSupported("Stream does not support writing."); }

int64_t Stream::Seek(int64_t offset, SeekOrigin origin)
{
    int64_t base = origin == SeekOrigin::Begin ? 0 : origin == SeekOrigin::Current ? Position() : Length();
    int64_t target = base + offset;
    if (target < 0) Throw(New<IOException>(String(u"An attempt was made to move the position before the beginning of the stream.")));
    SetPosition(target);
    return target;
}

int32_t Stream::ReadByte()
{
    auto b = New<Array<uint8_t>>(1);
    return Read(b, 0, 1) == 0 ? -1 : int32_t((*b)[0]);
}

void Stream::WriteByte(uint8_t value)
{
    auto b = New<Array<uint8_t>>(1);
    (*b)[0] = value;
    Write(b, 0, 1);
}

void Stream::CopyTo(const Ref<Stream>& destination)
{
    if (!destination) ThrowArgumentNull("destination");
    auto buffer = New<Array<uint8_t>>(81920);
    int32_t n;
    while ((n = Read(buffer, 0, buffer->Length())) > 0) destination->Write(buffer, 0, n);
}

void Stream::ReadExactly(uint8_t* dest, int32_t count)
{
    if (count <= 0) return;
    auto buffer = New<Array<uint8_t>>(count);
    int32_t total = 0;
    while (total < count)
    {
        int32_t n = Read(buffer, total, count - total);
        if (n == 0) Throw(New<EndOfStreamException>());
        total += n;
    }
    std::memcpy(dest, buffer->data(), size_t(count));
}

// ---- MemoryStream -----------------------------------------------------------------------------------------

MemoryStream::MemoryStream(const Ref<Array<uint8_t>>& buffer, bool writable) : writable_(writable), expandable_(false)
{
    if (!buffer) ThrowArgumentNull("buffer");
    data_.assign(buffer->data(), buffer->data() + buffer->Length());
}

MemoryStream::MemoryStream(const Ref<Array<uint8_t>>& buffer, int32_t index, int32_t count, bool writable)
    : writable_(writable), expandable_(false)
{
    CheckBuffer(buffer, index, count);
    data_.assign(buffer->data() + index, buffer->data() + index + count);
}

void MemoryStream::SetPosition(int64_t value)
{
    if (value < 0) ThrowArgumentOutOfRange("value");
    position_ = value;
}

int32_t MemoryStream::Read(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count)
{
    CheckBuffer(buffer, offset, count);
    int64_t available = int64_t(data_.size()) - position_;
    if (available <= 0) return 0;
    int32_t n = int32_t(std::min<int64_t>(available, count));
    std::memcpy(buffer->data() + offset, data_.data() + position_, size_t(n));
    position_ += n;
    return n;
}

int32_t MemoryStream::ReadByte()
{
    if (position_ >= int64_t(data_.size())) return -1;
    return data_[size_t(position_++)];
}

void MemoryStream::WriteRaw(const uint8_t* src, size_t count)
{
    if (!writable_) ThrowNotSupported("Stream does not support writing.");
    size_t end = size_t(position_) + count;
    if (end > data_.size())
    {
        if (!expandable_) ThrowNotSupported("Memory stream is not expandable.");
        data_.resize(end);
    }
    if (count) std::memcpy(data_.data() + position_, src, count);
    position_ = int64_t(end);
}

void MemoryStream::Write(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count)
{
    CheckBuffer(buffer, offset, count);
    WriteRaw(buffer->data() + offset, size_t(count));
}

void MemoryStream::WriteByte(uint8_t value) { WriteRaw(&value, 1); }

void MemoryStream::SetLength(int64_t length)
{
    if (length < 0) ThrowArgumentOutOfRange("value");
    if (!writable_) ThrowNotSupported("Stream does not support writing.");
    if (!expandable_ && size_t(length) > data_.size()) ThrowNotSupported("Memory stream is not expandable.");
    data_.resize(size_t(length));
    if (position_ > length) position_ = length;
}

Ref<Array<uint8_t>> MemoryStream::ToArray()
{
    auto a = New<Array<uint8_t>>(int32_t(data_.size()));
    if (!data_.empty()) std::memcpy(a->data(), data_.data(), data_.size());
    return a;
}

// ---- FileStream -------------------------------------------------------------------------------------------

FileStream::FileStream(const String& path, FileMode mode, FileAccess access, FileShare) : access_(access)
{
    fs::path p = ToPath(path);
    std::error_code ec;
    bool exists = fs::exists(p, ec);
    fs::path parent = p.parent_path();
    if (!exists && !parent.empty() && !fs::is_directory(parent, ec)) ThrowDirectoryNotFound(path);
    bool read = access != FileAccess::Write;
    bool write = access != FileAccess::Read;
    const char* m = nullptr;
    switch (mode)
    {
    case FileMode::Open:
        if (!exists) ThrowFileNotFound(path);
        m = write ? "r+b" : "rb";
        break;
    case FileMode::CreateNew:
        if (exists) ThrowIO(u"The file '", path);
        m = read ? "w+b" : "wb";
        break;
    case FileMode::Create:
        m = read ? "w+b" : "wb";
        break;
    case FileMode::OpenOrCreate:
        m = exists ? (write ? "r+b" : "rb") : "w+b";
        break;
    case FileMode::Truncate:
        if (!exists) ThrowFileNotFound(path);
        m = read ? "w+b" : "wb";
        break;
    case FileMode::Append:
        m = "ab";
        break;
    }
    file_ = OpenFile(p, m);
    if (file_ == nullptr)
        Throw(New<UnauthorizedAccessException>(Concat(String(u"Access to the path '"), path, String(u"' is denied."))));
}

FileStream::~FileStream()
{
    if (file_) std::fclose(file_);
}

void FileStream::Dispose()
{
    if (file_)
    {
        std::fclose(file_);
        file_ = nullptr;
    }
}

namespace {
[[noreturn]] void ThrowClosed() { Throw(New<InvalidOperationException>(String(u"Cannot access a closed file."))); }
}  // namespace

int64_t FileStream::Length()
{
    if (!file_) ThrowClosed();
    int64_t pos = Tell64(file_);
    Seek64(file_, 0, SEEK_END);
    int64_t len = Tell64(file_);
    Seek64(file_, pos, SEEK_SET);
    return len;
}

int64_t FileStream::Position()
{
    if (!file_) ThrowClosed();
    return Tell64(file_);
}

void FileStream::SetPosition(int64_t value)
{
    if (!file_) ThrowClosed();
    if (value < 0) ThrowArgumentOutOfRange("value");
    Seek64(file_, value, SEEK_SET);
}

int32_t FileStream::Read(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count)
{
    CheckBuffer(buffer, offset, count);
    if (!file_) ThrowClosed();
    if (!CanRead()) ThrowNotSupported("Stream does not support reading.");
    return int32_t(std::fread(buffer->data() + offset, 1, size_t(count), file_));
}

void FileStream::Write(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count)
{
    CheckBuffer(buffer, offset, count);
    if (!file_) ThrowClosed();
    if (!CanWrite()) ThrowNotSupported("Stream does not support writing.");
    if (std::fwrite(buffer->data() + offset, 1, size_t(count), file_) != size_t(count))
        Throw(New<IOException>(String(u"There is not enough space on the disk.")));
}

void FileStream::Flush()
{
    if (file_) std::fflush(file_);
}

// ---- BinaryReader -----------------------------------------------------------------------------------------

BinaryReader::BinaryReader(Ref<Stream> stream) : stream_(std::move(stream))
{
    if (!stream_) ThrowArgumentNull("input");
}

uint8_t BinaryReader::ReadByte()
{
    int32_t b = stream_->ReadByte();
    if (b < 0) Throw(New<EndOfStreamException>());
    return uint8_t(b);
}

int32_t BinaryReader::Read7BitEncodedInt()
{
    uint32_t result = 0;
    for (int shift = 0; shift < 35; shift += 7)
    {
        uint8_t b = ReadByte();
        if (shift == 28 && b > 0x0F)
            ThrowFormat("Too many bytes in what should have been a 7-bit encoded integer.");
        result |= uint32_t(b & 0x7F) << shift;
        if ((b & 0x80) == 0) return int32_t(result);
    }
    ThrowFormat("Too many bytes in what should have been a 7-bit encoded integer.");
}

String BinaryReader::ReadString()
{
    int32_t length = Read7BitEncodedInt();
    if (length < 0)
        Throw(New<IOException>(Concat(String(u"BinaryReader encountered an invalid string length of "), ToStr(length),
                                      String(u" characters."))));
    if (length == 0) return String::Empty;
    std::string bytes(size_t(length), '\0');
    stream_->ReadExactly(reinterpret_cast<uint8_t*>(bytes.data()), length);
    return String::FromUtf8(bytes);
}

namespace {
int Utf8Length(uint8_t b)
{
    if (b < 0x80) return 1;
    if (b >= 0xC2 && b <= 0xDF) return 2;
    if (b >= 0xE0 && b <= 0xEF) return 3;
    if (b >= 0xF0 && b <= 0xF4) return 4;
    return 1;
}
}  // namespace

char16_t BinaryReader::ReadChar()
{
    uint8_t buf[4];
    buf[0] = ReadByte();
    int n = Utf8Length(buf[0]);
    for (int i = 1; i < n; ++i) buf[i] = ReadByte();
    std::u16string s = detail::DecodeUtf8(buf, size_t(n));
    return s.empty() ? u'�' : s[0];
}

Ref<Array<char16_t>> BinaryReader::ReadChars(int32_t count)
{
    if (count < 0) ThrowArgumentOutOfRange("count");
    std::u16string out;
    while (int32_t(out.size()) < count)
    {
        int32_t b = stream_->ReadByte();
        if (b < 0) break;
        uint8_t buf[4] = {uint8_t(b)};
        int n = Utf8Length(buf[0]);
        int got = 1;
        for (; got < n; ++got)
        {
            int32_t c = stream_->ReadByte();
            if (c < 0) break;
            buf[got] = uint8_t(c);
        }
        out += detail::DecodeUtf8(buf, size_t(got));
    }
    auto a = New<Array<char16_t>>(int32_t(out.size()));
    if (!out.empty()) std::memcpy(a->data(), out.data(), out.size() * 2);
    return a;
}

Ref<Array<uint8_t>> BinaryReader::ReadBytes(int32_t count)
{
    if (count < 0) ThrowArgumentOutOfRange("count");
    auto buffer = New<Array<uint8_t>>(count);
    int32_t total = 0;
    while (total < count)
    {
        int32_t n = stream_->Read(buffer, total, count - total);
        if (n == 0) break;
        total += n;
    }
    if (total != count)
    {
        auto shorter = New<Array<uint8_t>>(total);
        if (total) std::memcpy(shorter->data(), buffer->data(), size_t(total));
        return shorter;
    }
    return buffer;
}

int32_t BinaryReader::PeekChar()
{
    if (!stream_->CanSeek()) return -1;
    int64_t pos = stream_->Position();
    if (pos >= stream_->Length()) return -1;
    char16_t c = ReadChar();
    stream_->SetPosition(pos);
    return int32_t(c);
}

void BinaryReader::Dispose()
{
    if (stream_) stream_->Dispose();
}

// ---- BinaryWriter -----------------------------------------------------------------------------------------

BinaryWriter::BinaryWriter(Ref<Stream> stream) : stream_(std::move(stream))
{
    if (!stream_) ThrowArgumentNull("output");
}

void BinaryWriter::Write7BitEncodedInt(int32_t value)
{
    uint32_t v = uint32_t(value);
    while (v >= 0x80)
    {
        WriteRaw(uint8_t(v | 0x80));
        v >>= 7;
    }
    WriteRaw(uint8_t(v));
}

void BinaryWriter::Write(const String& s)
{
    if (s.IsNull()) ThrowArgumentNull("value");
    std::string u = detail::EncodeUtf8(s.Value());
    Write7BitEncodedInt(int32_t(u.size()));
    auto a = New<Array<uint8_t>>(int32_t(u.size()));
    if (!u.empty()) std::memcpy(a->data(), u.data(), u.size());
    stream_->Write(a, 0, a->Length());
}

void BinaryWriter::Write(const Ref<Array<uint8_t>>& bytes)
{
    if (!bytes) ThrowArgumentNull("buffer");
    stream_->Write(bytes, 0, bytes->Length());
}

void BinaryWriter::Write(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count) { stream_->Write(bytes, index, count); }

void BinaryWriter::Dispose()
{
    if (stream_)
    {
        stream_->Flush();
        stream_->Dispose();
    }
}

// ---- File -------------------------------------------------------------------------------------------------

namespace File {

bool Exists(const String& path)
{
    if (String::IsNullOrEmpty(path)) return false;
    std::error_code ec;
    return fs::is_regular_file(ToPath(path), ec);
}

void Delete(const String& path)
{
    fs::path p = ToPath(path);
    std::error_code ec;
    if (!p.parent_path().empty() && !fs::is_directory(p.parent_path(), ec)) ThrowDirectoryNotFound(path);
    fs::remove(p, ec);  // a missing file is not an error
    if (ec) Throw(New<IOException>(Concat(String(u"The process cannot access the file '"), path, String(u"'."))));
}

void Move(const String& from, const String& to)
{
    fs::path a = ToPath(from), b = ToPath(to);
    std::error_code ec;
    if (!fs::is_regular_file(a, ec)) ThrowFileNotFound(from);
    if (fs::exists(b, ec)) Throw(New<IOException>(String(u"Cannot create a file when that file already exists.")));
#ifdef __SWITCH__
    // Eden fails renames into another directory halfway (the copy appears, the source stays and is left locked
    // until the app exits), so on Switch a move between directories is a copy + delete. The copy is done by
    // hand: libstdc++'s fs::copy_file leaves an empty file on libnx.
    if (a.lexically_normal().parent_path() != b.lexically_normal().parent_path())
    {
        bool copied = false;
        if (std::FILE* in = OpenFile(a, "rb"))
        {
            if (std::FILE* out = OpenFile(b, "wb"))
            {
                char buffer[16384];
                size_t n;
                copied = true;
                while (copied && (n = std::fread(buffer, 1, sizeof buffer, in)) > 0)
                    copied = std::fwrite(buffer, 1, n, out) == n;
                copied = !std::ferror(in) && std::fclose(out) == 0 && copied;
            }
            std::fclose(in);
        }
        if (!copied)
        {
            fs::remove(b, ec);
            ThrowIO(u"Could not move '", from);
        }
        if (!fs::remove(a, ec)) ThrowIO(u"Could not move '", from);
        return;
    }
#endif
    fs::rename(a, b, ec);
    if (ec) ThrowIO(u"Could not move '", from);
}

Ref<Array<uint8_t>> ReadAllBytes(const String& path)
{
    auto s = New<FileStream>(path, FileMode::Open, FileAccess::Read);
    int64_t len = s->Length();
    auto a = New<Array<uint8_t>>(int32_t(len));
    int32_t total = 0;
    while (total < len)
    {
        int32_t n = s->Read(a, total, int32_t(len) - total);
        if (n == 0) break;
        total += n;
    }
    s->Dispose();
    return a;
}

void WriteAllBytes(const String& path, const Ref<Array<uint8_t>>& bytes)
{
    if (!bytes) ThrowArgumentNull("bytes");
    auto s = New<FileStream>(path, FileMode::Create, FileAccess::Write);
    s->Write(bytes, 0, bytes->Length());
    s->Dispose();
}

String ReadAllText(const String& path)
{
    auto bytes = ReadAllBytes(path);
    const uint8_t* p = bytes->data();
    int32_t n = bytes->Length();
    if (n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) return String(detail::DecodeUtf8(p + 3, size_t(n - 3)));
    if (n >= 2 && p[0] == 0xFF && p[1] == 0xFE) return Encoding::Unicode()->GetString(bytes, 2, n - 2);
    if (n >= 2 && p[0] == 0xFE && p[1] == 0xFF)
    {
        std::u16string s;
        for (int32_t i = 2; i + 1 < n; i += 2) s.push_back(char16_t((p[i] << 8) | p[i + 1]));
        return String(std::move(s));
    }
    return String(detail::DecodeUtf8(p, size_t(n)));
}

void WriteAllText(const String& path, const String& contents)
{
    std::string u = contents.IsNull() ? std::string() : detail::EncodeUtf8(contents.Value());
    auto a = New<Array<uint8_t>>(int32_t(u.size()));
    if (!u.empty()) std::memcpy(a->data(), u.data(), u.size());
    WriteAllBytes(path, a);
}

}  // namespace File

// ---- Directory --------------------------------------------------------------------------------------------

namespace Directory {

bool Exists(const String& path)
{
    if (String::IsNullOrEmpty(path)) return false;
    std::error_code ec;
    return fs::is_directory(ToPath(path), ec);
}

void CreateDirectory(const String& path)
{
    std::error_code ec;
    fs::create_directories(ToPath(path), ec);
    if (ec && !fs::is_directory(ToPath(path))) ThrowIO(u"Could not create directory '", path);
}

void Delete(const String& path, bool recursive)
{
    fs::path p = ToPath(path);
    std::error_code ec;
    if (!fs::is_directory(p, ec)) ThrowDirectoryNotFound(path);
    if (recursive)
        fs::remove_all(p, ec);
    else
        fs::remove(p, ec);
    if (ec) Throw(New<IOException>(Concat(String(u"The directory is not empty. : '"), path, String(u"'"))));
}

namespace {
Ref<Array<String>> List(const String& path, bool directories)
{
    fs::path p = ToPath(path);
    std::error_code ec;
    if (!fs::is_directory(p, ec)) ThrowDirectoryNotFound(path);
    std::vector<String> names;
    for (const auto& entry : fs::directory_iterator(p, ec))
    {
        std::error_code e2;
        if (entry.is_directory(e2) != directories) continue;
        names.push_back(FromPath(entry.path().filename()));
    }
    // NTFS returns names in case-insensitive order; do the same everywhere.
    std::sort(names.begin(), names.end(), [](const String& a, const String& b) {
        return String::Compare(a, b, StringComparison::OrdinalIgnoreCase) < 0;
    });
    auto result = New<Array<String>>(int32_t(names.size()));
    for (size_t i = 0; i < names.size(); ++i) (*result)[int32_t(i)] = Path::Combine(path, names[i]);
    return result;
}
}  // namespace

Ref<Array<String>> GetFiles(const String& path) { return List(path, false); }
Ref<Array<String>> GetDirectories(const String& path) { return List(path, true); }

}  // namespace Directory

// ---- Path -------------------------------------------------------------------------------------------------

namespace Path {

namespace {
bool IsRooted(std::u16string_view p)
{
    if (p.empty()) return false;
    if (IsSep(p[0])) return true;
    size_t colon = p.find(u':');
    return colon != std::u16string_view::npos && colon > 0 && p.find_first_of(u"/\\") > colon;
}

size_t LastSep(std::u16string_view p)
{
    size_t i = p.find_last_of(u"/\\");
#ifdef _WIN32
    size_t colon = p.rfind(u':');
    if (colon != std::u16string_view::npos && (i == std::u16string_view::npos || colon > i)) i = colon;
#endif
    return i;
}
}  // namespace

String Combine(const String& a, const String& b)
{
    if (a.IsNull()) ThrowArgumentNull("path1");
    if (b.IsNull()) ThrowArgumentNull("path2");
    const auto& x = a.Value();
    const auto& y = b.Value();
    if (y.empty()) return a;
    if (x.empty() || IsRooted(y)) return b;
    std::u16string r = x;
    if (!IsSep(r.back()) && r.back() != u':') r.push_back(kDirSep);
    r += y;
    return String(std::move(r));
}

String Combine(const String& a, const String& b, const String& c) { return Combine(Combine(a, b), c); }

String GetFileName(const String& path)
{
    if (path.IsNull()) return nullptr;
    const auto& v = path.Value();
    size_t i = LastSep(v);
    if (i == std::u16string::npos) return path;
    return String(std::u16string_view(v).substr(i + 1));
}

String GetFileNameWithoutExtension(const String& path)
{
    String name = GetFileName(path);
    if (name.IsNull()) return nullptr;
    int32_t dot = name.LastIndexOf(u'.');
    return dot < 0 ? name : name.Substring(0, dot);
}

String GetExtension(const String& path)
{
    if (path.IsNull()) return nullptr;
    const auto& v = path.Value();
    size_t sep = LastSep(v);
    size_t dot = v.rfind(u'.');
    if (dot == std::u16string::npos || (sep != std::u16string::npos && dot < sep) || dot + 1 == v.size())
        return String::Empty;
    return String(std::u16string_view(v).substr(dot));
}

String GetDirectoryName(const String& path)
{
    if (String::IsNullOrEmpty(path)) return nullptr;
    const auto& v = path.Value();
    size_t i = LastSep(v);
    if (i == std::u16string::npos) return String::Empty;
    // The root itself has no directory name.
    if (i == 0 || (i > 0 && v[i - 1] == u':') || v[i] == u':') return i + 1 == v.size() ? String(nullptr) : String(std::u16string_view(v).substr(0, i + 1));
    size_t end = i;
    while (end > 0 && IsSep(v[end - 1])) --end;
    std::u16string r(v.substr(0, end));
#ifdef _WIN32
    for (auto& c : r)
        if (c == u'/') c = u'\\';
#endif
    return String(std::move(r));
}

String GetFullPath(const String& path)
{
    std::error_code ec;
    fs::path p = fs::absolute(ToPath(path), ec);
    if (ec) return path;
    return FromPath(p.lexically_normal());
}

}  // namespace Path

}  // namespace cs
