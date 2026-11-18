#include "cs/Text.h"

#include "cs/Exceptions.h"

namespace cs {

// ---- StringBuilder ----------------------------------------------------------------------------------------

Ref<StringBuilder> StringBuilder::Insert(int32_t index, const String& value)
{
    if (index < 0 || size_t(index) > buffer_.size()) ThrowArgumentOutOfRange("index");
    if (!value.IsNull()) buffer_.insert(size_t(index), value.Value());
    return Ref<StringBuilder>(this);
}

Ref<StringBuilder> StringBuilder::Remove(int32_t start, int32_t length)
{
    if (length < 0) ThrowArgumentOutOfRange("length");
    if (start < 0) ThrowArgumentOutOfRange("startIndex");
    if (int64_t(start) + length > int64_t(buffer_.size())) ThrowArgumentOutOfRange("length");
    buffer_.erase(size_t(start), size_t(length));
    return Ref<StringBuilder>(this);
}

Ref<StringBuilder> StringBuilder::Replace(const String& oldValue, const String& newValue)
{
    if (oldValue.IsNull()) ThrowArgumentNull("oldValue");
    if (oldValue.Value().empty()) ThrowArgument("The value cannot be an empty string. (Parameter 'oldValue')");
    const auto& from = oldValue.Value();
    std::u16string_view to = newValue.IsNull() ? std::u16string_view() : std::u16string_view(newValue.Value());
    std::u16string r;
    size_t last = 0, pos;
    while ((pos = buffer_.find(from, last)) != std::u16string::npos)
    {
        r.append(buffer_, last, pos - last);
        r.append(to);
        last = pos + from.size();
    }
    if (last == 0) return Ref<StringBuilder>(this);
    r.append(buffer_, last, std::u16string::npos);
    buffer_ = std::move(r);
    return Ref<StringBuilder>(this);
}

Ref<StringBuilder> StringBuilder::Replace(char16_t oldChar, char16_t newChar)
{
    for (auto& c : buffer_)
        if (c == oldChar) c = newChar;
    return Ref<StringBuilder>(this);
}

String StringBuilder::ToString(int32_t start, int32_t length)
{
    if (start < 0) ThrowArgumentOutOfRange("startIndex");
    if (length < 0 || int64_t(start) + length > int64_t(buffer_.size())) ThrowArgumentOutOfRange("length");
    return String(std::u16string_view(buffer_).substr(size_t(start), size_t(length)));
}

// ---- UTF-8 ------------------------------------------------------------------------------------------------

namespace detail {

std::u16string DecodeUtf8(const uint8_t* p, size_t n)
{
    std::u16string out;
    out.reserve(n);
    size_t i = 0;
    while (i < n)
    {
        uint8_t b = p[i];
        if (b < 0x80)
        {
            out.push_back(char16_t(b));
            ++i;
            continue;
        }
        int len;
        uint32_t cp, min;
        if (b >= 0xC2 && b <= 0xDF) len = 2, cp = b & 0x1Fu, min = 0x80;
        else if (b >= 0xE0 && b <= 0xEF) len = 3, cp = b & 0x0Fu, min = 0x800;
        else if (b >= 0xF0 && b <= 0xF4) len = 4, cp = b & 0x07u, min = 0x10000;
        else
        {
            out.push_back(u'�');
            ++i;
            continue;
        }
        // Consume as many valid continuation bytes as possible; a broken sequence becomes one U+FFFD
        // (the "maximal subpart" rule .NET follows).
        int got = 1;
        bool bad = false;
        while (got < len)
        {
            if (i + size_t(got) >= n) { bad = true; break; }
            uint8_t c = p[i + size_t(got)];
            uint8_t lo = 0x80, hi = 0xBF;
            if (got == 1)
            {
                if (b == 0xE0) lo = 0xA0;
                if (b == 0xED) hi = 0x9F;
                if (b == 0xF0) lo = 0x90;
                if (b == 0xF4) hi = 0x8F;
            }
            if (c < lo || c > hi) { bad = true; break; }
            cp = (cp << 6) | (c & 0x3Fu);
            ++got;
        }
        i += size_t(got);
        if (bad || cp < min)
        {
            out.push_back(u'�');
            continue;
        }
        if (cp >= 0x10000)
        {
            cp -= 0x10000;
            out.push_back(char16_t(0xD800 + (cp >> 10)));
            out.push_back(char16_t(0xDC00 + (cp & 0x3FF)));
        }
        else
            out.push_back(char16_t(cp));
    }
    return out;
}

std::string EncodeUtf8(std::u16string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        uint32_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF)
        {
            c = 0x10000 + ((c - 0xD800) << 10) + (uint32_t(s[i + 1]) - 0xDC00);
            ++i;
        }
        else if (c >= 0xD800 && c <= 0xDFFF)
            c = 0xFFFD;  // lone surrogate
        if (c < 0x80)
            out.push_back(char(c));
        else if (c < 0x800)
        {
            out.push_back(char(0xC0 | (c >> 6)));
            out.push_back(char(0x80 | (c & 0x3F)));
        }
        else if (c < 0x10000)
        {
            out.push_back(char(0xE0 | (c >> 12)));
            out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(char(0x80 | (c & 0x3F)));
        }
        else
        {
            out.push_back(char(0xF0 | (c >> 18)));
            out.push_back(char(0x80 | ((c >> 12) & 0x3F)));
            out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(char(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

}  // namespace detail

// ---- Encoding ---------------------------------------------------------------------------------------------

namespace {

Ref<Array<uint8_t>> ToArray(const void* data, size_t n)
{
    auto a = New<Array<uint8_t>>(int32_t(n));
    if (n) std::memcpy(a->data(), data, n);
    return a;
}

void CheckBytes(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count)
{
    if (!bytes) ThrowArgumentNull("bytes");
    if (index < 0) ThrowArgumentOutOfRange("index");
    if (count < 0) ThrowArgumentOutOfRange("count");
    if (int64_t(index) + count > bytes->Length()) ThrowArgumentOutOfRange("bytes");
}

class Utf8Encoding final : public Encoding
{
public:
    Ref<Array<uint8_t>> GetBytes(const String& s) override
    {
        if (s.IsNull()) ThrowArgumentNull("s");
        std::string u = detail::EncodeUtf8(s.Value());
        return ToArray(u.data(), u.size());
    }
    int32_t GetByteCount(const String& s) override
    {
        if (s.IsNull()) ThrowArgumentNull("s");
        return int32_t(detail::EncodeUtf8(s.Value()).size());
    }
    String GetString(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count) override
    {
        CheckBytes(bytes, index, count);
        return String(detail::DecodeUtf8(bytes->data() + index, size_t(count)));
    }
};

class UnicodeEncoding final : public Encoding
{
public:
    Ref<Array<uint8_t>> GetBytes(const String& s) override
    {
        if (s.IsNull()) ThrowArgumentNull("s");
        const auto& v = s.Value();
        return ToArray(v.data(), v.size() * 2);
    }
    int32_t GetByteCount(const String& s) override
    {
        if (s.IsNull()) ThrowArgumentNull("s");
        return int32_t(s.Value().size() * 2);
    }
    String GetString(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count) override
    {
        CheckBytes(bytes, index, count);
        std::u16string s(size_t(count / 2), u'\0');
        if (!s.empty()) std::memcpy(s.data(), bytes->data() + index, s.size() * 2);
        if (count % 2) s.push_back(u'�');
        return String(std::move(s));
    }
};

}  // namespace

Ref<Encoding> Encoding::UTF8()
{
    static const Ref<Encoding> e = New<Utf8Encoding>();
    return e;
}

Ref<Encoding> Encoding::Unicode()
{
    static const Ref<Encoding> e = New<UnicodeEncoding>();
    return e;
}

Ref<Array<char16_t>> Encoding::GetChars(const Ref<Array<uint8_t>>& bytes, int32_t index, int32_t count)
{
    return GetString(bytes, index, count).ToCharArray();
}

}  // namespace cs
