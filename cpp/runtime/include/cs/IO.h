// System.IO: streams, BinaryReader/Writer, and the File/Directory/Path helpers the game uses.
#pragma once

#include "Array.h"
#include "Core.h"
#include "String.h"

#include <cstdio>
#include <vector>

namespace cs {

enum class SeekOrigin : int32_t { Begin = 0, Current = 1, End = 2 };
enum class FileMode : int32_t { CreateNew = 1, Create = 2, Open = 3, OpenOrCreate = 4, Truncate = 5, Append = 6 };
enum class FileAccess : int32_t { Read = 1, Write = 2, ReadWrite = 3 };
enum class FileShare : int32_t { None = 0, Read = 1, Write = 2, ReadWrite = 3, Delete = 4 };

class Stream : public IDisposable
{
public:
    virtual bool CanRead() { return true; }
    virtual bool CanSeek() { return true; }
    virtual bool CanWrite() { return false; }
    virtual int64_t Length() = 0;
    virtual int64_t Position() = 0;
    virtual void SetPosition(int64_t value) = 0;
    virtual int32_t Read(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count) = 0;
    virtual void Write(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count);
    virtual int64_t Seek(int64_t offset, SeekOrigin origin);
    virtual void Flush() {}
    virtual void Close() { Dispose(); }
    void Dispose() override {}

    // Returns the byte read, or -1 at the end.
    virtual int32_t ReadByte();
    virtual void WriteByte(uint8_t value);
    void CopyTo(const Ref<Stream>& destination);

    // Reads exactly `count` bytes into raw memory or throws EndOfStreamException.
    void ReadExactly(uint8_t* dest, int32_t count);
};

class MemoryStream final : public Stream
{
public:
    MemoryStream() : writable_(true), expandable_(true) {}
    explicit MemoryStream(int32_t capacity) : writable_(true), expandable_(true) { data_.reserve(size_t(capacity)); }
    explicit MemoryStream(const Ref<Array<uint8_t>>& buffer, bool writable = true);
    MemoryStream(const Ref<Array<uint8_t>>& buffer, int32_t index, int32_t count, bool writable = true);

    bool CanWrite() override { return writable_; }
    int64_t Length() override { return int64_t(data_.size()); }
    int64_t Position() override { return position_; }
    void SetPosition(int64_t value) override;
    int32_t Read(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count) override;
    void Write(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count) override;
    int32_t ReadByte() override;
    void WriteByte(uint8_t value) override;
    void SetLength(int64_t length);
    Ref<Array<uint8_t>> ToArray();
    const uint8_t* RawData() const noexcept { return data_.data(); }

private:
    void WriteRaw(const uint8_t* src, size_t count);

    std::vector<uint8_t> data_;
    int64_t position_ = 0;
    bool writable_;
    bool expandable_;
};

class FileStream final : public Stream
{
public:
    FileStream(const String& path, FileMode mode, FileAccess access = FileAccess::ReadWrite,
               FileShare share = FileShare::Read);
    ~FileStream() override;

    bool CanRead() override { return access_ != FileAccess::Write; }
    bool CanWrite() override { return access_ != FileAccess::Read; }
    int64_t Length() override;
    int64_t Position() override;
    void SetPosition(int64_t value) override;
    int32_t Read(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count) override;
    void Write(const Ref<Array<uint8_t>>& buffer, int32_t offset, int32_t count) override;
    void Flush() override;
    void Dispose() override;

private:
    std::FILE* file_ = nullptr;
    FileAccess access_;
};

class BinaryReader : public IDisposable
{
public:
    explicit BinaryReader(Ref<Stream> stream);

    Ref<Stream> BaseStream() const { return stream_; }
    bool ReadBoolean() { return ReadByte() != 0; }
    uint8_t ReadByte();
    int8_t ReadSByte() { return int8_t(ReadByte()); }
    int16_t ReadInt16() { return Read<int16_t>(); }
    uint16_t ReadUInt16() { return Read<uint16_t>(); }
    int32_t ReadInt32() { return Read<int32_t>(); }
    uint32_t ReadUInt32() { return Read<uint32_t>(); }
    int64_t ReadInt64() { return Read<int64_t>(); }
    uint64_t ReadUInt64() { return Read<uint64_t>(); }
    float ReadSingle() { return Read<float>(); }
    double ReadDouble() { return Read<double>(); }
    char16_t ReadChar();
    // Length-prefixed (7-bit encoded) UTF-8 string.
    String ReadString();
    int32_t Read7BitEncodedInt();
    // Reads `count` UTF-8 characters.
    Ref<Array<char16_t>> ReadChars(int32_t count);
    // Reads up to `count` bytes; fewer only at the end of the stream.
    Ref<Array<uint8_t>> ReadBytes(int32_t count);
    int32_t PeekChar();
    void Close() { Dispose(); }
    void Dispose() override;

private:
    template <class T>
    T Read()
    {
        T v;
        stream_->ReadExactly(reinterpret_cast<uint8_t*>(&v), int32_t(sizeof(T)));
        return v;
    }
    Ref<Stream> stream_;
};

class BinaryWriter : public IDisposable
{
public:
    explicit BinaryWriter(Ref<Stream> stream);

    Ref<Stream> BaseStream() const { return stream_; }
    void Write(bool v) { WriteRaw(uint8_t(v ? 1 : 0)); }
    void Write(uint8_t v) { WriteRaw(v); }
    void Write(int8_t v) { WriteRaw(v); }
    void Write(int16_t v) { WriteRaw(v); }
    void Write(uint16_t v) { WriteRaw(v); }
    void Write(int32_t v) { WriteRaw(v); }
    void Write(uint32_t v) { WriteRaw(v); }
    void Write(int64_t v) { WriteRaw(v); }
    void Write(uint64_t v) { WriteRaw(v); }
    void Write(float v) { WriteRaw(v); }
    void Write(double v) { WriteRaw(v); }
    void Write(const String& s);
    void Write(const Ref<Array<uint8_t>>& bytes);
    void Write(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count);
    void Write7BitEncodedInt(int32_t value);
    void Flush() { stream_->Flush(); }
    void Close() { Dispose(); }
    void Dispose() override;

private:
    template <class T>
    void WriteRaw(T v)
    {
        auto a = New<Array<uint8_t>>(int32_t(sizeof(T)));
        std::memcpy(a->data(), &v, sizeof(T));
        stream_->Write(a, 0, int32_t(sizeof(T)));
    }
    Ref<Stream> stream_;
};

// Paths are UTF-8 on disk; on Switch they start with sdmc:/ or romfs:/.
namespace File {
bool Exists(const String& path);
void Delete(const String& path);
void Move(const String& from, const String& to);
String ReadAllText(const String& path);
void WriteAllText(const String& path, const String& contents);
Ref<Array<uint8_t>> ReadAllBytes(const String& path);
void WriteAllBytes(const String& path, const Ref<Array<uint8_t>>& bytes);
}  // namespace File

namespace Directory {
bool Exists(const String& path);
void CreateDirectory(const String& path);
void Delete(const String& path, bool recursive = false);
Ref<Array<String>> GetFiles(const String& path);
Ref<Array<String>> GetDirectories(const String& path);
}  // namespace Directory

namespace Path {
String Combine(const String& a, const String& b);
String Combine(const String& a, const String& b, const String& c);
String GetFileName(const String& path);
String GetFileNameWithoutExtension(const String& path);
String GetExtension(const String& path);
String GetDirectoryName(const String& path);
String GetFullPath(const String& path);
}  // namespace Path

}  // namespace cs
