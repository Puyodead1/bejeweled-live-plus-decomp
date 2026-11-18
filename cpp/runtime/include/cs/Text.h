// System.Text.StringBuilder and System.Text.Encoding (UTF8, Unicode).
#pragma once

#include "Array.h"
#include "Core.h"
#include "String.h"

#include <string>

namespace cs {

class StringBuilder final : public virtual Object
{
public:
    StringBuilder() = default;
    explicit StringBuilder(int32_t capacity) { buffer_.reserve(size_t(capacity < 0 ? 0 : capacity)); }
    explicit StringBuilder(const String& value)
    {
        if (!value.IsNull()) buffer_ = value.Value();
    }

    int32_t Length() const noexcept { return int32_t(buffer_.size()); }
    void SetLength(int32_t length)
    {
        if (length < 0) ThrowArgumentOutOfRange("value");
        buffer_.resize(size_t(length), u'\0');
    }
    int32_t Capacity() const noexcept { return int32_t(buffer_.capacity()); }

    char16_t& operator[](int32_t index)
    {
        if (uint32_t(index) >= uint32_t(buffer_.size())) ThrowIndexOutOfRange();
        return buffer_[size_t(index)];
    }

    // Append(x) for anything String.Concat accepts.
    template <class T>
    Ref<StringBuilder> Append(const T& value)
    {
        if constexpr (std::is_same_v<T, char16_t>)
            buffer_.push_back(value);
        else
        {
            String s = ToStr(value);
            if (!s.IsNull()) buffer_ += s.Value();
        }
        return Ref<StringBuilder>(this);
    }
    Ref<StringBuilder> Append(char16_t c, int32_t repeat)
    {
        if (repeat < 0) ThrowArgumentOutOfRange("repeatCount");
        buffer_.append(size_t(repeat), c);
        return Ref<StringBuilder>(this);
    }
    Ref<StringBuilder> Append(const String& s, int32_t start, int32_t count)
    {
        if (s.IsNull())
        {
            if (start != 0 || count != 0) ThrowArgumentNull("value");
            return Ref<StringBuilder>(this);
        }
        if (start < 0 || count < 0 || int64_t(start) + count > s.Length()) ThrowArgumentOutOfRange("startIndex");
        buffer_.append(s.Value(), size_t(start), size_t(count));
        return Ref<StringBuilder>(this);
    }
    Ref<StringBuilder> AppendLine()
    {
        buffer_ += kNewLine;
        return Ref<StringBuilder>(this);
    }
    template <class T>
    Ref<StringBuilder> AppendLine(const T& value)
    {
        Append(value);
        return AppendLine();
    }
    template <class... A>
    Ref<StringBuilder> AppendFormat(const String& format, const A&... args)
    {
        return Append(String::Format(format, args...));
    }

    Ref<StringBuilder> Insert(int32_t index, const String& value);
    Ref<StringBuilder> Remove(int32_t start, int32_t length);
    Ref<StringBuilder> Replace(const String& oldValue, const String& newValue);
    Ref<StringBuilder> Replace(char16_t oldChar, char16_t newChar);
    Ref<StringBuilder> Clear()
    {
        buffer_.clear();
        return Ref<StringBuilder>(this);
    }

    String ToString() override { return String(buffer_); }
    String ToString(int32_t start, int32_t length);

    // Environment.NewLine on the platform the C# build runs on (Windows).
    static constexpr const char16_t* kNewLine = u"\r\n";

private:
    std::u16string buffer_;
};

class Encoding : public virtual Object
{
public:
    static Ref<Encoding> UTF8();
    static Ref<Encoding> Unicode();  // UTF-16 little-endian

    virtual Ref<Array<uint8_t>> GetBytes(const String& s) = 0;
    virtual int32_t GetByteCount(const String& s) = 0;
    virtual String GetString(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count) = 0;
    String GetString(const Ref<Array<uint8_t>>& bytes)
    {
        if (!bytes) ThrowArgumentNull("bytes");
        return GetString(bytes, 0, bytes->Length());
    }
    Ref<Array<char16_t>> GetChars(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count);
    Ref<Array<char16_t>> GetChars(const Ref<Array<uint8_t>>& bytes)
    {
        if (!bytes) ThrowArgumentNull("bytes");
        return GetChars(bytes, 0, bytes->Length());
    }
};

namespace detail {
// UTF-8 <-> UTF-16 with .NET's replacement behaviour (invalid sequences become U+FFFD).
std::u16string DecodeUtf8(const uint8_t* data, size_t length);
std::string EncodeUtf8(std::u16string_view text);
}  // namespace detail

}  // namespace cs
