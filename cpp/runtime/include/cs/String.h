// C# string: immutable, nullable, UTF-16. Also char helpers, ToString of primitives, string.Format and
// number parsing.
//
// Behaviour follows .NET 8 with the invariant culture, which is what the desktop C# build is checked against.
// Culture-sensitive comparisons (string.Compare, CompareTo, the default string comparer) use CultureCompare, an
// approximation of ICU root ordering for the Latin text the game sorts. Culture-sensitive searches (IndexOf,
// StartsWith, EndsWith without a StringComparison) are ordinal, which matches ICU for the game's text.
#pragma once

#include "Core.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

namespace cs {

template <class T> class Array;

enum class StringComparison : int32_t
{
    CurrentCulture = 0,
    CurrentCultureIgnoreCase = 1,
    InvariantCulture = 2,
    InvariantCultureIgnoreCase = 3,
    Ordinal = 4,
    OrdinalIgnoreCase = 5,
};

enum class StringSplitOptions : int32_t
{
    None = 0,
    RemoveEmptyEntries = 1,
    TrimEntries = 2,
};

// The heap object behind a non-null String.
class StringObject final : public virtual Object
{
public:
    explicit StringObject(std::u16string s) : value(std::move(s)) {}
    String ToString() override;
    bool Equals(const Ref<Object>& other) override;
    int32_t GetHashCode() override;

    const std::u16string value;
};

class String
{
public:
    String() noexcept = default;
    String(std::nullptr_t) noexcept {}
    String(const char16_t* s);
    String(std::u16string s);
    String(std::u16string_view s);
    String(const char16_t* s, size_t length);
    explicit String(Ref<StringObject> o) noexcept : obj_(std::move(o)) {}
    // `new string(c, count)`
    String(char16_t c, int32_t count);

    static String FromUtf8(std::string_view utf8);
    // ASCII/Latin-1 text from C++ sources (each byte is one char).
    static String FromLatin1(std::string_view text);
    std::string ToUtf8() const;

    static const String Empty;

    bool IsNull() const noexcept { return !obj_; }
    const std::u16string& Value() const;  // throws NullReferenceException when null
    std::u16string_view View() const { return Value(); }
    const Ref<StringObject>& Obj() const noexcept { return obj_; }
    operator Ref<cs::Object>() const noexcept { return obj_; }

    int32_t Length() const { return static_cast<int32_t>(Value().size()); }
    char16_t operator[](int32_t index) const;

    String Substring(int32_t start) const;
    String Substring(int32_t start, int32_t length) const;
    String Remove(int32_t start) const;
    String Remove(int32_t start, int32_t count) const;
    String Insert(int32_t start, const String& value) const;
    String Replace(char16_t oldChar, char16_t newChar) const;
    String Replace(const String& oldValue, const String& newValue) const;
    String ToUpper() const;
    String ToLower() const;
    String ToUpperInvariant() const { return ToUpper(); }
    String ToLowerInvariant() const { return ToLower(); }
    String Trim() const;
    String TrimStart() const;
    String TrimEnd() const;
    String Trim(char16_t c) const;
    String TrimStart(char16_t c) const;
    String TrimEnd(char16_t c) const;
    String Trim(const Ref<Array<char16_t>>& chars) const;
    String TrimStart(const Ref<Array<char16_t>>& chars) const;
    String TrimEnd(const Ref<Array<char16_t>>& chars) const;
    String PadLeft(int32_t totalWidth, char16_t pad = u' ') const;
    String PadRight(int32_t totalWidth, char16_t pad = u' ') const;

    int32_t IndexOf(char16_t c) const;
    int32_t IndexOf(char16_t c, int32_t start) const;
    int32_t IndexOf(char16_t c, int32_t start, int32_t count) const;
    int32_t IndexOf(const String& s) const;
    int32_t IndexOf(const String& s, int32_t start) const;
    int32_t IndexOf(const String& s, StringComparison comparison) const;
    int32_t IndexOf(const String& s, int32_t start, StringComparison comparison) const;
    int32_t IndexOfAny(const Ref<Array<char16_t>>& chars) const;
    int32_t IndexOfAny(const Ref<Array<char16_t>>& chars, int32_t start) const;
    int32_t LastIndexOf(char16_t c) const;
    int32_t LastIndexOf(char16_t c, int32_t start) const;
    int32_t LastIndexOf(const String& s) const;
    int32_t LastIndexOfAny(const Ref<Array<char16_t>>& chars) const;

    bool Contains(const String& s) const;
    bool Contains(char16_t c) const;
    bool StartsWith(const String& s) const;
    bool StartsWith(const String& s, StringComparison comparison) const;
    bool StartsWith(char16_t c) const;
    bool EndsWith(const String& s) const;
    bool EndsWith(const String& s, StringComparison comparison) const;
    bool EndsWith(char16_t c) const;

    Ref<Array<String>> Split(char16_t separator, StringSplitOptions options = StringSplitOptions::None) const;
    Ref<Array<String>> Split(const Ref<Array<char16_t>>& separators) const;
    Ref<Array<String>> Split(const Ref<Array<char16_t>>& separators, StringSplitOptions options) const;
    Ref<Array<String>> Split(const Ref<Array<String>>& separators, StringSplitOptions options) const;
    Ref<Array<char16_t>> ToCharArray() const;

    bool Equals(const String& other) const { return *this == other; }
    bool Equals(const String& other, StringComparison comparison) const;
    int32_t CompareTo(const String& other) const;
    int32_t GetHashCode() const;
    String ToString() const { return *this; }
    String Clone() const { return *this; }

    // Static members of System.String.
    static bool IsNullOrEmpty(const String& s) { return s.IsNull() || s.Value().empty(); }
    static bool IsNullOrWhiteSpace(const String& s);
    static int32_t Compare(const String& a, const String& b);
    static int32_t Compare(const String& a, const String& b, bool ignoreCase);
    static int32_t Compare(const String& a, const String& b, StringComparison comparison);
    static int32_t Compare(const String& a, int32_t indexA, const String& b, int32_t indexB, int32_t length);
    static int32_t Compare(const String& a, int32_t indexA, const String& b, int32_t indexB, int32_t length,
                           StringComparison comparison);
    static int32_t CompareOrdinal(const String& a, const String& b);
    // Culture-aware ordering used by the default string comparer (List<string>.Sort()).
    static int32_t CultureCompare(const String& a, const String& b);
    static bool Equals(const String& a, const String& b) { return a == b; }
    static bool Equals(const String& a, const String& b, StringComparison comparison) { return a.Equals(b, comparison); }
    static String Join(const String& separator, const Ref<Array<String>>& values);
    template <class... A>
    static String Concat(const A&... parts);
    template <class... A>
    static String Format(const String& format, const A&... args);

    friend bool operator==(const String& a, const String& b) noexcept;
    friend bool operator!=(const String& a, const String& b) noexcept { return !(a == b); }
    friend bool operator==(const String& a, std::nullptr_t) noexcept { return a.IsNull(); }
    friend bool operator!=(const String& a, std::nullptr_t) noexcept { return !a.IsNull(); }

private:
    Ref<StringObject> obj_;
};

// ---- char -------------------------------------------------------------------------------------------------

namespace Char {
bool IsWhiteSpace(char16_t c);
bool IsDigit(char16_t c);
bool IsNumber(char16_t c);
bool IsLetter(char16_t c);
bool IsLetterOrDigit(char16_t c);
bool IsUpper(char16_t c);
bool IsLower(char16_t c);
bool IsPunctuation(char16_t c);
char16_t ToUpper(char16_t c);
char16_t ToLower(char16_t c);
inline char16_t ToUpperInvariant(char16_t c) { return ToUpper(c); }
inline char16_t ToLowerInvariant(char16_t c) { return ToLower(c); }
}  // namespace Char

// ---- ToString of primitives --------------------------------------------------------------------------------

String ToStr(int64_t v);
String ToStr(uint64_t v);
inline String ToStr(int32_t v) { return ToStr(int64_t(v)); }
inline String ToStr(uint32_t v) { return ToStr(uint64_t(v)); }
inline String ToStr(int16_t v) { return ToStr(int64_t(v)); }
inline String ToStr(uint16_t v) { return ToStr(uint64_t(v)); }
inline String ToStr(int8_t v) { return ToStr(int64_t(v)); }
inline String ToStr(uint8_t v) { return ToStr(uint64_t(v)); }
String ToStr(double v);  // .NET Core 3.0+ shortest round-trip formatting
String ToStr(float v);
String ToStr(bool v);    // "True" / "False"
String ToStr(char16_t c);
inline const String& ToStr(const String& s) { return s; }
inline String ToStr(const char16_t* s) { return String(s); }

// Enum names come from tables the transpiler generates by specialising EnumInfo<E>.
template <class E>
struct EnumInfo
{
    static constexpr bool hasNames = false;
};

template <class E, std::enable_if_t<std::is_enum_v<E>, int> = 0>
String ToStr(E e)
{
    if constexpr (EnumInfo<E>::hasNames)
        return EnumInfo<E>::Name(e);
    else
        return ToStr(static_cast<int64_t>(static_cast<std::underlying_type_t<E>>(e)));
}

// Reference types: null concatenates as "", otherwise the virtual ToString().
template <class T>
String ToStr(const Ref<T>& r)
{
    if (!r) return String::Empty;
    return static_cast<Object*>(r.get())->ToString();
}
template <class T>
String ToStr(const Ptr<T>& r)
{
    if (!r) return String::Empty;
    return static_cast<Object*>(r.get())->ToString();
}

// Value types defined by the game (structs) provide a ToString() member.
template <class T, std::enable_if_t<std::is_class_v<T> && !std::is_same_v<T, String>, int> = 0>
auto ToStr(const T& v) -> decltype(v.ToString())
{
    return v.ToString();
}

// Format-specifier variants used by string.Format and ToString("...").
// `bytes` is the size of the original integer type, which hex formatting of negative values needs.
String FormatNumber(int64_t v, std::u16string_view spec, int32_t bytes = 8);
String FormatNumber(uint64_t v, std::u16string_view spec, int32_t bytes = 8);
String FormatNumber(double v, std::u16string_view spec, bool isSingle);

// ---- string.Format ----------------------------------------------------------------------------------------

namespace detail {

struct FormatArg
{
    enum class Kind { Signed, Unsigned, Double, Single, Text } kind = Kind::Text;
    int64_t i = 0;
    uint64_t u = 0;
    double d = 0;
    int32_t bytes = 8;
    String text;
};

// A boxed number formats as the number does, so `{1:d2}` applies to a boxed int as in C#; anything else as ToString().
FormatArg FormatArgFromObject(Object* o);

template <class T>
FormatArg MakeFormatArg(const T& v)
{
    FormatArg a;
    if constexpr (IsRefLike<T>::value)
    {
        if (v.get() != nullptr) return FormatArgFromObject(static_cast<Object*>(v.get()));
    }
    if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, char16_t>)
        a.text = ToStr(v);
    else if constexpr (std::is_enum_v<T>)
        a.text = ToStr(v);
    else if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
        a.kind = FormatArg::Kind::Signed, a.i = v, a.bytes = int32_t(sizeof(T));
    else if constexpr (std::is_integral_v<T>)
        a.kind = FormatArg::Kind::Unsigned, a.u = v, a.bytes = int32_t(sizeof(T));
    else if constexpr (std::is_same_v<T, float>)
        a.kind = FormatArg::Kind::Single, a.d = v;
    else if constexpr (std::is_floating_point_v<T>)
        a.kind = FormatArg::Kind::Double, a.d = v;
    else
        a.text = ToStr(v);
    return a;
}

String FormatImpl(const String& format, const FormatArg* args, int32_t count);
// `string.Format(format, objectArray)`: C# passes an object[] as the params array itself, one argument per element.
String FormatParams(const String& format, Array<Ref<Object>>* args);
String ConcatImpl(const String* parts, size_t count);

}  // namespace detail

template <class... A>
String String::Format(const String& format, const A&... args)
{
    if constexpr (sizeof...(A) == 0)
        return detail::FormatImpl(format, nullptr, 0);
    else if constexpr (sizeof...(A) == 1 && (std::is_same_v<A, Ref<Array<Ref<Object>>>> && ...))
        return detail::FormatParams(format, (args.get(), ...));
    else
    {
        const detail::FormatArg list[] = {detail::MakeFormatArg(args)...};
        return detail::FormatImpl(format, list, int32_t(sizeof...(A)));
    }
}

// C# `a + b + ...` where at least one operand is a string.
template <class... A>
String String::Concat(const A&... parts)
{
    const String list[] = {String(ToStr(parts))...};
    return detail::ConcatImpl(list, sizeof...(A));
}

template <class... A>
String Concat(const A&... parts)
{
    return String::Concat(parts...);
}

// ---- parsing ----------------------------------------------------------------------------------------------

// int.Parse/TryParse etc. (NumberStyles.Integer / Float|AllowThousands, invariant culture).
bool TryParseInt64(const String& s, int64_t& result);
bool TryParseUInt64(const String& s, uint64_t& result);
bool TryParseDouble(const String& s, double& result);
bool TryParseBool(const String& s, bool& result);

bool TryParse(const String& s, int32_t& result);
bool TryParse(const String& s, uint32_t& result);
bool TryParse(const String& s, int64_t& result);
bool TryParse(const String& s, uint64_t& result);
bool TryParse(const String& s, double& result);
bool TryParse(const String& s, float& result);
bool TryParse(const String& s, bool& result);

// Throws FormatException / OverflowException / ArgumentNullException as .NET does.
template <class T>
T Parse(const String& s);

// ---- Box<T> members declared in Core.h -----------------------------------------------------------------------

template <class T>
String Box<T>::ToString()
{
    if constexpr (requires(T& v) { v.ToString(); })
        return Value.ToString();
    else if constexpr (requires(const T& v) { ToStr(v); })
        return ToStr(Value);
    else
        return Object::ToString();
}

template <class T>
bool Box<T>::Equals(const Ref<Object>& other)
{
    auto* b = dynamic_cast<Box<T>*>(other.get());
    if (b == nullptr) return false;
    if constexpr (requires(const T& x, const T& y) { x == y; })
        return Value == b->Value;
    else
        return b == this;
}

template <class T>
int32_t Box<T>::GetHashCode()
{
    if constexpr (requires(T& v) { v.GetHashCode(); })
        return Value.GetHashCode();
    else if constexpr (requires(const T& v) { std::hash<T>{}(v); })
        return static_cast<int32_t>(std::hash<T>{}(Value));
    else
        return Object::GetHashCode();
}

}  // namespace cs

template <>
struct std::hash<cs::String>
{
    size_t operator()(const cs::String& s) const noexcept { return s.IsNull() ? 0 : std::hash<std::u16string>()(s.Value()); }
};
