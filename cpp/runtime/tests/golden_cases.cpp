// C++ copy of tools/runtime-golden/Program.cs. Each block matches the C# block of the same name; the output
// must be byte-identical to golden.inc. C# evaluates `a + b + c` left to right, so expressions with side
// effects (readers, TryParse) are pulled into locals here to keep that order.
#include "test.h"

#include "cs/Array.h"
#include "cs/BitConverter.h"
#include "cs/Collections.h"
#include "cs/DateTime.h"
#include "cs/Dictionary.h"
#include "cs/IO.h"
#include "cs/List.h"
#include "cs/Math.h"
#include "cs/Text.h"

#include <cmath>
#include <limits>

namespace bjtest {

const char* const kGoldenLines[] = {
#include "golden.inc"
};
const size_t kGoldenLineCount = sizeof(kGoldenLines) / sizeof(kGoldenLines[0]);

namespace {

using namespace cs;

std::string out;

void L(const String& key, const String& value)
{
    out += key.ToUtf8();
    out += ": ";
    out += value.ToUtf8();
    out += '\n';
}

template <class... A>
String S(const A&... parts)
{
    return Concat(parts...);
}

template <class C>
String J(const C& items)
{
    std::u16string s;
    bool first = true;
    for (auto&& v : items)
    {
        if (!first) s += u',';
        first = false;
        s += ToStr(v).Value();
    }
    return String(s);
}

String Hex(const Ref<Array<uint8_t>>& bytes)
{
    static const char16_t digits[] = u"0123456789ABCDEF";
    std::u16string s;
    for (uint8_t b : bytes)
    {
        s += digits[b >> 4];
        s += digits[b & 15];
    }
    return String(s);
}

String Esc(const String& s) { return s.Replace(u"\r", u"\\r").Replace(u"\n", u"\\n"); }

uint32_t lcg = 12345;
int32_t NextLcg(int32_t mod)
{
    lcg = lcg * 1103515245u + 12345u;
    return int32_t((lcg >> 16) % uint32_t(mod));
}

int32_t CompareInt(int32_t a, int32_t b) { return a < b ? -1 : (a > b ? 1 : 0); }
char16_t SignChar(int32_t c) { return c < 0 ? u'<' : (c > 0 ? u'>' : u'='); }

class Item final : public virtual Object
{
public:
    Item(int32_t key, int32_t id) : Key(key), Id(id) {}
    int32_t Key, Id;
};

template <class T>
using Cmp = Comparison<T>;

void Dictionaries()
{
    {
        auto d = New<Dictionary<int32_t, int32_t>>();
        for (int32_t i = 0; i < 20; i++) d->Add(i, i * 10);
        d->Remove(3); d->Remove(7); d->Remove(11); d->Remove(5);
        for (int32_t i = 100; i < 105; i++) d->Add(i, i);
        d->Set(7, 70);
        d->Set(100, 1000);
        d->Remove(0);
        d->Add(200, 2);
        L(u"dict.int.keys", J(d->Keys()));
        L(u"dict.int.values", J(d->Values()));
        auto pairs = New<List<String>>();
        for (auto p : *d) pairs->Add(S(p.Key, u"=", p.Value));
        L(u"dict.int.pairs", J(pairs));
        bool a = d->TryAdd(7, 1);
        bool b = d->TryAdd(8, 1);
        L(u"dict.int.tryadd", S(a, u",", b));
        L(u"dict.int.count", ToStr(d->Count()));
        d->Clear();
        for (int32_t i = 50; i > 40; i--) d->Add(i, i);
        d->Remove(45);
        d->Add(1, 1);
        L(u"dict.int.afterclear", J(d->Keys()));
    }
    {
        auto d = New<Dictionary<String, int32_t>>();
        auto words = MakeArray<String>({u"red", u"green", u"blue", u"cyan", u"magenta", u"yellow", u"black", u"white",
                                        u"orange", u"purple"});
        for (int32_t i = 0; i < words->Length(); i++) d->Set((*words)[i], i);
        d->Remove(u"blue"); d->Remove(u"black");
        d->Set(u"pink", 10); d->Set(u"blue", 11);
        d->Remove(u"red");
        d->Set(u"gray", 12);
        L(u"dict.str.keys", J(d->Keys()));
        L(u"dict.str.values", J(d->Values()));
        L(u"dict.str.contains", S(d->ContainsKey(u"blue"), u",", d->ContainsKey(u"red"), u",", d->ContainsValue(12)));
    }
    {
        auto d = New<Dictionary<int32_t, int32_t>>();
        for (int32_t i = 0; i < 1000; i++) d->Set(i * 7919 % 1009, i);
        auto keys = New<List<int32_t>>();
        for (auto k : d->Keys()) keys->Add(k);
        for (auto k : keys)
            if (k % 3 == 0) d->Remove(k);
        for (int32_t i = 0; i < 300; i++) d->Set(2000 + i, i);
        int64_t h = 0;
        for (auto p : *d) h = WrapAdd(WrapAdd(WrapMul(h, int64_t(31)), int64_t(p.Key * 7)), int64_t(p.Value));
        L(u"dict.big", S(d->Count(), u",", h));
        auto first = New<List<int32_t>>();
        for (auto k : d->Keys())
        {
            if (first->Count() == 20) break;
            first->Add(k);
        }
        L(u"dict.big.first", J(first));
    }
    {
        auto hs = New<HashSet<int32_t>>();
        for (int32_t i = 0; i < 30; i++) hs->Add(i * 13 % 31);
        hs->Remove(5); hs->Remove(18);
        hs->Add(100); hs->Add(5);
        String joined = J(hs);
        bool contains = hs->Contains(18);
        bool added = hs->Add(100);
        L(u"hashset", S(joined, u" ", contains, u" ", added));
    }
}

void Sorting()
{
    auto byKey = Cmp<Ref<Item>>::FromLambda([](const Ref<Item>& a, const Ref<Item>& b) { return CompareInt(a->Key, b->Key); });
    for (int32_t n : {5, 16, 17, 100, 1000})
    {
        auto items = New<List<Ref<Item>>>();
        for (int32_t i = 0; i < n; i++) items->Add(New<Item>(i * 7 % 5, i));
        items->Sort(byKey);
        auto ids = New<List<int32_t>>();
        for (auto& it : items) ids->Add(it->Id);
        L(S(u"sort.periodic.", n), J(ids));

        items->Clear();
        for (int32_t i = 0; i < n; i++) items->Add(New<Item>(NextLcg(10), i));
        items->Sort(byKey);
        ids->Clear();
        for (auto& it : items) ids->Add(it->Id);
        L(S(u"sort.random.", n), J(ids));
    }
    {
        auto arr = New<Array<int32_t>>(200);
        for (int32_t i = 0; i < arr->Length(); i++) (*arr)[i] = NextLcg(1000) - 500;
        Array<int32_t>::Sort(arr);
        L(u"sort.array", J(arr));
        const float nan = std::numeric_limits<float>::quiet_NaN();
        auto fl = New<List<float>>(std::initializer_list<float>{3.f, -0.f, nan, 1.f, 0.f, -2.5f, nan, 0.f, -0.f, 7.f});
        fl->Sort();
        L(u"sort.floats", J(fl));
        auto desc = New<List<int32_t>>(std::initializer_list<int32_t>{5, 3, 9, 1, 7, 3});
        desc->Sort(Cmp<int32_t>::FromLambda([](int32_t a, int32_t b) { return CompareInt(b, a); }));
        L(u"sort.desc", J(desc));
    }
}

void StringComparison_()
{
    auto cmp = MakeArray<String>({u"a", u"B", u"b", u"A", u"ab", u"a-b", u"a b", u"_a", u"1", u"10", u"9", u"é", u"e",
                                  u"f", u"E", u"Ä", u"aa", u"AA", u"co-op", u"coop", u"", u"Zebra", u"zebra",
                                  u"résumé", u"resume", u"Resume", u"a.b", u"a'b", u"$5", u"+1"});
    for (auto& a : cmp)
    {
        auto row = New<StringBuilder>();
        for (auto& b : cmp) row->Append(SignChar(Math::Sign(String::Compare(a, b))));
        L(S(u"compare[", a, u"]"), row->ToString());
    }
    auto sorted = New<List<String>>(cmp);
    sorted->Sort();
    L(u"compare.sorted", String::Join(u"|", sorted->ToArray()));
    auto ord = New<StringBuilder>();
    auto ic = New<StringBuilder>();
    for (int32_t i = 0; i + 1 < cmp->Length(); i++)
    {
        ord->Append(SignChar(Math::Sign(String::CompareOrdinal((*cmp)[i], (*cmp)[i + 1]))));
        ic->Append(SignChar(Math::Sign(String::Compare((*cmp)[i], (*cmp)[i + 1], StringComparison::OrdinalIgnoreCase))));
    }
    L(u"compare.ordinal", ord->ToString());
    L(u"compare.ordinalignorecase", ic->ToString());
}

void Randoms()
{
    for (int32_t seed : {0, 1, 42, -5, 12345, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max()})
    {
        auto r = New<Random>(seed);
        auto parts = New<List<String>>();
        for (int32_t i = 0; i < 8; i++) parts->Add(ToStr(r->Next()));
        for (int32_t i = 0; i < 8; i++) parts->Add(ToStr(r->Next(100)));
        for (int32_t i = 0; i < 8; i++) parts->Add(ToStr(r->Next(-50, 50)));
        for (int32_t i = 0; i < 4; i++) parts->Add(ToStr(r->NextDouble()));
        for (int32_t i = 0; i < 4; i++)
            parts->Add(ToStr(r->Next(std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max())));
        auto bytes = New<Array<uint8_t>>(6);
        r->NextBytes(bytes);
        parts->Add(Hex(bytes));
        L(S(u"random.", seed), J(parts));
    }
}

void NumberToString()
{
    const double dnan = std::numeric_limits<double>::quiet_NaN();
    const double dinf = std::numeric_limits<double>::infinity();
    const double ds[] = {0, -0.0, 1, -1, 0.1, 1.0 / 3, 2.0 / 3, 1e15, 1e14, 123456789012345680.0, 1234567890123456.0, 1e16,
                         1e-4, 1e-5, 0.0001234, 1.7976931348623157E+308, std::numeric_limits<double>::denorm_min(), dnan,
                         dinf, -dinf, 100, 12345.678, 3.14159265358979, 0.1 + 0.2,
                         1e21, 1e-7, 123.456e-10, 4.35, 2.5, -1234.5, 9007199254740993.0, 1e100, 5e-324, 0.001, 1000000};
    for (int32_t i = 0; i < int32_t(std::size(ds)); i++) L(S(u"double.", i), ToStr(ds[i]));
    const float fs[] = {0.f, -0.f, 0.1f, 1.f / 3, 16777216.f, 16777217.f, 1e7f, 1e6f, 123456789.f,
                        std::numeric_limits<float>::max(), std::numeric_limits<float>::denorm_min(), 1e-5f, 0.0001f, 2.5f,
                        1234567.f, 12345678.f, 3.14159265f, 0.3f, 100.5f, std::numeric_limits<float>::quiet_NaN(),
                        -std::numeric_limits<float>::infinity(), 1.1f, 0.7f};
    for (int32_t i = 0; i < int32_t(std::size(fs)); i++) L(S(u"float.", i), ToStr(fs[i]));
    L(u"int.tostring", S(std::numeric_limits<int32_t>::min(), u",", std::numeric_limits<int32_t>::max(), u",",
                         std::numeric_limits<int64_t>::min(), u",", std::numeric_limits<uint64_t>::max(), u",", -5, u",",
                         true, u",", false, u",", u'q'));
    L(u"int.formats", S(FormatNumber(int64_t(255), u"x", 4), u",", FormatNumber(int64_t(255), u"X4", 4), u",",
                        FormatNumber(int64_t(42), u"D4", 4), u",", FormatNumber(int64_t(-1), u"x", 4), u",",
                        FormatNumber(int64_t(1234567), u"N0", 4), u",", FormatNumber(int64_t(7), u"00", 4)));
}

template <class... A>
void F(const char16_t* fmt, const A&... args)
{
    L(S(u"fmt[", fmt, u"]"), String::Format(fmt, args...));
}

void Formatting()
{
    const String ab = u"ab", abcdef = u"abcdef", x = u"x", s = u"s";
    F(u"{0:d2}", 5); F(u"{0:d2}", 123); F(u"{0:d}", -42); F(u"{0:D5}", -42); F(u"{0:x}", 255); F(u"{0:x}", -1);
    F(u"{0:X8}", 48879); F(u"{0:x}", int64_t(-1)); F(u"{0:x}", uint8_t(200)); F(u"{0:x}", int16_t(-2));
    F(u"{0}:{1:d2}", 3, 7); F(u"[{0,5}|{1,-5}|{2,3}]", 42, ab, abcdef); F(u"{{literal}} {0}", 1);
    F(u"{0:0}", 2.5); F(u"{0:0}", 3.5); F(u"{0:0}", -0.4); F(u"{0:0}", 0.49999999999999994); F(u"{0:0}", 1.5);
    F(u"{0:0.00}", 1234.5678); F(u"{0:0.00}", 0.125); F(u"{0:#,##0}", 1234567); F(u"{0:#,##0.00}", 1234567.891); F(u"{0:#,##0}", 12);
    F(u"{0:N2}", 1234.5678); F(u"{0:N0}", 1234.5); F(u"{0:N}", -1234567.125);
    F(u"{0:F2}", 0.125); F(u"{0:F0}", 2.5); F(u"{0:F0}", 0.5); F(u"{0:F0}", 1.5); F(u"{0:F2}", -0.001); F(u"{0:F3}", 1.0005);
    F(u"{0:F1}", 0.05); F(u"{0:F2}", 1.005); F(u"{0:F2}", 1e20); F(u"{0:F}", 3);
    F(u"{0:P1}", 0.1234); F(u"{0:P0}", 0.5);
    F(u"{0:E3}", 12345.678); F(u"{0:e}", 0.000123); F(u"{0:E2}", 0.0);
    F(u"{0:G3}", 12345.678); F(u"{0:G}", 0.1); F(u"{0:G5}", 0.000012345); F(u"{0:R}", 0.1);
    F(u"{0:0%}", 0.25); F(u"{0:00.##}", 3.14159); F(u"{0:#.##}", 0.5); F(u"{0:#}", 0.0); F(u"{0:0.0}", -0.04); F(u"{0:000}", 7);
    F(u"{0:0.###}", 2.0);
    F(u"{0}", true); F(u"{0}", u'x'); F(u"{0}|{1}", String(), s);
    F(u"{0}", 0.1f); F(u"{0}", 1e7f); F(u"{0:F2}", 2.675f); F(u"{0:0.0}", 0.05f);
    F(u"{0:d}", int64_t(1234567890123)); F(u"{0:N0}", 1234567); F(u"{0,8:F2}", 3.14159); F(u"{0,-8:d3}|", 5);
    F(u"{0} {1} {2} {3}", 1, 2.5, x, int64_t(-3));
    F(u"{0:0}", TimeSpan::FromMilliseconds(2500).TotalSeconds());
}

template <class T>
void ParseCase(const char16_t* kind, const String& s, const String& shown)
{
    T v{};
    bool ok = TryParse(s, v);
    L(S(u"parse.", kind, u"[", shown, u"]"), S(ok, u" ", v));
}

void Parsing()
{
    for (const char16_t* s : {u" 42 ", u"-17", u"+5", u"abc", u"2147483648", u"-2147483648", u"1,000", u"", u" 0012 ", u"1.0", u"\t7\n"})
        ParseCase<int32_t>(u"int", s, Esc(s));
    for (const char16_t* s : {u"1.5", u"1e3", u" -2.5E-3 ", u"1,234.5", u".5", u"5.", u"Infinity", u"-Infinity", u"NaN", u"1e400",
                              u"-1e400", u"1e-400", u"abc", u"0x10", u"1.7976931348623157E+308", u"4.9e-324", u"  +3.25  ",
                              u"1,2,3", u"-0"})
        ParseCase<double>(u"double", s, s);
    for (const char16_t* s : {u"16777217", u"3.4028236e38", u"0.1", u"1e-46", u"1.401298e-45", u"3.5e38"})
        ParseCase<float>(u"float", s, s);
    for (const char16_t* s : {u"9223372036854775807", u"9223372036854775808", u"-9223372036854775808"})
        ParseCase<int64_t>(u"long", s, s);
    for (const char16_t* s : {u"4294967295", u"4294967296", u"-1", u"-0"}) ParseCase<uint32_t>(u"uint", s, s);
    for (const char16_t* s : {u"True", u" false ", u"TRUE", u"yes", u"0"}) ParseCase<bool>(u"bool", s, s);
}

void Rounding()
{
    for (double x : {2.5, 3.5, -2.5, 0.5, 1.5, -0.5, 2.4999999999999996, 1e9 + 0.5, -1.5, 0.49999999999999994})
        L(S(u"round[", x, u"]"),
          S(Convert::ToInt32(x), u",", Math::Round(x), u",", Math::Round(x, Math::MidpointRounding::AwayFromZero)));
    L(u"round.digits", S(Math::Round(2.345, 2), u",", Math::Round(1.005, 2), u",", Math::Round(2.675, 2), u",",
                         Math::Round(-1.2345, 3), u",", Math::Round(1234.5678, 1), u",", Math::Round(0.125, 2)));
    L(u"convert.str", S(Convert::ToInt32(String(u"123")), u",", Convert::ToDouble(String(u"1.25")), u",",
                        Convert::ToInt32(String()), u",", Convert::ToBoolean(String(u"True"))));
}

void Casing()
{
    for (const char16_t* p : {u"Hello World 123", u"ÀÉÎõü ßÿ æÆ ×÷", u"αβγ ΑΒΓ ς ά Ώ", u"привет ПРИВЕТ ё Ё", u"ĀāĞğŁłŒœŸŉ", u"µ"})
    {
        String s = p;
        L(S(u"case[", s, u"]"), S(s.ToUpperInvariant(), u" | ", s.ToLowerInvariant()));
    }
    for (char16_t c : std::u16string_view(u" a5_-é€\u00A0ΣZ\t$+(漢²"))
    {
        char16_t flags[] = {Char::IsLetter(c) ? u'L' : u'-',      Char::IsDigit(c) ? u'D' : u'-',
                            Char::IsWhiteSpace(c) ? u'W' : u'-',  Char::IsUpper(c) ? u'U' : u'-',
                            Char::IsLower(c) ? u'l' : u'-',       Char::IsPunctuation(c) ? u'P' : u'-',
                            Char::IsLetterOrDigit(c) ? u'A' : u'-', Char::IsNumber(c) ? u'N' : u'-', 0};
        L(S(u"char[", FormatNumber(int64_t(c), u"X4", 4), u"]"), String(flags));
    }
}

void Conversions()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (double x : {1.9, -1.9, 2147483647.0, 2147483648.0, -2147483649.0, nan, 1e19, -1e19, 4294967295.0, 4294967296.0,
                     -1.0, 300.7, -1.5, 65535.9, 9.2233720368547758E+18, std::numeric_limits<double>::infinity()})
        L(S(u"conv[", x, u"]"),
          S(FloatToInt<int32_t>(x), u",", FloatToInt<int64_t>(x), u",", FloatToInt<uint32_t>(x), u",",
            FloatToInt<uint64_t>(x), u",", FloatToInt<int16_t>(x), u",", FloatToInt<uint16_t>(x), u",",
            FloatToInt<uint8_t>(x), u",", FloatToInt<int8_t>(x), u",", FloatToInt<int32_t>(float(x))));
}

void MathCases()
{
    double nan = std::numeric_limits<double>::quiet_NaN(), nz = -0.0, pz = 0.0;
    L(u"math.minmax", S(Math::Max(nan, 1.0), u",", Math::Max(1.0, nan), u",", Math::Min(nz, pz), u",", Math::Max(nz, pz), u",",
                        Math::Min(pz, nz), u",", Math::Max(pz, nz), u",", Math::Sign(-3.5), u",", Math::Abs(nz), u",",
                        Math::Clamp(5, 1, 3), u",", Math::Max(2.5f, 1.f), u",", Math::Min(-3, 4)));
    int32_t a = -7, b = 2, s = 33, big = std::numeric_limits<int32_t>::max();
    uint32_t u = 0x80000000u;
    int64_t one = 1;
    L(u"math.int", S(Div(a, b), u",", Rem(a, b), u",", Div(-a, -b), u",", Rem(7, -b), u",", Shl(1, s), u",", Shr(-8, 1), u",",
                     Shr(u, 31), u",", Shl(one, 65), u",", WrapAdd(big, 1), u",", WrapMul(big, 2), u",", Shr(-a, s)));
    L(u"math.round", S(Math::Floor(-2.5), u",", Math::Ceiling(-2.5), u",", Math::Truncate(-2.7), u",", Math::Floor(2.5), u",",
                       std::fmod(-10.5, 3.0), u",", std::fmod(10.5, -3.0)));
    L(u"math.func", S(Math::Sqrt(2), u",", Math::Pow(2, 0.5), u",", Math::Atan2(1, 1), u",", Math::Sin(1), u",", Math::Cos(1), u",",
                      Math::Exp(1), u",", Math::Log(10), u",", Math::IEEERemainder(10, 3), u",", Math::Tan(0.5), u",",
                      Math::Log10(2)));
    float f1 = 0.1f, f2 = 0.2f;
    float sum = f1 + f2;
    float times = f1 * 3;
    float third = 1.f / 3.f;
    L(u"math.float", S(sum, u",", times, u",", float(Math::Sqrt(f2)), u",", third, u",", sum == 0.3f));
}

void CollectionCases()
{
    auto st = New<Stack<int32_t>>();
    for (int32_t i = 1; i <= 5; i++) st->Push(i);
    st->Pop(); st->Pop(); st->Push(6);
    L(u"stack", S(J(st), u" peek=", st->Peek(), u" count=", st->Count(), u" arr=", J(st->ToArray())));
    auto q = New<Queue<int32_t>>();
    for (int32_t i = 1; i <= 5; i++) q->Enqueue(i);
    q->Dequeue(); q->Dequeue(); q->Enqueue(6); q->Enqueue(7);
    L(u"queue", S(J(q), u" peek=", q->Peek(), u" count=", q->Count()));
    auto ll = New<LinkedList<int32_t>>();
    ll->AddLast(1); ll->AddLast(2); ll->AddLast(3); ll->AddFirst(0);
    ll->AddAfter(ll->Find(2), 25);
    ll->AddBefore(ll->First(), -1);
    ll->Remove(3);
    ll->RemoveFirst();
    L(u"linkedlist", S(J(ll), u" first=", ll->First()->Value, u" last=", ll->Last()->Value, u" count=", ll->Count()));
    auto li = New<List<int32_t>>();
    for (int32_t i = 0; i < 10; i++) li->Add(i);
    li->Insert(3, 100);
    li->RemoveAt(0);
    int32_t removed = li->RemoveAll([](int32_t x) { return x % 3 == 0; });
    L(u"list.a", S(J(li), u" removed=", removed));
    li->Reverse();
    L(u"list.b", S(J(li), u" idx=", li->IndexOf(100), u" last=", li->LastIndexOf(2), u" missing=", li->IndexOf(42)));
    auto sortedList = New<List<int32_t>>(std::initializer_list<int32_t>{1, 3, 5, 7, 9});
    L(u"list.bsearch", S(sortedList->BinarySearch(5), u",", sortedList->BinarySearch(4), u",", sortedList->BinarySearch(10), u",",
                         sortedList->BinarySearch(0)));
    L(u"list.c", S(J(li->GetRange(1, 3)), u" find=", li->Find([](int32_t x) { return x > 5; }), u" findidx=",
                   li->FindIndex([](int32_t x) { return x > 5; }), u" contains=", li->Contains(7)));
    li->RemoveRange(0, 2);
    li->InsertRange(1, MakeArray<int32_t>({7, 7}));
    L(u"list.d", S(J(li->ToArray()), u" count=", li->Count()));
    auto arr = MakeArray<int32_t>({1, 2, 3, 4, 5, 6, 7, 8});
    Array<int32_t>::Copy(arr, 0, arr, 2, 5);
    L(u"array.copy", J(arr));
    Array<int32_t>::Reverse(arr);
    L(u"array.reverse", S(J(arr), u" idx=", Array<int32_t>::IndexOf(arr, 3)));
    Array<int32_t>::Resize(arr, 3);
    L(u"array.resize", J(arr));
    Array<int32_t>::Resize(arr, 5);
    L(u"array.grow", J(arr));
}

String P(const char16_t* s) { return String(s); }

void Strings()
{
    L(u"split.1", String::Join(u"|", P(u"a,b,,c").Split(u',')));
    L(u"split.2", String::Join(u"|", P(u"a,b,,c,").Split(u',', StringSplitOptions::RemoveEmptyEntries)));
    L(u"split.3", String::Join(u"|", P(u"  a  b\tc ").Split(Ref<Array<char16_t>>())));
    L(u"split.4", String::Join(u"|", P(u"a--b-c").Split(MakeArray<String>({u"--", u"-"}), StringSplitOptions::None)));
    L(u"split.5", String::Join(u"|", P(u" a , b ,c ").Split(u',', StringSplitOptions::TrimEntries)));
    L(u"split.6", String::Join(u"|", P(u"x;y:z").Split(MakeArray<char16_t>({u';', u':'}))));
    L(u"split.7", S(String::Join(u"|", P(u"").Split(u',')), u"#", P(u"").Split(u',')->Length()));
    L(u"trim", S(u"[", P(u"  x y \t").Trim(), u"][", P(u"xxhixx").Trim(u'x'), u"][", P(u"xxhixx").TrimStart(u'x'), u"][",
                 P(u"xxhixx").TrimEnd(u'x'), u"][", P(u"\u00A0z\u3000").Trim(), u"]"));
    L(u"pad", S(P(u"abc").PadLeft(6, u'*'), u"|", P(u"abc").PadRight(6), u"|", P(u"abcdef").PadLeft(3)));
    L(u"replace", S(P(u"hello").Replace(u"l", u"L"), u",", P(u"hello").Replace(u'l', u'x'), u",", P(u"aaa").Replace(u"aa", u"b"),
                    u",", P(u"abc").Replace(u"b", String()), u",", P(u"abc").Replace(u"z", u"y")));
    const String hello = u"hello";
    L(u"indexof", S(hello.IndexOf(P(u"l")), u",", hello.IndexOf(u'l', 3), u",", hello.LastIndexOf(u'l'), u",", hello.IndexOf(P(u"")),
                    u",", P(u"Hello").IndexOf(P(u"LL"), StringComparison::OrdinalIgnoreCase), u",", hello.IndexOf(P(u"z")), u",",
                    hello.LastIndexOf(P(u"l")), u",", P(u"a.b.c").IndexOfAny(MakeArray<char16_t>({u'.', u'c'})), u",",
                    P(u"a.b.c").LastIndexOfAny(MakeArray<char16_t>({u'.', u'a'}))));
    L(u"substr", S(hello.Substring(1, 3), u",", hello.Substring(2), u",", hello.Insert(2, u"--"), u",", hello.Remove(1, 2), u",",
                   hello.Remove(3)));
    L(u"search", S(hello.Contains(P(u"ell")), u",", hello.StartsWith(P(u"He")), u",", hello.StartsWith(P(u"he")), u",",
                   hello.EndsWith(P(u"lo")), u",", P(u"Hello").StartsWith(P(u"he"), StringComparison::OrdinalIgnoreCase), u",",
                   hello.Contains(u'z')));
    L(u"join", S(String::Join(u"+", MakeArray<String>({u"a", String(), u"c"})), u",", String::Concat(P(u"x"), 1, 2.5, true), u",",
                 String(u'=', 5)));
    L(u"misc", S(Math::Sign(P(u"abc").CompareTo(u"abd")), u",", String::Equals(u"a", u"A", StringComparison::OrdinalIgnoreCase),
                 u",", String::IsNullOrWhiteSpace(u" \t"), u",", String::IsNullOrEmpty(u""), u",", P(u"€uro").Length(), u",",
                 P(u"aé").ToCharArray()->Length(), u",", Math::Sign(String::Compare(u"abc", 1, u"xbc", 1, 2)), u",",
                 P(u"\U0001F600").Length()));
    auto sb = New<StringBuilder>();
    sb->Append(P(u"x"))->Append(5)->Append(2.5)->Append(true)->Append(u'c')->AppendLine()->AppendFormat(u"{0:d3}", 7);
    sb->Insert(0, u"<<");
    sb->Remove(1, 1);
    sb->Replace(u"x", u"X");
    sb->Append(u'-', 3);
    L(u"sb", S(Esc(sb->ToString()), u" len=", sb->Length()));
}

void BinaryIo()
{
    auto ms = New<MemoryStream>();
    auto w = New<BinaryWriter>(ms);
    w->Write(int32_t(123456789)); w->Write(-1.5f); w->Write(3.141592653589793); w->Write(P(u"héllo €")); w->Write(true);
    w->Write(std::numeric_limits<int64_t>::min());
    w->Write(int16_t(-2)); w->Write(String(u'a', 200)); w->Write(uint8_t(7)); w->Write(3.25); w->Write(0xFFFFFFFFu);
    w->Flush();
    L(u"bin.bytes", Hex(ms->ToArray()));
    ms->SetPosition(0);
    auto r = New<BinaryReader>(ms);
    auto i32 = r->ReadInt32();
    auto f = r->ReadSingle();
    auto d = r->ReadDouble();
    auto str = r->ReadString();
    auto flag = r->ReadBoolean();
    auto i64 = r->ReadInt64();
    auto i16 = r->ReadInt16();
    auto longLen = r->ReadString().Length();
    auto byte = r->ReadByte();
    auto d2 = r->ReadDouble();
    auto u32 = r->ReadUInt32();
    L(u"bin.read", S(i32, u",", f, u",", d, u",", str, u",", flag, u",", i64, u",", i16, u",", longLen, u",", byte, u",", d2, u",", u32));
    String eof = u"none";
    try
    {
        r->ReadInt32();
    }
    catch (const Ref<Exception>& e)
    {
        if (is<EndOfStreamException>(e)) eof = u"EndOfStreamException";
    }
    L(u"bin.eof", eof);
    L(u"bitconv", S(Hex(BitConverter::GetBytes(1.5)), u",", Hex(BitConverter::GetBytes(int32_t(-2))), u",",
                    BitConverter::ToInt32(MakeArray<uint8_t>({1, 2, 3, 4}), 0), u",",
                    BitConverter::ToSingle(BitConverter::GetBytes(3.25f), 0), u",", Hex(BitConverter::GetBytes(uint16_t(0xABCD)))));
    const String text = u"héllo€\U0001F600";
    L(u"utf8.bytes", S(Hex(Encoding::UTF8()->GetBytes(text)), u",", Encoding::UTF8()->GetByteCount(text), u",",
                       Hex(Encoding::Unicode()->GetBytes(u"hé"))));
    auto decoded =
        Encoding::UTF8()->GetString(MakeArray<uint8_t>({0xC3, 0x28, 0xE2, 0x82, 0xFF, 0x41, 0xED, 0xA0, 0x80, 0xF0, 0x9F, 0x98}));
    auto units = New<List<String>>();
    for (char16_t c : decoded.View()) units->Add(FormatNumber(int64_t(c), u"X4", 4));
    L(u"utf8.decode", J(units));
}

String Fields(const DateTime& t)
{
    return S(t.Ticks(), u",", t.Year(), u",", t.Month(), u",", t.Day(), u",", t.DayOfYear(), u",", int32_t(t.DayOfWeekValue()), u",",
             t.Hour(), u",", t.Minute(), u",", t.Second(), u",", t.Millisecond());
}

void DateTimes()
{
    DateTime dt(2024, 2, 29, 13, 45, 10);
    L(u"dt.a", Fields(dt));
    L(u"dt.b", Fields(dt.AddDays(1.5)));
    L(u"dt.c", S(Fields(DateTime(1, 1, 1)), u" | ", Fields(DateTime(9999, 12, 31)), u" | ", Fields(DateTime(2000, 12, 31)), u" | ",
                 Fields(DateTime(1900, 3, 1))));
    L(u"dt.dim", S(DateTime::DaysInMonth(1900, 2), u",", DateTime::DaysInMonth(2000, 2), u",", DateTime::DaysInMonth(2023, 4), u",",
                   DateTime::IsLeapYear(2100)));
    DateTime u(DateTime(2020, 6, 15, 12, 0, 0).Ticks(), DateTimeKind::Utc);
    L(u"dt.filetime", S(u.ToFileTimeUtc(), u",", DateTime::FromFileTimeUtc(132367392000000000).Ticks(), u",",
                        Fields(DateTime::FromFileTimeUtc(132367392000000000))));
    DateTime later = dt.AddSeconds(3725.5);
    TimeSpan span = later - dt;
    L(u"ts.a", S(span.Ticks(), u",", span.TotalHours(), u",", span.Hours(), u",", span.Minutes(), u",", span.Seconds(), u",",
                 span.Milliseconds(), u",", span.TotalMilliseconds()));
    L(u"ts.b", S(TimeSpan::FromSeconds(1.23456789).Ticks(), u",", TimeSpan::FromMilliseconds(0.5).Ticks(), u",",
                 TimeSpan::FromMinutes(1.5).TotalSeconds(), u",", TimeSpan(1, 2, 3).TotalSeconds(), u",",
                 TimeSpan::FromSeconds(-1.5).Seconds(), u",", TimeSpan::FromSeconds(-1.5).Milliseconds(), u",",
                 TimeSpan::FromDays(0.1).Ticks(), u",", TimeSpan::FromHours(1e-9).Ticks()));
    TimeSpan t5(1, 2, 3, 4, 5);
    L(u"ts.c", S(t5.Days(), u",", t5.Hours(), u",", t5.Minutes(), u",", t5.Seconds(), u",", t5.Milliseconds(), u",", t5.TotalDays()));
}

}  // namespace

const std::string& GoldenProgress() { return out; }

std::string RunGoldenCases()
{
    out.clear();
    lcg = 12345;
    Dictionaries();
    Sorting();
    StringComparison_();
    Randoms();
    NumberToString();
    Formatting();
    Parsing();
    Rounding();
    Casing();
    Conversions();
    MathCases();
    CollectionCases();
    Strings();
    BinaryIo();
    DateTimes();
    return out;
}

}  // namespace bjtest
