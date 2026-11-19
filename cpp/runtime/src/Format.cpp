// Number formatting and parsing with .NET 8 invariant-culture semantics.
#include "cs/Exceptions.h"
#include "cs/String.h"
#include "cs/Array.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace cs {

namespace {

// A decimal number: value = 0.d1 d2 ... dn * 10^scale. Zero has no digits.
struct Dec
{
    bool negative = false;
    std::string digits;
    int scale = 0;
};

void StripTrailingZeros(Dec& d)
{
    while (!d.digits.empty() && d.digits.back() == '0') d.digits.pop_back();
    if (d.digits.empty()) d.scale = 0;
}

// Parses std::to_chars scientific output ("d.ddde+XX") into a Dec.
Dec FromScientific(const char* first, const char* last, bool negative)
{
    Dec d;
    d.negative = negative;
    const char* e = static_cast<const char*>(std::memchr(first, 'e', size_t(last - first)));
    for (const char* p = first; p < e; ++p)
        if (*p != '.') d.digits.push_back(*p);
    // to_chars output isn't null-terminated, so parse the exponent within [e + 1, last).
    const char* q = e + 1;
    bool expNegative = q < last && *q == '-';
    if (q < last && (*q == '+' || *q == '-')) ++q;
    int exp = 0;
    std::from_chars(q, last, exp);
    if (expNegative) exp = -exp;
    d.scale = exp + 1;
    size_t lead = 0;
    while (lead < d.digits.size() && d.digits[lead] == '0') ++lead;
    if (lead == d.digits.size()) return Dec{negative, {}, 0};
    StripTrailingZeros(d);
    return d;
}

// Shortest round-trip digits.
Dec Shortest(double v, bool isSingle)
{
    char buf[64];
    bool neg = std::signbit(v);
    double a = std::fabs(v);
    if (a == 0) return Dec{neg, {}, 0};
    auto r = isSingle ? std::to_chars(buf, buf + sizeof buf, float(a), std::chars_format::scientific)
                      : std::to_chars(buf, buf + sizeof buf, a, std::chars_format::scientific);
    return FromScientific(buf, r.ptr, neg);
}

// `sig` significant digits, correctly rounded.
Dec Significant(double v, int sig)
{
    char buf[1100];
    bool neg = std::signbit(v);
    double a = std::fabs(v);
    if (a == 0) return Dec{neg, {}, 0};
    auto r = std::to_chars(buf, buf + sizeof buf, a, std::chars_format::scientific, sig - 1);
    return FromScientific(buf, r.ptr, neg);
}

// The exact decimal value of a double (at most 767 significant digits).
Dec Exact(double v) { return Significant(v, 770); }

Dec FromInteger(uint64_t magnitude, bool negative)
{
    Dec d;
    d.negative = negative;
    if (magnitude == 0) return d;
    d.digits = std::to_string(magnitude);
    d.scale = int(d.digits.size());
    StripTrailingZeros(d);
    return d;
}

// Keeps `pos` digits. Custom formats round half away from zero (on 15 significant digits); the standard
// F/N/E/P formats work on the exact value and round half to even, like .NET's Dragon4.
void RoundAt(Dec& d, int pos, bool halfEven = false)
{
    if (pos >= int(d.digits.size())) return;
    if (pos < 0)
    {
        d.digits.clear();
        d.scale = 0;
        return;
    }
    bool up = d.digits[size_t(pos)] >= '5';
    if (halfEven && d.digits[size_t(pos)] == '5' && pos + 1 == int(d.digits.size()))
        up = pos > 0 && ((d.digits[size_t(pos - 1)] - '0') & 1) != 0;
    d.digits.resize(size_t(pos));
    if (up)
    {
        int i = pos - 1;
        while (i >= 0 && d.digits[size_t(i)] == '9')
        {
            d.digits.pop_back();
            --i;
        }
        if (i < 0)
        {
            d.digits = "1";
            d.scale += 1;
        }
        else
            d.digits[size_t(i)] += 1;
    }
    StripTrailingZeros(d);
}

char DigitAt(const Dec& d, int i) { return i >= 0 && i < int(d.digits.size()) ? d.digits[size_t(i)] : '0'; }

std::string IntegerPart(const Dec& d, int minDigits, bool group)
{
    std::string s;
    for (int i = 0; i < d.scale; ++i) s.push_back(DigitAt(d, i));
    if (int(s.size()) < minDigits) s.insert(0, size_t(minDigits - int(s.size())), '0');
    if (group && s.size() > 3)
    {
        std::string g;
        int n = int(s.size());
        for (int i = 0; i < n; ++i)
        {
            if (i > 0 && (n - i) % 3 == 0) g.push_back(',');
            g.push_back(s[size_t(i)]);
        }
        s = std::move(g);
    }
    return s;
}

std::string FractionPart(const Dec& d, int count)
{
    std::string s;
    for (int i = 0; i < count; ++i) s.push_back(DigitAt(d, d.scale + i));
    return s;
}

std::string Exponent(int exp, int minDigits, bool plusSign, char e)
{
    std::string s(1, e);
    if (exp < 0)
        s.push_back('-'), exp = -exp;
    else if (plusSign)
        s.push_back('+');
    std::string n = std::to_string(exp);
    if (int(n.size()) < minDigits) s.append(size_t(minDigits - int(n.size())), '0');
    return s + n;
}

// .NET FormatGeneral: fixed notation unless the scale is above maxDigits or below -3. ToString() passes
// max(digit count, 17) for double and max(digit count, 9) for float (the round-trip precisions).
std::string General(const Dec& d, int maxDigits, char expChar)
{
    std::string s;
    if (d.negative) s.push_back('-');
    if (d.digits.empty())
    {
        s.push_back('0');
        return s;
    }
    int digPos = d.scale;
    bool scientific = digPos > maxDigits || digPos < -3;
    if (scientific) digPos = 1;
    int i = 0;
    if (digPos > 0)
        for (; i < digPos; ++i) s.push_back(DigitAt(d, i));
    else
        s.push_back('0');
    if (i < int(d.digits.size()) || digPos < 0)
    {
        s.push_back('.');
        for (int z = digPos; z < 0; ++z) s.push_back('0');
        for (; i < int(d.digits.size()); ++i) s.push_back(d.digits[size_t(i)]);
    }
    if (scientific) s += Exponent(d.scale - 1, 2, true, expChar);
    return s;
}

String Ascii(const std::string& s) { return String::FromLatin1(s); }

[[noreturn]] void BadFormat() { ThrowFormat("Input string was not in a correct format."); }

// Parses "X12" into the letter and precision (-1 if absent). Returns false for a custom format.
bool StandardSpec(std::u16string_view spec, char16_t& letter, int& precision)
{
    if (spec.empty()) return false;
    char16_t c = spec[0];
    if (!((c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z'))) return false;
    if (spec.size() > 3) return false;
    int p = -1;
    for (size_t i = 1; i < spec.size(); ++i)
    {
        if (spec[i] < u'0' || spec[i] > u'9') return false;
        p = (p < 0 ? 0 : p) * 10 + int(spec[i] - u'0');
    }
    letter = c;
    precision = p;
    return true;
}

// Custom numeric format ("0.00", "#,##0", "0%", ...). Supports one or two sections, quoted literals and
// literals before and after the digit placeholders.
std::string Custom(Dec d, std::u16string_view format)
{
    // Pick the section.
    std::u16string_view section = format;
    bool useNegativeSection = false;
    {
        size_t semi = std::u16string_view::npos;
        char16_t quote = 0;
        for (size_t i = 0; i < format.size(); ++i)
        {
            char16_t c = format[i];
            if (quote)
            {
                if (c == quote) quote = 0;
            }
            else if (c == u'\'' || c == u'"')
                quote = c;
            else if (c == u'\\')
                ++i;
            else if (c == u';')
            {
                semi = i;
                break;
            }
        }
        if (semi != std::u16string_view::npos)
        {
            if (d.negative && !d.digits.empty())
            {
                std::u16string_view neg = format.substr(semi + 1);
                size_t semi2 = neg.find(u';');
                if (semi2 != std::u16string_view::npos) neg = neg.substr(0, semi2);
                if (!neg.empty())
                {
                    section = neg;
                    useNegativeSection = true;
                }
                else
                    section = format.substr(0, semi);
            }
            else
                section = format.substr(0, semi);
        }
    }

    // Analyse the placeholders.
    std::string prefix, suffix;
    int intZeros = 0;     // '0' placeholders from the first '0' to the decimal point
    int fracMin = 0;      // fraction digits always shown
    int fracMax = 0;      // fraction digits at most
    bool grouping = false;
    int scaleAdjust = 0;
    bool seenPlaceholder = false, seenDecimal = false, seenFirstZero = false;
    int pendingCommas = 0;
    std::string* literal = &prefix;
    for (size_t i = 0; i < section.size(); ++i)
    {
        char16_t c = section[i];
        switch (c)
        {
        case u'0':
        case u'#':
            if (pendingCommas > 0 && !seenDecimal && seenPlaceholder) grouping = true;
            pendingCommas = 0;
            seenPlaceholder = true;
            literal = &suffix;
            suffix.clear();
            if (seenDecimal)
            {
                ++fracMax;
                if (c == u'0') fracMin = fracMax;
            }
            else if (c == u'0' || seenFirstZero)
            {
                if (c == u'0') seenFirstZero = true;
                if (seenFirstZero) ++intZeros;
            }
            break;
        case u'.':
            if (!seenDecimal)
            {
                if (pendingCommas > 0) scaleAdjust -= 3 * pendingCommas;
                pendingCommas = 0;
                seenDecimal = true;
                seenPlaceholder = true;
                literal = &suffix;
                suffix.clear();
            }
            break;
        case u',':
            if (seenPlaceholder && !seenDecimal) ++pendingCommas;
            else literal->push_back(',');
            break;
        case u'%':
            scaleAdjust += 2;
            literal->push_back('%');
            break;
        case u'\'':
        case u'"':
        {
            size_t end = section.find(c, i + 1);
            if (end == std::u16string_view::npos) end = section.size();
            for (size_t j = i + 1; j < end; ++j) literal->push_back(char(section[j]));
            i = end;
            break;
        }
        case u'\\':
            if (i + 1 < section.size()) literal->push_back(char(section[++i]));
            break;
        default:
            literal->push_back(char(c));
            break;
        }
    }
    if (pendingCommas > 0 && !seenDecimal) scaleAdjust -= 3 * pendingCommas;

    if (!d.digits.empty()) d.scale += scaleAdjust;
    RoundAt(d, d.scale + fracMax);

    std::string s;
    // Floating-point values keep their sign even when they round to zero ("-0").
    if (d.negative && !useNegativeSection) s.push_back('-');
    s += prefix;
    if (seenPlaceholder)
    {
        std::string ip = d.scale > 0 ? IntegerPart(d, intZeros, grouping) : std::string(size_t(intZeros), '0');
        if (grouping && d.scale <= 0 && intZeros > 3) ip = IntegerPart(Dec{false, "", 0}, intZeros, true);
        s += ip;
        std::string fp = FractionPart(d, fracMax);
        while (int(fp.size()) > fracMin && fp.back() == '0') fp.pop_back();
        if (!fp.empty()) s += "." + fp;
    }
    s += suffix;
    return s;
}

std::string Hex(uint64_t v, bool upper, int minDigits)
{
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    std::string s;
    do
    {
        s.insert(s.begin(), digits[v & 15]);
        v >>= 4;
    } while (v != 0);
    if (int(s.size()) < minDigits) s.insert(0, size_t(minDigits - int(s.size())), '0');
    return s;
}

String FormatInteger(uint64_t magnitude, bool negative, uint64_t raw, std::u16string_view spec)
{
    char16_t letter;
    int precision;
    if (spec.empty()) return Ascii((negative ? "-" : "") + std::to_string(magnitude));
    if (!StandardSpec(spec, letter, precision)) return Ascii(Custom(FromInteger(magnitude, negative), spec));
    Dec d = FromInteger(magnitude, negative);
    std::string sign = negative ? "-" : "";
    switch (letter)
    {
    case u'D':
    case u'd':
    {
        std::string s = std::to_string(magnitude);
        if (int(s.size()) < precision) s.insert(0, size_t(precision - int(s.size())), '0');
        return Ascii(sign + s);
    }
    case u'X':
    case u'x':
        return Ascii(Hex(raw, letter == u'X', precision));
    case u'N':
    case u'n':
    case u'F':
    case u'f':
    {
        int decimals = precision < 0 ? 2 : precision;
        bool group = letter == u'N' || letter == u'n';
        std::string s = sign + IntegerPart(d, 1, group);
        if (decimals > 0) s += "." + std::string(size_t(decimals), '0');
        return Ascii(s);
    }
    case u'G':
    case u'g':
        if (precision > 0 && int(d.digits.size()) > 0 && d.scale > precision)
        {
            RoundAt(d, precision);
            return Ascii(General(d, precision, letter == u'G' ? 'E' : 'e'));
        }
        return Ascii(sign + std::to_string(magnitude));
    case u'E':
    case u'e':
    {
        int p = precision < 0 ? 6 : precision;
        RoundAt(d, p + 1);
        std::string s = sign;
        s.push_back(DigitAt(d, 0));
        if (p > 0) s += "." + [&] { std::string f; for (int i = 1; i <= p; ++i) f.push_back(DigitAt(d, i)); return f; }();
        s += Exponent(d.digits.empty() ? 0 : d.scale - 1, 3, true, letter == u'E' ? 'E' : 'e');
        return Ascii(s);
    }
    case u'P':
    case u'p':
    {
        int decimals = precision < 0 ? 2 : precision;
        if (!d.digits.empty()) d.scale += 2;
        std::string s = sign + IntegerPart(d, 1, true);
        if (decimals > 0) s += "." + std::string(size_t(decimals), '0');
        return Ascii(s + " %");
    }
    default:
        BadFormat();
    }
}

}  // namespace

// ---- ToString of primitives --------------------------------------------------------------------------------

String ToStr(int64_t v)
{
    char buf[32];
    auto r = std::to_chars(buf, buf + sizeof buf, v);
    return String::FromLatin1(std::string_view(buf, size_t(r.ptr - buf)));
}

String ToStr(uint64_t v)
{
    char buf[32];
    auto r = std::to_chars(buf, buf + sizeof buf, v);
    return String::FromLatin1(std::string_view(buf, size_t(r.ptr - buf)));
}

namespace {
String SpecialFloat(double v)
{
    if (std::isnan(v)) return String(u"NaN");
    return String(v < 0 ? u"-Infinity" : u"Infinity");
}
}  // namespace

String ToStr(double v)
{
    if (!std::isfinite(v)) return SpecialFloat(v);
    Dec d = Shortest(v, false);
    return Ascii(General(d, std::max(int(d.digits.size()), 17), 'E'));
}

String ToStr(float v)
{
    if (!std::isfinite(v)) return SpecialFloat(v);
    Dec d = Shortest(v, true);
    return Ascii(General(d, std::max(int(d.digits.size()), 9), 'E'));
}

String ToStr(bool v) { return String(v ? u"True" : u"False"); }

String ToStr(char16_t c) { return String(&c, 1); }

String FormatNumber(int64_t v, std::u16string_view spec, int32_t bytes)
{
    uint64_t magnitude = v < 0 ? uint64_t(0) - uint64_t(v) : uint64_t(v);
    uint64_t raw = uint64_t(v);
    if (bytes < 8) raw &= (uint64_t(1) << (bytes * 8)) - 1;
    return FormatInteger(magnitude, v < 0, raw, spec);
}

String FormatNumber(uint64_t v, std::u16string_view spec, int32_t)
{
    return FormatInteger(v, false, v, spec);
}

String FormatNumber(double v, std::u16string_view spec, bool isSingle)
{
    if (!std::isfinite(v)) return SpecialFloat(v);
    char16_t letter;
    int precision;
    if (spec.empty()) return isSingle ? ToStr(float(v)) : ToStr(v);
    if (!StandardSpec(spec, letter, precision)) return Ascii(Custom(Significant(v, isSingle ? 7 : 15), spec));
    switch (letter)
    {
    case u'R':
    case u'r':
        return isSingle ? ToStr(float(v)) : ToStr(v);
    case u'G':
    case u'g':
    {
        if (precision <= 0)
        {
            Dec d = Shortest(v, isSingle);
            std::string s = General(d, std::max(int(d.digits.size()), isSingle ? 9 : 17), letter == u'G' ? 'E' : 'e');
            return Ascii(s);
        }
        Dec d = Significant(v, precision);
        return Ascii(General(d, precision, letter == u'G' ? 'E' : 'e'));
    }
    case u'F':
    case u'f':
    case u'N':
    case u'n':
    {
        int decimals = precision < 0 ? 2 : precision;
        Dec d = Exact(v);
        RoundAt(d, d.scale + decimals, true);
        std::string s = d.negative ? "-" : "";
        s += IntegerPart(d, 1, letter == u'N' || letter == u'n');
        if (decimals > 0) s += "." + FractionPart(d, decimals);
        return Ascii(s);
    }
    case u'E':
    case u'e':
    {
        int p = precision < 0 ? 6 : precision;
        Dec d = Exact(v);
        RoundAt(d, p + 1, true);
        std::string s = d.negative ? "-" : "";
        s.push_back(DigitAt(d, 0));
        if (p > 0)
        {
            s.push_back('.');
            for (int i = 1; i <= p; ++i) s.push_back(DigitAt(d, i));
        }
        s += Exponent(d.digits.empty() ? 0 : d.scale - 1, 3, true, letter == u'E' ? 'E' : 'e');
        return Ascii(s);
    }
    case u'P':
    case u'p':
    {
        int decimals = precision < 0 ? 2 : precision;
        Dec d = Exact(v);
        if (!d.digits.empty()) d.scale += 2;
        RoundAt(d, d.scale + decimals, true);
        std::string s = d.negative ? "-" : "";
        s += IntegerPart(d, 1, true);
        if (decimals > 0) s += "." + FractionPart(d, decimals);
        return Ascii(s + " %");
    }
    default:
        BadFormat();
    }
}

// ---- string.Format ----------------------------------------------------------------------------------------

namespace detail {

FormatArg FormatArgFromObject(Object* o)
{
    if (auto* b = dynamic_cast<Box<int32_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<int64_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<uint32_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<uint64_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<int16_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<uint16_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<int8_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<uint8_t>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<float>*>(o)) return MakeFormatArg(b->Value);
    if (auto* b = dynamic_cast<Box<double>*>(o)) return MakeFormatArg(b->Value);
    FormatArg a;
    a.text = o->ToString();
    return a;
}

String FormatImpl(const String& format, const FormatArg* args, int32_t count)
{
    if (format.IsNull()) ThrowArgumentNull("format");
    const std::u16string& f = format.Value();
    std::u16string out;
    out.reserve(f.size() + 16);
    size_t i = 0, n = f.size();
    while (i < n)
    {
        char16_t c = f[i];
        if (c == u'}')
        {
            if (i + 1 < n && f[i + 1] == u'}')
            {
                out.push_back(u'}');
                i += 2;
                continue;
            }
            BadFormat();
        }
        if (c != u'{')
        {
            out.push_back(c);
            ++i;
            continue;
        }
        if (i + 1 < n && f[i + 1] == u'{')
        {
            out.push_back(u'{');
            i += 2;
            continue;
        }
        ++i;
        // index
        if (i >= n || f[i] < u'0' || f[i] > u'9') BadFormat();
        int index = 0;
        while (i < n && f[i] >= u'0' && f[i] <= u'9')
        {
            index = index * 10 + int(f[i] - u'0');
            if (index >= 1000000) BadFormat();
            ++i;
        }
        while (i < n && f[i] == u' ') ++i;
        // alignment
        int width = 0;
        bool leftAlign = false;
        if (i < n && f[i] == u',')
        {
            ++i;
            while (i < n && f[i] == u' ') ++i;
            if (i < n && f[i] == u'-') leftAlign = true, ++i;
            if (i >= n || f[i] < u'0' || f[i] > u'9') BadFormat();
            while (i < n && f[i] >= u'0' && f[i] <= u'9')
            {
                width = width * 10 + int(f[i] - u'0');
                if (width >= 1000000) BadFormat();
                ++i;
            }
            while (i < n && f[i] == u' ') ++i;
        }
        // format string
        std::u16string_view spec;
        if (i < n && f[i] == u':')
        {
            size_t start = ++i;
            while (i < n && f[i] != u'}')
            {
                if (f[i] == u'{') BadFormat();
                ++i;
            }
            spec = std::u16string_view(f).substr(start, i - start);
        }
        if (i >= n || f[i] != u'}') BadFormat();
        ++i;
        if (index >= count)
        {
            // C#'s message, plus the format string and argument count (C# has no stack trace to point at the call here).
            std::string msg = "Index (zero based) must be greater than or equal to zero and less than the size of the argument list. Format \"" +
                              format.ToUtf8() + "\" with " + std::to_string(count) + " argument(s).";
            ThrowFormat(msg.c_str());
        }

        const FormatArg& a = args[index];
        String text;
        switch (a.kind)
        {
        case FormatArg::Kind::Signed: text = FormatNumber(a.i, spec, a.bytes); break;
        case FormatArg::Kind::Unsigned: text = FormatNumber(a.u, spec, a.bytes); break;
        case FormatArg::Kind::Double: text = FormatNumber(a.d, spec, false); break;
        case FormatArg::Kind::Single: text = FormatNumber(a.d, spec, true); break;
        case FormatArg::Kind::Text: text = a.text; break;
        }
        std::u16string_view t = text.IsNull() ? std::u16string_view() : std::u16string_view(text.Value());
        size_t pad = size_t(width) > t.size() ? size_t(width) - t.size() : 0;
        if (!leftAlign) out.append(pad, u' ');
        out += t;
        if (leftAlign) out.append(pad, u' ');
    }
    return String(std::move(out));
}

}  // namespace detail

// ---- parsing ----------------------------------------------------------------------------------------------

namespace {

std::u16string_view TrimNumber(const String& s)
{
    std::u16string_view v = s.Value();
    size_t b = 0, e = v.size();
    while (b < e && Char::IsWhiteSpace(v[b])) ++b;
    while (e > b && (Char::IsWhiteSpace(v[e - 1]) || v[e - 1] == u'\0')) --e;
    return v.substr(b, e - b);
}

enum class ParseResult { Ok, Format, Overflow };

ParseResult ParseInteger(const String& s, bool& negative, uint64_t& magnitude)
{
    std::u16string_view v = TrimNumber(s);
    negative = false;
    magnitude = 0;
    size_t i = 0;
    if (i < v.size() && (v[i] == u'-' || v[i] == u'+')) negative = v[i++] == u'-';
    if (i >= v.size()) return ParseResult::Format;
    bool overflow = false;
    for (; i < v.size(); ++i)
    {
        char16_t c = v[i];
        if (c < u'0' || c > u'9') return ParseResult::Format;
        uint64_t digit = uint64_t(c - u'0');
        if (magnitude > (UINT64_MAX - digit) / 10) overflow = true;
        magnitude = magnitude * 10 + digit;
    }
    return overflow ? ParseResult::Overflow : ParseResult::Ok;
}

template <class T>
ParseResult ParseIntegral(const String& s, T& result)
{
    result = 0;
    if (s.IsNull()) return ParseResult::Format;
    bool negative;
    uint64_t m;
    ParseResult r = ParseInteger(s, negative, m);
    if (r != ParseResult::Ok) return r;
    if constexpr (std::is_signed_v<T>)
    {
        uint64_t limit = negative ? uint64_t(std::numeric_limits<T>::max()) + 1 : uint64_t(std::numeric_limits<T>::max());
        if (m > limit) return ParseResult::Overflow;
        result = negative ? T(0 - m) : T(m);
    }
    else
    {
        if (negative && m != 0) return ParseResult::Overflow;
        if (m > uint64_t(std::numeric_limits<T>::max())) return ParseResult::Overflow;
        result = T(m);
    }
    return ParseResult::Ok;
}

bool EqualsAsciiIgnoreCase(std::u16string_view a, const char* b)
{
    size_t n = std::strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i)
        if (Char::ToLower(a[i]) != char16_t(b[i])) return false;
    return true;
}

// NumberStyles.Float | NumberStyles.AllowThousands. Overflow gives infinity, as in .NET Core 3.0+.
template <class F>
bool ParseFloating(const String& s, F& result)
{
    result = 0;
    if (s.IsNull()) return false;
    std::u16string_view v = TrimNumber(s);
    bool negative = false;
    size_t i = 0;
    if (i < v.size() && (v[i] == u'-' || v[i] == u'+')) negative = v[i++] == u'-';
    std::u16string_view rest = v.substr(i);
    if (EqualsAsciiIgnoreCase(rest, "infinity") || rest == u"∞")
    {
        result = negative ? -std::numeric_limits<F>::infinity() : std::numeric_limits<F>::infinity();
        return true;
    }
    if (EqualsAsciiIgnoreCase(rest, "nan") && i == 0)
    {
        result = std::numeric_limits<F>::quiet_NaN();
        return true;
    }
    std::string text;
    bool digits = false, dot = false;
    for (; i < v.size(); ++i)
    {
        char16_t c = v[i];
        if (c >= u'0' && c <= u'9')
            text.push_back(char(c)), digits = true;
        else if (c == u',' && !dot && digits)
            continue;
        else if (c == u'.' && !dot)
            text.push_back('.'), dot = true;
        else
            break;
    }
    if (!digits) return false;
    if (i < v.size() && (v[i] == u'e' || v[i] == u'E'))
    {
        size_t j = i + 1;
        std::string exp = "e";
        if (j < v.size() && (v[j] == u'+' || v[j] == u'-')) exp.push_back(char(v[j++]));
        bool expDigits = false;
        while (j < v.size() && v[j] >= u'0' && v[j] <= u'9') exp.push_back(char(v[j++])), expDigits = true;
        if (!expDigits) return false;
        text += exp;
        i = j;
    }
    if (i != v.size()) return false;
    F value{};
    auto r = std::from_chars(text.data(), text.data() + text.size(), value);
    if (r.ec == std::errc::result_out_of_range)
    {
        double d = std::strtod(text.c_str(), nullptr);  // gives HUGE_VAL or 0 with the right sign
        value = std::isinf(d) || std::fabs(d) > double(std::numeric_limits<F>::max()) ? std::numeric_limits<F>::infinity() : F(0);
    }
    else if (r.ec != std::errc() || r.ptr != text.data() + text.size())
        return false;
    result = negative ? -value : value;
    return true;
}

[[noreturn]] void ThrowParseFormat(const String& s)
{
    Throw(New<FormatException>(Concat(String(u"The input string '"), s, String(u"' was not in a correct format."))));
}

template <class T>
[[noreturn]] void ThrowParseOverflow()
{
    const char16_t* name = u"Int32";
    if constexpr (std::is_same_v<T, uint32_t>) name = u"UInt32";
    if constexpr (std::is_same_v<T, int64_t>) name = u"Int64";
    if constexpr (std::is_same_v<T, uint64_t>) name = u"UInt64";
    if constexpr (std::is_same_v<T, int16_t>) name = u"Int16";
    if constexpr (std::is_same_v<T, uint16_t>) name = u"UInt16";
    if constexpr (std::is_same_v<T, uint8_t>) name = u"Byte";
    if constexpr (std::is_same_v<T, int8_t>) name = u"SByte";
    Throw(New<OverflowException>(Concat(String(u"Value was either too large or too small for an "), String(name), String(u"."))));
}

}  // namespace

bool TryParseInt64(const String& s, int64_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParseUInt64(const String& s, uint64_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParseDouble(const String& s, double& result) { return ParseFloating(s, result); }

bool TryParseBool(const String& s, bool& result)
{
    result = false;
    if (s.IsNull()) return false;
    std::u16string_view v = TrimNumber(s);
    if (EqualsAsciiIgnoreCase(v, "true")) return result = true, true;
    if (EqualsAsciiIgnoreCase(v, "false")) return true;
    return false;
}

bool TryParse(const String& s, int32_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParse(const String& s, uint32_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParse(const String& s, int64_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParse(const String& s, uint64_t& result) { return ParseIntegral(s, result) == ParseResult::Ok; }
bool TryParse(const String& s, double& result) { return ParseFloating(s, result); }
bool TryParse(const String& s, float& result) { return ParseFloating(s, result); }
bool TryParse(const String& s, bool& result) { return TryParseBool(s, result); }

template <class T>
T Parse(const String& s)
{
    if (s.IsNull()) ThrowArgumentNull("s");
    T result{};
    if constexpr (std::is_same_v<T, bool>)
    {
        if (!TryParseBool(s, result))
            Throw(New<FormatException>(Concat(String(u"String '"), s, String(u"' was not recognized as a valid Boolean."))));
    }
    else if constexpr (std::is_floating_point_v<T>)
    {
        if (!ParseFloating(s, result)) ThrowParseFormat(s);
    }
    else
    {
        ParseResult r = ParseIntegral(s, result);
        if (r == ParseResult::Format) ThrowParseFormat(s);
        if (r == ParseResult::Overflow) ThrowParseOverflow<T>();
    }
    return result;
}

template int8_t Parse<int8_t>(const String&);
template uint8_t Parse<uint8_t>(const String&);
template int16_t Parse<int16_t>(const String&);
template uint16_t Parse<uint16_t>(const String&);
template int32_t Parse<int32_t>(const String&);
template uint32_t Parse<uint32_t>(const String&);
template int64_t Parse<int64_t>(const String&);
template uint64_t Parse<uint64_t>(const String&);
template float Parse<float>(const String&);
template double Parse<double>(const String&);
template bool Parse<bool>(const String&);

namespace detail {
String FormatParams(const String& format, Array<Ref<Object>>* args)
{
    if (args == nullptr) ThrowArgumentNull("args");
    std::vector<FormatArg> list;
    list.reserve(size_t(args->Length()));
    for (int32_t i = 0; i < args->Length(); i++) list.push_back(MakeFormatArg((*args)[i]));
    return FormatImpl(format, list.data(), int32_t(list.size()));
}
}  // namespace detail

}  // namespace cs
