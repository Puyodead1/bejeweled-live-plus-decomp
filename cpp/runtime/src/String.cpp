#include "cs/String.h"

#include "cs/Array.h"
#include "cs/Exceptions.h"
#include "cs/Text.h"

#include <vector>

namespace cs {

// ---- StringObject -----------------------------------------------------------------------------------------

String StringObject::ToString() { return String(Ref<StringObject>(this)); }

bool StringObject::Equals(const Ref<Object>& other)
{
    auto* s = dynamic_cast<StringObject*>(other.get());
    return s != nullptr && s->value == value;
}

int32_t StringObject::GetHashCode() { return String(Ref<StringObject>(this)).GetHashCode(); }

// ---- construction -----------------------------------------------------------------------------------------

const String String::Empty = String(std::u16string());

String::String(const char16_t* s)
{
    if (s != nullptr) obj_ = New<StringObject>(std::u16string(s));
}
String::String(std::u16string s) : obj_(New<StringObject>(std::move(s))) {}
String::String(std::u16string_view s) : obj_(New<StringObject>(std::u16string(s))) {}
String::String(const char16_t* s, size_t length) : obj_(New<StringObject>(std::u16string(s, length))) {}
String::String(char16_t c, int32_t count)
{
    if (count < 0) ThrowArgumentOutOfRange("count");
    obj_ = New<StringObject>(std::u16string(size_t(count), c));
}

String String::FromUtf8(std::string_view utf8)
{
    return String(detail::DecodeUtf8(reinterpret_cast<const uint8_t*>(utf8.data()), utf8.size()));
}

String String::FromLatin1(std::string_view text)
{
    std::u16string s(text.size(), u'\0');
    for (size_t i = 0; i < text.size(); ++i) s[i] = char16_t(uint8_t(text[i]));
    return String(std::move(s));
}

std::string String::ToUtf8() const
{
    if (IsNull()) return {};
    return detail::EncodeUtf8(Value());
}

const std::u16string& String::Value() const
{
    if (!obj_) ThrowNullReference();
    return obj_.get()->value;
}

char16_t String::operator[](int32_t index) const
{
    const auto& v = Value();
    if (uint32_t(index) >= uint32_t(v.size())) ThrowIndexOutOfRange();
    return v[size_t(index)];
}

bool operator==(const String& a, const String& b) noexcept
{
    if (a.obj_.get() == b.obj_.get()) return true;
    if (a.IsNull() || b.IsNull()) return false;
    return a.obj_.get()->value == b.obj_.get()->value;
}

// ---- char -------------------------------------------------------------------------------------------------

namespace Char {

bool IsWhiteSpace(char16_t c)
{
    if (c < 0x100) return c == u' ' || (c >= 0x09 && c <= 0x0D) || c == 0x85 || c == 0xA0;
    return c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F ||
           c == 0x205F || c == 0x3000;
}

bool IsDigit(char16_t c)
{
    if (c < 0x100) return c >= u'0' && c <= u'9';
    return (c >= 0x0660 && c <= 0x0669) || (c >= 0x06F0 && c <= 0x06F9) || (c >= 0x0966 && c <= 0x096F) ||
           (c >= 0xFF10 && c <= 0xFF19);
}

bool IsNumber(char16_t c)
{
    if (IsDigit(c)) return true;
    return c == 0xB2 || c == 0xB3 || c == 0xB9 || c == 0xBC || c == 0xBD || c == 0xBE || (c >= 0x2150 && c <= 0x2189) ||
           (c >= 0x2460 && c <= 0x249B);
}

bool IsLetter(char16_t c)
{
    if (c < 0x80) return (c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z');
    if (c < 0x100) return c == 0xAA || c == 0xB5 || c == 0xBA || (c >= 0xC0 && c != 0xD7 && c != 0xF7);
    if (c <= 0x02C1) return true;  // Latin Extended-A/B, IPA
    if (c >= 0x0370 && c <= 0x03FF) return c != 0x0375 && c != 0x037E && c != 0x0384 && c != 0x0385 && c != 0x0387;
    if (c >= 0x0400 && c <= 0x0481) return true;
    if (c >= 0x048A && c <= 0x052F) return true;
    if (c >= 0x1E00 && c <= 0x1FFF) return true;
    if (c >= 0x3041 && c <= 0x3096) return true;
    if (c >= 0x30A1 && c <= 0x30FA) return true;
    if (c >= 0x4E00 && c <= 0x9FFF) return true;
    if (c >= 0xAC00 && c <= 0xD7A3) return true;
    if (c >= 0xFF21 && c <= 0xFF3A) return true;
    if (c >= 0xFF41 && c <= 0xFF5A) return true;
    return false;
}

bool IsLetterOrDigit(char16_t c) { return IsLetter(c) || IsDigit(c); }

bool IsUpper(char16_t c)
{
    if (c < 0x80) return c >= u'A' && c <= u'Z';
    return ToLower(c) != c;
}

bool IsLower(char16_t c)
{
    if (c < 0x80) return c >= u'a' && c <= u'z';
    if (c == 0xDF || c == 0xAA || c == 0xBA) return c == 0xDF;
    return ToUpper(c) != c || c == 0x0138 || c == 0x0149;
}

bool IsPunctuation(char16_t c)
{
    if (c < 0x80)
    {
        switch (c)
        {
        case u'!': case u'"': case u'#': case u'%': case u'&': case u'\'': case u'(': case u')': case u'*':
        case u',': case u'-': case u'.': case u'/': case u':': case u';': case u'?': case u'@': case u'[':
        case u'\\': case u']': case u'_': case u'{': case u'}':
            return true;
        default:
            return false;
        }
    }
    if (c < 0x100) return c == 0xA1 || c == 0xA7 || c == 0xAB || c == 0xB6 || c == 0xB7 || c == 0xBB || c == 0xBF;
    return (c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x2043) || (c >= 0x2045 && c <= 0x2051) ||
           (c >= 0x2053 && c <= 0x205E) || (c >= 0x3001 && c <= 0x3003) || (c >= 0x3008 && c <= 0x3011);
}

// Invariant simple case mapping for the scripts the game's text uses.
char16_t ToUpper(char16_t c)
{
    if (c < 0x80) return (c >= u'a' && c <= u'z') ? char16_t(c - 32) : c;
    if (c < 0x100)
    {
        if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return char16_t(c - 32);
        if (c == 0xFF) return 0x0178;
        if (c == 0xB5) return 0x039C;
        return c;
    }
    if (c < 0x180)
    {
        if (c == 0x0131) return u'I';
        if (c == 0x017F) return u'S';
        if ((c >= 0x0139 && c <= 0x0148) || (c >= 0x0179 && c <= 0x017E)) return (c & 1) == 0 ? char16_t(c - 1) : c;
        if (c == 0x0130 || c == 0x0138 || c == 0x0149 || c == 0x0178) return c;
        return (c & 1) == 1 ? char16_t(c - 1) : c;
    }
    if (c >= 0x03B1 && c <= 0x03C9 && c != 0x03C2) return char16_t(c - 32);
    if (c == 0x03C2) return 0x03A3;
    if (c == 0x03AC) return 0x0386;
    if (c >= 0x03AD && c <= 0x03AF) return char16_t(c - 37);
    if (c == 0x03CC) return 0x038C;
    if (c == 0x03CD || c == 0x03CE) return char16_t(c - 63);
    if (c >= 0x0430 && c <= 0x044F) return char16_t(c - 32);
    if (c >= 0x0450 && c <= 0x045F) return char16_t(c - 80);
    if (c >= 0xFF41 && c <= 0xFF5A) return char16_t(c - 32);
    return c;
}

char16_t ToLower(char16_t c)
{
    if (c < 0x80) return (c >= u'A' && c <= u'Z') ? char16_t(c + 32) : c;
    if (c < 0x100)
    {
        if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return char16_t(c + 32);
        return c;
    }
    if (c < 0x180)
    {
        if (c == 0x0178) return 0xFF;
        if ((c >= 0x0139 && c <= 0x0148) || (c >= 0x0179 && c <= 0x017E)) return (c & 1) == 1 ? char16_t(c + 1) : c;
        if (c == 0x0130 || c == 0x0131 || c == 0x0138 || c == 0x0149 || c == 0x017F) return c;
        return (c & 1) == 0 ? char16_t(c + 1) : c;
    }
    if (c >= 0x0391 && c <= 0x03A9 && c != 0x03A2) return char16_t(c + 32);
    if (c == 0x0386) return 0x03AC;
    if (c >= 0x0388 && c <= 0x038A) return char16_t(c + 37);
    if (c == 0x038C) return 0x03CC;
    if (c == 0x038E || c == 0x038F) return char16_t(c + 63);
    if (c >= 0x0410 && c <= 0x042F) return char16_t(c + 32);
    if (c >= 0x0400 && c <= 0x040F) return char16_t(c + 80);
    if (c >= 0xFF21 && c <= 0xFF3A) return char16_t(c + 32);
    return c;
}

}  // namespace Char

// ---- instance methods -------------------------------------------------------------------------------------

namespace {

void CheckRange(const std::u16string& v, int32_t start, int32_t length, const char* startName = "startIndex")
{
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange(startName);
    if (length < 0 || int64_t(start) + length > int64_t(v.size())) ThrowArgumentOutOfRange("length");
}

bool CharIn(char16_t c, const Ref<Array<char16_t>>& chars)
{
    for (char16_t x : *chars)
        if (x == c) return true;
    return false;
}

template <class Pred>
String TrimImpl(const String& s, bool start, bool end, Pred pred)
{
    const auto& v = s.Value();
    size_t b = 0, e = v.size();
    if (start)
        while (b < e && pred(v[b])) ++b;
    if (end)
        while (e > b && pred(v[e - 1])) --e;
    if (b == 0 && e == v.size()) return s;
    return String(std::u16string_view(v).substr(b, e - b));
}

bool EqualsIgnoreCase(std::u16string_view a, std::u16string_view b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i] && Char::ToUpper(a[i]) != Char::ToUpper(b[i])) return false;
    return true;
}

bool IgnoreCase(StringComparison c)
{
    return c == StringComparison::CurrentCultureIgnoreCase || c == StringComparison::InvariantCultureIgnoreCase ||
           c == StringComparison::OrdinalIgnoreCase;
}

bool IsCulture(StringComparison c)
{
    return c != StringComparison::Ordinal && c != StringComparison::OrdinalIgnoreCase;
}

int32_t Sign(int64_t v) { return v < 0 ? -1 : (v > 0 ? 1 : 0); }

int32_t OrdinalCompare(std::u16string_view a, std::u16string_view b, bool ignoreCase)
{
    size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
    {
        char16_t x = a[i], y = b[i];
        if (ignoreCase) x = Char::ToUpper(x), y = Char::ToUpper(y);
        if (x != y) return int32_t(x) - int32_t(y);
    }
    return int32_t(int64_t(a.size()) - int64_t(b.size()));
}

}  // namespace

String String::Substring(int32_t start) const
{
    const auto& v = Value();
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    if (start == 0) return *this;
    return String(std::u16string_view(v).substr(size_t(start)));
}

String String::Substring(int32_t start, int32_t length) const
{
    const auto& v = Value();
    CheckRange(v, start, length);
    if (start == 0 && size_t(length) == v.size()) return *this;
    return String(std::u16string_view(v).substr(size_t(start), size_t(length)));
}

String String::Remove(int32_t start) const
{
    const auto& v = Value();
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    return String(std::u16string_view(v).substr(0, size_t(start)));
}

String String::Remove(int32_t start, int32_t count) const
{
    const auto& v = Value();
    if (start < 0) ThrowArgumentOutOfRange("startIndex");
    if (count < 0) ThrowArgumentOutOfRange("count");
    if (int64_t(start) + count > int64_t(v.size())) ThrowArgumentOutOfRange("count");
    std::u16string r = v;
    r.erase(size_t(start), size_t(count));
    return String(std::move(r));
}

String String::Insert(int32_t start, const String& value) const
{
    const auto& v = Value();
    if (value.IsNull()) ThrowArgumentNull("value");
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    std::u16string r = v;
    r.insert(size_t(start), value.Value());
    return String(std::move(r));
}

String String::Replace(char16_t oldChar, char16_t newChar) const
{
    const auto& v = Value();
    if (v.find(oldChar) == std::u16string::npos) return *this;
    std::u16string r = v;
    for (auto& c : r)
        if (c == oldChar) c = newChar;
    return String(std::move(r));
}

String String::Replace(const String& oldValue, const String& newValue) const
{
    const auto& v = Value();
    if (oldValue.IsNull()) ThrowArgumentNull("oldValue");
    if (oldValue.Value().empty()) ThrowArgument("String cannot be of zero length. (Parameter 'oldValue')");
    const auto& from = oldValue.Value();
    std::u16string_view to = newValue.IsNull() ? std::u16string_view() : std::u16string_view(newValue.Value());
    size_t pos = v.find(from);
    if (pos == std::u16string::npos) return *this;
    std::u16string r;
    r.reserve(v.size());
    size_t last = 0;
    while (pos != std::u16string::npos)
    {
        r.append(v, last, pos - last);
        r.append(to);
        last = pos + from.size();
        pos = v.find(from, last);
    }
    r.append(v, last, std::u16string::npos);
    return String(std::move(r));
}

String String::ToUpper() const
{
    std::u16string r = Value();
    bool changed = false;
    for (auto& c : r)
    {
        char16_t u = Char::ToUpper(c);
        changed |= u != c;
        c = u;
    }
    return changed ? String(std::move(r)) : *this;
}

String String::ToLower() const
{
    std::u16string r = Value();
    bool changed = false;
    for (auto& c : r)
    {
        char16_t l = Char::ToLower(c);
        changed |= l != c;
        c = l;
    }
    return changed ? String(std::move(r)) : *this;
}

String String::Trim() const { return TrimImpl(*this, true, true, Char::IsWhiteSpace); }
String String::TrimStart() const { return TrimImpl(*this, true, false, Char::IsWhiteSpace); }
String String::TrimEnd() const { return TrimImpl(*this, false, true, Char::IsWhiteSpace); }
String String::Trim(char16_t c) const { return TrimImpl(*this, true, true, [c](char16_t x) { return x == c; }); }
String String::TrimStart(char16_t c) const { return TrimImpl(*this, true, false, [c](char16_t x) { return x == c; }); }
String String::TrimEnd(char16_t c) const { return TrimImpl(*this, false, true, [c](char16_t x) { return x == c; }); }

// A null or empty set means white space, as in .NET.
String String::Trim(const Ref<Array<char16_t>>& chars) const
{
    if (!chars || chars->Length() == 0) return Trim();
    return TrimImpl(*this, true, true, [&](char16_t x) { return CharIn(x, chars); });
}
String String::TrimStart(const Ref<Array<char16_t>>& chars) const
{
    if (!chars || chars->Length() == 0) return TrimStart();
    return TrimImpl(*this, true, false, [&](char16_t x) { return CharIn(x, chars); });
}
String String::TrimEnd(const Ref<Array<char16_t>>& chars) const
{
    if (!chars || chars->Length() == 0) return TrimEnd();
    return TrimImpl(*this, false, true, [&](char16_t x) { return CharIn(x, chars); });
}

String String::PadLeft(int32_t totalWidth, char16_t pad) const
{
    const auto& v = Value();
    if (totalWidth < 0) ThrowArgumentOutOfRange("totalWidth");
    if (size_t(totalWidth) <= v.size()) return *this;
    std::u16string r(size_t(totalWidth) - v.size(), pad);
    r += v;
    return String(std::move(r));
}

String String::PadRight(int32_t totalWidth, char16_t pad) const
{
    const auto& v = Value();
    if (totalWidth < 0) ThrowArgumentOutOfRange("totalWidth");
    if (size_t(totalWidth) <= v.size()) return *this;
    std::u16string r = v;
    r.append(size_t(totalWidth) - v.size(), pad);
    return String(std::move(r));
}

int32_t String::IndexOf(char16_t c) const { return IndexOf(c, 0); }

int32_t String::IndexOf(char16_t c, int32_t start) const
{
    const auto& v = Value();
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    size_t p = v.find(c, size_t(start));
    return p == std::u16string::npos ? -1 : int32_t(p);
}

int32_t String::IndexOf(char16_t c, int32_t start, int32_t count) const
{
    const auto& v = Value();
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    if (count < 0 || int64_t(start) + count > int64_t(v.size())) ThrowArgumentOutOfRange("count");
    for (int32_t i = start; i < start + count; ++i)
        if (v[size_t(i)] == c) return i;
    return -1;
}

int32_t String::IndexOf(const String& s) const { return IndexOf(s, 0, StringComparison::CurrentCulture); }
int32_t String::IndexOf(const String& s, int32_t start) const { return IndexOf(s, start, StringComparison::CurrentCulture); }
int32_t String::IndexOf(const String& s, StringComparison comparison) const { return IndexOf(s, 0, comparison); }

int32_t String::IndexOf(const String& s, int32_t start, StringComparison comparison) const
{
    const auto& v = Value();
    if (s.IsNull()) ThrowArgumentNull("value");
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    const auto& needle = s.Value();
    if (!IgnoreCase(comparison))
    {
        size_t p = v.find(needle, size_t(start));
        return p == std::u16string::npos ? -1 : int32_t(p);
    }
    if (needle.size() > v.size()) return -1;
    for (size_t i = size_t(start); i + needle.size() <= v.size(); ++i)
        if (EqualsIgnoreCase(std::u16string_view(v).substr(i, needle.size()), needle)) return int32_t(i);
    return -1;
}

int32_t String::IndexOfAny(const Ref<Array<char16_t>>& chars) const { return IndexOfAny(chars, 0); }

int32_t String::IndexOfAny(const Ref<Array<char16_t>>& chars, int32_t start) const
{
    const auto& v = Value();
    if (!chars) ThrowArgumentNull("anyOf");
    if (start < 0 || uint32_t(start) > v.size()) ThrowArgumentOutOfRange("startIndex");
    for (size_t i = size_t(start); i < v.size(); ++i)
        if (CharIn(v[i], chars)) return int32_t(i);
    return -1;
}

int32_t String::LastIndexOf(char16_t c) const
{
    size_t p = Value().rfind(c);
    return p == std::u16string::npos ? -1 : int32_t(p);
}

int32_t String::LastIndexOf(char16_t c, int32_t start) const
{
    const auto& v = Value();
    if (v.empty()) return -1;
    if (start < 0 || uint32_t(start) >= v.size()) ThrowArgumentOutOfRange("startIndex");
    size_t p = v.rfind(c, size_t(start));
    return p == std::u16string::npos ? -1 : int32_t(p);
}

int32_t String::LastIndexOf(const String& s) const
{
    const auto& v = Value();
    if (s.IsNull()) ThrowArgumentNull("value");
    if (s.Value().empty()) return v.empty() ? 0 : int32_t(v.size());
    size_t p = v.rfind(s.Value());
    return p == std::u16string::npos ? -1 : int32_t(p);
}

int32_t String::LastIndexOfAny(const Ref<Array<char16_t>>& chars) const
{
    const auto& v = Value();
    if (!chars) ThrowArgumentNull("anyOf");
    for (size_t i = v.size(); i-- > 0;)
        if (CharIn(v[i], chars)) return int32_t(i);
    return -1;
}

bool String::Contains(const String& s) const
{
    if (s.IsNull()) ThrowArgumentNull("value");
    return Value().find(s.Value()) != std::u16string::npos;
}

bool String::Contains(char16_t c) const { return Value().find(c) != std::u16string::npos; }

bool String::StartsWith(const String& s) const { return StartsWith(s, StringComparison::CurrentCulture); }

bool String::StartsWith(const String& s, StringComparison comparison) const
{
    const auto& v = Value();
    if (s.IsNull()) ThrowArgumentNull("value");
    const auto& p = s.Value();
    if (p.size() > v.size()) return false;
    auto head = std::u16string_view(v).substr(0, p.size());
    return IgnoreCase(comparison) ? EqualsIgnoreCase(head, p) : head == p;
}

bool String::StartsWith(char16_t c) const
{
    const auto& v = Value();
    return !v.empty() && v.front() == c;
}

bool String::EndsWith(const String& s) const { return EndsWith(s, StringComparison::CurrentCulture); }

bool String::EndsWith(const String& s, StringComparison comparison) const
{
    const auto& v = Value();
    if (s.IsNull()) ThrowArgumentNull("value");
    const auto& p = s.Value();
    if (p.size() > v.size()) return false;
    auto tail = std::u16string_view(v).substr(v.size() - p.size());
    return IgnoreCase(comparison) ? EqualsIgnoreCase(tail, p) : tail == p;
}

bool String::EndsWith(char16_t c) const
{
    const auto& v = Value();
    return !v.empty() && v.back() == c;
}

// ---- Split ------------------------------------------------------------------------------------------------

namespace {

// Matches at position i: returns the separator length, or 0.
template <class Match>
Ref<Array<String>> SplitImpl(const std::u16string& v, StringSplitOptions options, Match match)
{
    bool removeEmpty = (int32_t(options) & int32_t(StringSplitOptions::RemoveEmptyEntries)) != 0;
    bool trim = (int32_t(options) & int32_t(StringSplitOptions::TrimEntries)) != 0;
    detail::Vec<String> parts;
    auto emit = [&](size_t b, size_t e) {
        std::u16string_view piece = std::u16string_view(v).substr(b, e - b);
        if (trim)
        {
            size_t s = 0, t = piece.size();
            while (s < t && Char::IsWhiteSpace(piece[s])) ++s;
            while (t > s && Char::IsWhiteSpace(piece[t - 1])) --t;
            piece = piece.substr(s, t - s);
        }
        if (removeEmpty && piece.empty()) return;
        parts.push_back(String(piece));
    };
    size_t start = 0;
    for (size_t i = 0; i < v.size();)
    {
        size_t len = match(i);
        if (len > 0)
        {
            emit(start, i);
            i += len;
            start = i;
        }
        else
            ++i;
    }
    emit(start, v.size());
    return New<Array<String>>(std::move(parts));
}

}  // namespace

Ref<Array<String>> String::Split(char16_t separator, StringSplitOptions options) const
{
    const auto& v = Value();
    return SplitImpl(v, options, [&](size_t i) -> size_t { return v[i] == separator ? 1 : 0; });
}

Ref<Array<String>> String::Split(const Ref<Array<char16_t>>& separators) const
{
    return Split(separators, StringSplitOptions::None);
}

Ref<Array<String>> String::Split(const Ref<Array<char16_t>>& separators, StringSplitOptions options) const
{
    const auto& v = Value();
    if (!separators || separators->Length() == 0)
        return SplitImpl(v, options, [&](size_t i) -> size_t { return Char::IsWhiteSpace(v[i]) ? 1 : 0; });
    return SplitImpl(v, options, [&](size_t i) -> size_t { return CharIn(v[i], separators) ? 1 : 0; });
}

Ref<Array<String>> String::Split(const Ref<Array<String>>& separators, StringSplitOptions options) const
{
    const auto& v = Value();
    bool any = false;
    if (separators)
        for (const String& s : *separators)
            if (!String::IsNullOrEmpty(s)) any = true;
    if (!any) return SplitImpl(v, options, [&](size_t i) -> size_t { return Char::IsWhiteSpace(v[i]) ? 1 : 0; });
    return SplitImpl(v, options, [&](size_t i) -> size_t {
        for (const String& s : *separators)
        {
            if (String::IsNullOrEmpty(s)) continue;
            const auto& sep = s.Value();
            if (v.compare(i, sep.size(), sep) == 0) return sep.size();
        }
        return 0;
    });
}

Ref<Array<char16_t>> String::ToCharArray() const
{
    const auto& v = Value();
    auto a = New<Array<char16_t>>(int32_t(v.size()));
    if (!v.empty()) std::memcpy(a->data(), v.data(), v.size() * sizeof(char16_t));
    return a;
}

// ---- comparison -------------------------------------------------------------------------------------------

bool String::Equals(const String& other, StringComparison comparison) const
{
    if (IsNull() || other.IsNull()) return IsNull() && other.IsNull();
    if (IgnoreCase(comparison)) return EqualsIgnoreCase(Value(), other.Value());
    return Value() == other.Value();
}

int32_t String::CompareTo(const String& other) const
{
    Value();  // a null receiver throws
    return CultureCompare(*this, other);
}

int32_t String::GetHashCode() const
{
    // .NET randomises string hashes per process, so nothing may depend on the value; FNV-1a is enough.
    uint32_t h = 2166136261u;
    for (char16_t c : Value())
    {
        h = (h ^ uint32_t(c & 0xFF)) * 16777619u;
        h = (h ^ uint32_t(c >> 8)) * 16777619u;
    }
    return int32_t(h);
}

bool String::IsNullOrWhiteSpace(const String& s)
{
    if (s.IsNull()) return true;
    for (char16_t c : s.Value())
        if (!Char::IsWhiteSpace(c)) return false;
    return true;
}

int32_t String::Compare(const String& a, const String& b) { return CultureCompare(a, b); }

int32_t String::Compare(const String& a, const String& b, bool ignoreCase)
{
    return Compare(a, b, ignoreCase ? StringComparison::CurrentCultureIgnoreCase : StringComparison::CurrentCulture);
}

int32_t String::Compare(const String& a, const String& b, StringComparison comparison)
{
    if (a.IsNull() || b.IsNull()) return a.IsNull() ? (b.IsNull() ? 0 : -1) : 1;
    if (!IsCulture(comparison)) return OrdinalCompare(a.Value(), b.Value(), IgnoreCase(comparison));
    if (IgnoreCase(comparison)) return CultureCompare(a.ToLower(), b.ToLower());
    return CultureCompare(a, b);
}

int32_t String::Compare(const String& a, int32_t indexA, const String& b, int32_t indexB, int32_t length)
{
    return Compare(a, indexA, b, indexB, length, StringComparison::CurrentCulture);
}

int32_t String::Compare(const String& a, int32_t indexA, const String& b, int32_t indexB, int32_t length,
                        StringComparison comparison)
{
    if (a.IsNull() || b.IsNull()) return a.IsNull() ? (b.IsNull() ? 0 : -1) : 1;
    if (length < 0) ThrowArgumentOutOfRange("length");
    if (indexA < 0 || indexA > a.Length()) ThrowArgumentOutOfRange("indexA");
    if (indexB < 0 || indexB > b.Length()) ThrowArgumentOutOfRange("indexB");
    int32_t la = std::min(length, a.Length() - indexA);
    int32_t lb = std::min(length, b.Length() - indexB);
    return Compare(a.Substring(indexA, la), b.Substring(indexB, lb), comparison);
}

int32_t String::CompareOrdinal(const String& a, const String& b)
{
    if (a.IsNull() || b.IsNull()) return a.IsNull() ? (b.IsNull() ? 0 : -1) : 1;
    return OrdinalCompare(a.Value(), b.Value(), false);
}

namespace {

// Base letter of Latin-1 accented letters (À-ÿ), lowercase; 0 for non-letters.
constexpr char kLatin1Base[] = "aaaaaaaceeeeiiiidnooooo\0ouuuuyts"   // C0-DF
                               "aaaaaaaceeeeiiiidnooooo\0ouuuuyty";  // E0-FF

// ICU root collation groups: spaces < punctuation < symbols < currency < digits < letters.
struct Key
{
    uint32_t primary;
    uint32_t secondary;  // accents
    uint32_t tertiary;   // case: lowercase first
};

// Position of ASCII/Latin-1 non-alphanumerics in the root collation (DUCET): white space, punctuation,
// symbols, currency. Returns 0 for characters not listed.
uint32_t VariableOrder(char16_t c)
{
    static const char16_t kOrder[] = u"\t\n\v\f\r\u0085 \u00A0_-,;:!?.'\"()[]{}\u00A7\u00B6@*/\\&#%`^\u00A8\u00B4\u00B8\u00AF"
                                     u"\u00B0\u00A9\u00AE+\u00B1\u00F7\u00D7<=>\u00AC|\u00A6~\u00A4\u00A2$\u00A3\u00A5";
    for (uint32_t i = 0; kOrder[i] != 0; ++i)
        if (kOrder[i] == c) return i + 1;
    return 0;
}

Key CollationKey(char16_t c)
{
    char16_t lower = Char::ToLower(c);
    uint32_t tertiary = lower != c ? 1 : 0;
    if (uint32_t order = VariableOrder(c)) return {0x10000u + order, 0, 0};
    if (Char::IsWhiteSpace(c)) return {0x18000u + c, 0, tertiary};
    if (Char::IsPunctuation(c)) return {0x20000u + c, 0, tertiary};
    if (Char::IsDigit(c)) return {0x50000u + c, 0, tertiary};
    if (Char::IsLetter(c))
    {
        char16_t base = lower;
        if (lower >= 0xC0 && lower <= 0xFF && kLatin1Base[lower - 0xC0] != 0) base = char16_t(kLatin1Base[lower - 0xC0]);
        else if (lower >= 0x100 && lower < 0x180)
        {
            // Latin Extended-A: approximate with the first letter of the Unicode name's base.
            static const char kExtA[] = "aaaaaa" "cccccccc" "dddd" "eeeeeeeeee" "gggggggg" "hhhh" "iiiiiiiiii"
                                        "ii" "jj" "kkk" "llllllllll" "nnnnnnnnn" "oooooooo" "rrrrrr" "ssssssss"
                                        "tttttt" "uuuuuuuuuuuu" "ww" "yyy" "zzzzzz" "s";
            static_assert(sizeof(kExtA) == 0x81);
            size_t idx = size_t(lower - 0x100);
            if (idx < sizeof(kExtA) - 1) base = char16_t(kExtA[idx]);
        }
        return {0x60000u + base, uint32_t(lower == base ? 0 : lower), tertiary};
    }
    if (c >= 0x20A0 && c <= 0x20CF) return {0x40000u + c, 0, tertiary};
    if (c == u'$' || (c >= 0xA2 && c <= 0xA5)) return {0x40000u + c, 0, tertiary};
    if (c < 0x80 || (c >= 0xA0 && c < 0x100)) return {0x30000u + c, 0, tertiary};
    return {0x70000u + c, 0, tertiary};
}

}  // namespace

int32_t String::CultureCompare(const String& a, const String& b)
{
    if (a.IsNull() || b.IsNull()) return a.IsNull() ? (b.IsNull() ? 0 : -1) : 1;
    const auto& x = a.Value();
    const auto& y = b.Value();
    if (x == y) return 0;
    std::vector<Key> kx, ky;
    kx.reserve(x.size());
    ky.reserve(y.size());
    for (char16_t c : x) kx.push_back(CollationKey(c));
    for (char16_t c : y) ky.push_back(CollationKey(c));
    size_t n = std::min(kx.size(), ky.size());
    for (size_t i = 0; i < n; ++i)
        if (kx[i].primary != ky[i].primary) return kx[i].primary < ky[i].primary ? -1 : 1;
    if (kx.size() != ky.size()) return kx.size() < ky.size() ? -1 : 1;
    for (size_t i = 0; i < n; ++i)
        if (kx[i].secondary != ky[i].secondary) return kx[i].secondary < ky[i].secondary ? -1 : 1;
    for (size_t i = 0; i < n; ++i)
        if (kx[i].tertiary != ky[i].tertiary) return kx[i].tertiary < ky[i].tertiary ? -1 : 1;
    return Sign(OrdinalCompare(x, y, false));
}

String String::Join(const String& separator, const Ref<Array<String>>& values)
{
    if (!values) ThrowArgumentNull("value");
    std::u16string r;
    bool first = true;
    for (const String& s : *values)
    {
        if (!first && !separator.IsNull()) r += separator.Value();
        first = false;
        if (!s.IsNull()) r += s.Value();
    }
    return String(std::move(r));
}

namespace detail {
String ConcatImpl(const String* parts, size_t count)
{
    size_t total = 0;
    for (size_t i = 0; i < count; ++i)
        if (!parts[i].IsNull()) total += parts[i].Value().size();
    std::u16string r;
    r.reserve(total);
    for (size_t i = 0; i < count; ++i)
        if (!parts[i].IsNull()) r += parts[i].Value();
    return String(std::move(r));
}
}  // namespace detail

}  // namespace cs
