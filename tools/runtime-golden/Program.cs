// Golden outputs for the C++ runtime (cpp/runtime). Runs a fixed set of cases on .NET 8 with the invariant
// culture and writes one "key: value" line per result. cpp/runtime/tests/golden_cases.cpp is a line-for-line
// C++ copy of this program; the C++ test compares its output with what this program produced.
//
// Usage: dotnet run --project tools/runtime-golden -- cpp/runtime/tests/golden.inc
// Any change here needs the same change in golden_cases.cpp.
using System.Globalization;
using System.Text;

CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
CultureInfo.DefaultThreadCurrentCulture = CultureInfo.InvariantCulture;

var o = new StringBuilder();
void L(string key, string value) => o.Append(key).Append(": ").Append(value).Append('\n');
string J<T>(IEnumerable<T> xs) => string.Join(",", xs);
string Hex(byte[] b) => Convert.ToHexString(b);
string Esc(string s) => s.Replace("\r", "\\r").Replace("\n", "\\n");
uint lcg = 12345;
int NextLcg(int mod) { lcg = lcg * 1103515245u + 12345u; return (int)((lcg >> 16) % (uint)mod); }

// ---- Dictionary / HashSet order -------------------------------------------------------------------------
{
    var d = new Dictionary<int, int>();
    for (int i = 0; i < 20; i++) d.Add(i, i * 10);
    d.Remove(3); d.Remove(7); d.Remove(11); d.Remove(5);
    for (int i = 100; i < 105; i++) d.Add(i, i);
    d[7] = 70;
    d[100] = 1000;
    d.Remove(0);
    d.Add(200, 2);
    L("dict.int.keys", J(d.Keys));
    L("dict.int.values", J(d.Values));
    var pairs = new List<string>();
    foreach (var p in d) pairs.Add(p.Key + "=" + p.Value);
    L("dict.int.pairs", J(pairs));
    L("dict.int.tryadd", d.TryAdd(7, 1) + "," + d.TryAdd(8, 1));
    L("dict.int.count", d.Count.ToString());
    d.Clear();
    for (int i = 50; i > 40; i--) d.Add(i, i);
    d.Remove(45);
    d.Add(1, 1);
    L("dict.int.afterclear", J(d.Keys));
}
{
    var d = new Dictionary<string, int>();
    string[] words = { "red", "green", "blue", "cyan", "magenta", "yellow", "black", "white", "orange", "purple" };
    for (int i = 0; i < words.Length; i++) d[words[i]] = i;
    d.Remove("blue"); d.Remove("black");
    d["pink"] = 10; d["blue"] = 11;
    d.Remove("red");
    d["gray"] = 12;
    L("dict.str.keys", J(d.Keys));
    L("dict.str.values", J(d.Values));
    L("dict.str.contains", d.ContainsKey("blue") + "," + d.ContainsKey("red") + "," + d.ContainsValue(12));
}
{
    var d = new Dictionary<int, int>();
    for (int i = 0; i < 1000; i++) d[i * 7919 % 1009] = i;
    var keys = new List<int>();
    foreach (var k in d.Keys) keys.Add(k);
    foreach (var k in keys)
        if (k % 3 == 0) d.Remove(k);
    for (int i = 0; i < 300; i++) d[2000 + i] = i;
    long h = 0;
    foreach (var p in d) h = h * 31 + p.Key * 7 + p.Value;
    L("dict.big", d.Count + "," + h);
    var first = new List<int>();
    foreach (var k in d.Keys) { if (first.Count == 20) break; first.Add(k); }
    L("dict.big.first", J(first));
}
{
    var hs = new HashSet<int>();
    for (int i = 0; i < 30; i++) hs.Add(i * 13 % 31);
    hs.Remove(5); hs.Remove(18);
    hs.Add(100); hs.Add(5);
    L("hashset", J(hs) + " " + hs.Contains(18) + " " + hs.Add(100));
}

// ---- Sorting --------------------------------------------------------------------------------------------
foreach (int n in new[] { 5, 16, 17, 100, 1000 })
{
    var items = new List<Item>();
    for (int i = 0; i < n; i++) items.Add(new Item(i * 7 % 5, i));
    items.Sort((a, b) => a.Key.CompareTo(b.Key));
    var ids = new List<int>();
    foreach (var it in items) ids.Add(it.Id);
    L("sort.periodic." + n, J(ids));

    items.Clear();
    for (int i = 0; i < n; i++) items.Add(new Item(NextLcg(10), i));
    items.Sort((a, b) => a.Key.CompareTo(b.Key));
    ids.Clear();
    foreach (var it in items) ids.Add(it.Id);
    L("sort.random." + n, J(ids));
}
{
    var arr = new int[200];
    for (int i = 0; i < arr.Length; i++) arr[i] = NextLcg(1000) - 500;
    Array.Sort(arr);
    L("sort.array", J(arr));
    var fl = new List<float> { 3f, -0f, float.NaN, 1f, 0f, -2.5f, float.NaN, 0f, -0f, 7f };
    fl.Sort();
    L("sort.floats", J(fl));
    var desc = new List<int> { 5, 3, 9, 1, 7, 3 };
    desc.Sort((a, b) => b.CompareTo(a));
    L("sort.desc", J(desc));
}

// ---- String comparison ----------------------------------------------------------------------------------
{
    string[] cmp = { "a", "B", "b", "A", "ab", "a-b", "a b", "_a", "1", "10", "9", "é", "e", "f", "E", "Ä", "aa", "AA",
                     "co-op", "coop", "", "Zebra", "zebra", "résumé", "resume", "Resume", "a.b", "a'b", "$5", "+1" };
    foreach (var a in cmp)
    {
        var row = new StringBuilder();
        foreach (var b in cmp)
        {
            int c = Math.Sign(string.Compare(a, b));
            row.Append(c < 0 ? '<' : c > 0 ? '>' : '=');
        }
        L("compare[" + a + "]", row.ToString());
    }
    var sorted = new List<string>(cmp);
    sorted.Sort();
    L("compare.sorted", string.Join("|", sorted));
    var ord = new StringBuilder();
    var ic = new StringBuilder();
    for (int i = 0; i + 1 < cmp.Length; i++)
    {
        int c = Math.Sign(string.CompareOrdinal(cmp[i], cmp[i + 1]));
        ord.Append(c < 0 ? '<' : c > 0 ? '>' : '=');
        c = Math.Sign(string.Compare(cmp[i], cmp[i + 1], StringComparison.OrdinalIgnoreCase));
        ic.Append(c < 0 ? '<' : c > 0 ? '>' : '=');
    }
    L("compare.ordinal", ord.ToString());
    L("compare.ordinalignorecase", ic.ToString());
}

// ---- Random ---------------------------------------------------------------------------------------------
foreach (int seed in new[] { 0, 1, 42, -5, 12345, int.MinValue, int.MaxValue })
{
    var r = new Random(seed);
    var parts = new List<string>();
    for (int i = 0; i < 8; i++) parts.Add(r.Next().ToString());
    for (int i = 0; i < 8; i++) parts.Add(r.Next(100).ToString());
    for (int i = 0; i < 8; i++) parts.Add(r.Next(-50, 50).ToString());
    for (int i = 0; i < 4; i++) parts.Add(r.NextDouble().ToString());
    for (int i = 0; i < 4; i++) parts.Add(r.Next(int.MinValue, int.MaxValue).ToString());
    var bytes = new byte[6];
    r.NextBytes(bytes);
    parts.Add(Hex(bytes));
    L("random." + seed, J(parts));
}

// ---- Number to string -----------------------------------------------------------------------------------
{
    double[] ds = { 0, -0.0, 1, -1, 0.1, 1.0 / 3, 2.0 / 3, 1e15, 1e14, 123456789012345680, 1234567890123456, 1e16,
                    1e-4, 1e-5, 0.0001234, 1.7976931348623157E+308, double.Epsilon, double.NaN,
                    double.PositiveInfinity, double.NegativeInfinity, 100, 12345.678, 3.14159265358979, 0.1 + 0.2,
                    1e21, 1e-7, 123.456e-10, 4.35, 2.5, -1234.5, 9007199254740993, 1e100, 5e-324, 0.001, 1000000 };
    for (int i = 0; i < ds.Length; i++) L("double." + i, ds[i].ToString());
    float[] fs = { 0f, -0f, 0.1f, 1f / 3, 16777216f, 16777217f, 1e7f, 1e6f, 123456789f, float.MaxValue, float.Epsilon,
                   1e-5f, 0.0001f, 2.5f, 1234567f, 12345678f, 3.14159265f, 0.3f, 100.5f, float.NaN,
                   float.NegativeInfinity, 1.1f, 0.7f };
    for (int i = 0; i < fs.Length; i++) L("float." + i, fs[i].ToString());
    L("int.tostring", int.MinValue + "," + int.MaxValue + "," + long.MinValue + "," + ulong.MaxValue + "," + (-5) + "," + true + "," + false + "," + 'q');
    L("int.formats", 255.ToString("x") + "," + 255.ToString("X4") + "," + 42.ToString("D4") + "," + (-1).ToString("x") + "," + 1234567.ToString("N0") + "," + 7.ToString("00"));
}

// ---- string.Format --------------------------------------------------------------------------------------
{
    void F(string fmt, params object[] args) => L("fmt[" + fmt + "]", string.Format(fmt, args));
    F("{0:d2}", 5); F("{0:d2}", 123); F("{0:d}", -42); F("{0:D5}", -42); F("{0:x}", 255); F("{0:x}", -1);
    F("{0:X8}", 48879); F("{0:x}", -1L); F("{0:x}", (byte)200); F("{0:x}", (short)-2);
    F("{0}:{1:d2}", 3, 7); F("[{0,5}|{1,-5}|{2,3}]", 42, "ab", "abcdef"); F("{{literal}} {0}", 1);
    F("{0:0}", 2.5); F("{0:0}", 3.5); F("{0:0}", -0.4); F("{0:0}", 0.49999999999999994); F("{0:0}", 1.5);
    F("{0:0.00}", 1234.5678); F("{0:0.00}", 0.125); F("{0:#,##0}", 1234567); F("{0:#,##0.00}", 1234567.891); F("{0:#,##0}", 12);
    F("{0:N2}", 1234.5678); F("{0:N0}", 1234.5); F("{0:N}", -1234567.125);
    F("{0:F2}", 0.125); F("{0:F0}", 2.5); F("{0:F0}", 0.5); F("{0:F0}", 1.5); F("{0:F2}", -0.001); F("{0:F3}", 1.0005);
    F("{0:F1}", 0.05); F("{0:F2}", 1.005); F("{0:F2}", 1e20); F("{0:F}", 3);
    F("{0:P1}", 0.1234); F("{0:P0}", 0.5);
    F("{0:E3}", 12345.678); F("{0:e}", 0.000123); F("{0:E2}", 0.0);
    F("{0:G3}", 12345.678); F("{0:G}", 0.1); F("{0:G5}", 0.000012345); F("{0:R}", 0.1);
    F("{0:0%}", 0.25); F("{0:00.##}", 3.14159); F("{0:#.##}", 0.5); F("{0:#}", 0.0); F("{0:0.0}", -0.04); F("{0:000}", 7);
    F("{0:0.###}", 2.0);
    F("{0}", true); F("{0}", 'x'); F("{0}|{1}", null, "s");
    F("{0}", 0.1f); F("{0}", 1e7f); F("{0:F2}", 2.675f); F("{0:0.0}", 0.05f);
    F("{0:d}", 1234567890123L); F("{0:N0}", 1234567); F("{0,8:F2}", 3.14159); F("{0,-8:d3}|", 5);
    F("{0} {1} {2} {3}", 1, 2.5, "x", -3L);
    F("{0:0}", TimeSpan.FromMilliseconds(2500).TotalSeconds);
}

// ---- Parsing --------------------------------------------------------------------------------------------
{
    foreach (var s in new[] { " 42 ", "-17", "+5", "abc", "2147483648", "-2147483648", "1,000", "", " 0012 ", "1.0", "\t7\n" })
        L("parse.int[" + Esc(s) + "]", int.TryParse(s, out int v) + " " + v);
    foreach (var s in new[] { "1.5", "1e3", " -2.5E-3 ", "1,234.5", ".5", "5.", "Infinity", "-Infinity", "NaN", "1e400",
                              "-1e400", "1e-400", "abc", "0x10", "1.7976931348623157E+308", "4.9e-324", "  +3.25  ", "1,2,3", "-0" })
        L("parse.double[" + s + "]", double.TryParse(s, out double v) + " " + v);
    foreach (var s in new[] { "16777217", "3.4028236e38", "0.1", "1e-46", "1.401298e-45", "3.5e38" })
        L("parse.float[" + s + "]", float.TryParse(s, out float v) + " " + v);
    foreach (var s in new[] { "9223372036854775807", "9223372036854775808", "-9223372036854775808" })
        L("parse.long[" + s + "]", long.TryParse(s, out long v) + " " + v);
    foreach (var s in new[] { "4294967295", "4294967296", "-1", "-0" })
        L("parse.uint[" + s + "]", uint.TryParse(s, out uint v) + " " + v);
    foreach (var s in new[] { "True", " false ", "TRUE", "yes", "0" })
        L("parse.bool[" + s + "]", bool.TryParse(s, out bool v) + " " + v);
}

// ---- Rounding and conversion ----------------------------------------------------------------------------
{
    double[] rv = { 2.5, 3.5, -2.5, 0.5, 1.5, -0.5, 2.4999999999999996, 1e9 + 0.5, -1.5, 0.49999999999999994 };
    foreach (var x in rv)
        L("round[" + x + "]", Convert.ToInt32(x) + "," + Math.Round(x) + "," + Math.Round(x, MidpointRounding.AwayFromZero));
    L("round.digits", Math.Round(2.345, 2) + "," + Math.Round(1.005, 2) + "," + Math.Round(2.675, 2) + "," +
                      Math.Round(-1.2345, 3) + "," + Math.Round(1234.5678, 1) + "," + Math.Round(0.125, 2));
    L("convert.str", Convert.ToInt32("123") + "," + Convert.ToDouble("1.25") + "," + Convert.ToInt32((string)null) + "," + Convert.ToBoolean("True"));
}

// ---- Casing and char classes ----------------------------------------------------------------------------
{
    foreach (var s in new[] { "Hello World 123", "ÀÉÎõü ßÿ æÆ ×÷", "αβγ ΑΒΓ ς ά Ώ", "привет ПРИВЕТ ё Ё", "ĀāĞğŁłŒœŸŉ", "µ" })
        L("case[" + s + "]", s.ToUpperInvariant() + " | " + s.ToLowerInvariant());
    foreach (char c in " a5_-é€\u00A0ΣZ\t$+(漢²")
    {
        string flags = (char.IsLetter(c) ? "L" : "-") + (char.IsDigit(c) ? "D" : "-") + (char.IsWhiteSpace(c) ? "W" : "-") +
                       (char.IsUpper(c) ? "U" : "-") + (char.IsLower(c) ? "l" : "-") + (char.IsPunctuation(c) ? "P" : "-") +
                       (char.IsLetterOrDigit(c) ? "A" : "-") + (char.IsNumber(c) ? "N" : "-");
        L("char[" + ((int)c).ToString("X4") + "]", flags);
    }
}

// ---- Float to integer conversions -----------------------------------------------------------------------
{
    double[] cv = { 1.9, -1.9, 2147483647.0, 2147483648.0, -2147483649.0, double.NaN, 1e19, -1e19, 4294967295.0,
                    4294967296.0, -1.0, 300.7, -1.5, 65535.9, 9.2233720368547758E+18, double.PositiveInfinity };
    foreach (var x in cv)
        L("conv[" + x + "]", (int)x + "," + (long)x + "," + (uint)x + "," + (ulong)x + "," + (short)x + "," + (ushort)x + "," +
                             (byte)x + "," + (sbyte)x + "," + (int)(float)x);
}

// ---- Math -----------------------------------------------------------------------------------------------
{
    double nan = double.NaN, nz = -0.0, pz = 0.0;
    L("math.minmax", Math.Max(nan, 1.0) + "," + Math.Max(1.0, nan) + "," + Math.Min(nz, pz) + "," + Math.Max(nz, pz) + "," +
                     Math.Min(pz, nz) + "," + Math.Max(pz, nz) + "," + Math.Sign(-3.5) + "," + Math.Abs(nz) + "," + Math.Clamp(5, 1, 3) +
                     "," + Math.Max(2.5f, 1f) + "," + Math.Min(-3, 4));
    int a = -7, b = 2, s = 33, big = int.MaxValue;
    uint u = 0x80000000u;
    long one = 1;
    L("math.int", a / b + "," + a % b + "," + (-a) / (-b) + "," + 7 % -b + "," + (1 << s) + "," + (-8 >> 1) + "," + (u >> 31) + "," +
                  (one << 65) + "," + (big + 1) + "," + (big * 2) + "," + (-a >> s));
    L("math.round", Math.Floor(-2.5) + "," + Math.Ceiling(-2.5) + "," + Math.Truncate(-2.7) + "," + Math.Floor(2.5) + "," + (-10.5 % 3) + "," + (10.5 % -3));
    L("math.func", Math.Sqrt(2) + "," + Math.Pow(2, 0.5) + "," + Math.Atan2(1, 1) + "," + Math.Sin(1) + "," + Math.Cos(1) + "," +
                   Math.Exp(1) + "," + Math.Log(10) + "," + Math.IEEERemainder(10, 3) + "," + Math.Tan(0.5) + "," + Math.Log10(2));
    float f1 = 0.1f, f2 = 0.2f;
    L("math.float", (f1 + f2) + "," + (f1 * 3) + "," + (float)Math.Sqrt(f2) + "," + (1f / 3f) + "," + (f1 + f2 == 0.3f));
}

// ---- Collections ----------------------------------------------------------------------------------------
{
    var st = new Stack<int>();
    for (int i = 1; i <= 5; i++) st.Push(i);
    st.Pop(); st.Pop(); st.Push(6);
    L("stack", J(st) + " peek=" + st.Peek() + " count=" + st.Count + " arr=" + J(st.ToArray()));
    var q = new Queue<int>();
    for (int i = 1; i <= 5; i++) q.Enqueue(i);
    q.Dequeue(); q.Dequeue(); q.Enqueue(6); q.Enqueue(7);
    L("queue", J(q) + " peek=" + q.Peek() + " count=" + q.Count);
    var ll = new LinkedList<int>();
    ll.AddLast(1); ll.AddLast(2); ll.AddLast(3); ll.AddFirst(0);
    ll.AddAfter(ll.Find(2), 25);
    ll.AddBefore(ll.First, -1);
    ll.Remove(3);
    ll.RemoveFirst();
    L("linkedlist", J(ll) + " first=" + ll.First.Value + " last=" + ll.Last.Value + " count=" + ll.Count);
    var li = new List<int>();
    for (int i = 0; i < 10; i++) li.Add(i);
    li.Insert(3, 100);
    li.RemoveAt(0);
    int removed = li.RemoveAll(x => x % 3 == 0);
    L("list.a", J(li) + " removed=" + removed);
    li.Reverse();
    L("list.b", J(li) + " idx=" + li.IndexOf(100) + " last=" + li.LastIndexOf(2) + " missing=" + li.IndexOf(42));
    var sortedList = new List<int> { 1, 3, 5, 7, 9 };
    L("list.bsearch", sortedList.BinarySearch(5) + "," + sortedList.BinarySearch(4) + "," + sortedList.BinarySearch(10) + "," + sortedList.BinarySearch(0));
    L("list.c", J(li.GetRange(1, 3)) + " find=" + li.Find(x => x > 5) + " findidx=" + li.FindIndex(x => x > 5) + " contains=" + li.Contains(7));
    li.RemoveRange(0, 2);
    li.InsertRange(1, new[] { 7, 7 });
    L("list.d", J(li.ToArray()) + " count=" + li.Count);
    int[] arr = { 1, 2, 3, 4, 5, 6, 7, 8 };
    Array.Copy(arr, 0, arr, 2, 5);
    L("array.copy", J(arr));
    Array.Reverse(arr);
    L("array.reverse", J(arr) + " idx=" + Array.IndexOf(arr, 3));
    Array.Resize(ref arr, 3);
    L("array.resize", J(arr));
    Array.Resize(ref arr, 5);
    L("array.grow", J(arr));
}

// ---- Strings --------------------------------------------------------------------------------------------
{
    L("split.1", string.Join("|", "a,b,,c".Split(',')));
    L("split.2", string.Join("|", "a,b,,c,".Split(',', StringSplitOptions.RemoveEmptyEntries)));
    L("split.3", string.Join("|", "  a  b\tc ".Split((char[])null)));
    L("split.4", string.Join("|", "a--b-c".Split(new[] { "--", "-" }, StringSplitOptions.None)));
    L("split.5", string.Join("|", " a , b ,c ".Split(',', StringSplitOptions.TrimEntries)));
    L("split.6", string.Join("|", "x;y:z".Split(new[] { ';', ':' })));
    L("split.7", string.Join("|", "".Split(',')) + "#" + "".Split(',').Length);
    L("trim", "[" + "  x y \t".Trim() + "][" + "xxhixx".Trim('x') + "][" + "xxhixx".TrimStart('x') + "][" + "xxhixx".TrimEnd('x') + "][" + "\u00A0z\u3000".Trim() + "]");
    L("pad", "abc".PadLeft(6, '*') + "|" + "abc".PadRight(6) + "|" + "abcdef".PadLeft(3));
    L("replace", "hello".Replace("l", "L") + "," + "hello".Replace('l', 'x') + "," + "aaa".Replace("aa", "b") + "," + "abc".Replace("b", null) + "," + "abc".Replace("z", "y"));
    L("indexof", "hello".IndexOf("l") + "," + "hello".IndexOf('l', 3) + "," + "hello".LastIndexOf('l') + "," + "hello".IndexOf("") + "," +
                 "Hello".IndexOf("LL", StringComparison.OrdinalIgnoreCase) + "," + "hello".IndexOf("z") + "," + "hello".LastIndexOf("l") + "," +
                 "a.b.c".IndexOfAny(new[] { '.', 'c' }) + "," + "a.b.c".LastIndexOfAny(new[] { '.', 'a' }));
    L("substr", "hello".Substring(1, 3) + "," + "hello".Substring(2) + "," + "hello".Insert(2, "--") + "," + "hello".Remove(1, 2) + "," + "hello".Remove(3));
    L("search", "hello".Contains("ell") + "," + "hello".StartsWith("He") + "," + "hello".StartsWith("he") + "," + "hello".EndsWith("lo") + "," +
                "Hello".StartsWith("he", StringComparison.OrdinalIgnoreCase) + "," + "hello".Contains('z'));
    L("join", string.Join("+", new[] { "a", null, "c" }) + "," + string.Concat("x", 1, 2.5, true) + "," + new string('=', 5));
    L("misc", Math.Sign("abc".CompareTo("abd")) + "," + string.Equals("a", "A", StringComparison.OrdinalIgnoreCase) + "," +
              string.IsNullOrWhiteSpace(" \t") + "," + string.IsNullOrEmpty("") + "," + "€uro".Length + "," + "aé".ToCharArray().Length + "," +
              Math.Sign(string.Compare("abc", 1, "xbc", 1, 2)) + "," + "😀".Length);
    var sb = new StringBuilder();
    sb.Append("x").Append(5).Append(2.5).Append(true).Append('c').AppendLine().AppendFormat("{0:d3}", 7);
    sb.Insert(0, "<<");
    sb.Remove(1, 1);
    sb.Replace("x", "X");
    sb.Append('-', 3);
    L("sb", Esc(sb.ToString()) + " len=" + sb.Length);
}

// ---- Binary IO and encodings ----------------------------------------------------------------------------
{
    var ms = new MemoryStream();
    var w = new BinaryWriter(ms);
    w.Write(123456789); w.Write(-1.5f); w.Write(Math.PI); w.Write("héllo €"); w.Write(true); w.Write(long.MinValue);
    w.Write((short)-2); w.Write(new string('a', 200)); w.Write((byte)7); w.Write(3.25); w.Write(0xFFFFFFFFu);
    w.Flush();
    L("bin.bytes", Hex(ms.ToArray()));
    ms.Position = 0;
    var r = new BinaryReader(ms);
    L("bin.read", r.ReadInt32() + "," + r.ReadSingle() + "," + r.ReadDouble() + "," + r.ReadString() + "," + r.ReadBoolean() + "," +
                  r.ReadInt64() + "," + r.ReadInt16() + "," + r.ReadString().Length + "," + r.ReadByte() + "," + r.ReadDouble() + "," + r.ReadUInt32());
    string eof = "none";
    try { r.ReadInt32(); } catch (EndOfStreamException) { eof = "EndOfStreamException"; }
    L("bin.eof", eof);
    L("bitconv", Hex(BitConverter.GetBytes(1.5)) + "," + Hex(BitConverter.GetBytes(-2)) + "," + BitConverter.ToInt32(new byte[] { 1, 2, 3, 4 }, 0) + "," +
                 BitConverter.ToSingle(BitConverter.GetBytes(3.25f), 0) + "," + Hex(BitConverter.GetBytes((ushort)0xABCD)));
    L("utf8.bytes", Hex(Encoding.UTF8.GetBytes("héllo€😀")) + "," + Encoding.UTF8.GetByteCount("héllo€😀") + "," + Hex(Encoding.Unicode.GetBytes("hé")));
    var decoded = Encoding.UTF8.GetString(new byte[] { 0xC3, 0x28, 0xE2, 0x82, 0xFF, 0x41, 0xED, 0xA0, 0x80, 0xF0, 0x9F, 0x98 });
    var units = new List<string>();
    foreach (char c in decoded) units.Add(((int)c).ToString("X4"));
    L("utf8.decode", J(units));
}

// ---- DateTime / TimeSpan --------------------------------------------------------------------------------
{
    string Fields(DateTime t) => t.Ticks + "," + t.Year + "," + t.Month + "," + t.Day + "," + t.DayOfYear + "," + (int)t.DayOfWeek + "," +
                                 t.Hour + "," + t.Minute + "," + t.Second + "," + t.Millisecond;
    var dt = new DateTime(2024, 2, 29, 13, 45, 10);
    L("dt.a", Fields(dt));
    L("dt.b", Fields(dt.AddDays(1.5)));
    L("dt.c", Fields(new DateTime(1, 1, 1)) + " | " + Fields(new DateTime(9999, 12, 31)) + " | " + Fields(new DateTime(2000, 12, 31)) + " | " + Fields(new DateTime(1900, 3, 1)));
    L("dt.dim", DateTime.DaysInMonth(1900, 2) + "," + DateTime.DaysInMonth(2000, 2) + "," + DateTime.DaysInMonth(2023, 4) + "," + DateTime.IsLeapYear(2100));
    var u = new DateTime(2020, 6, 15, 12, 0, 0, DateTimeKind.Utc);
    L("dt.filetime", u.ToFileTimeUtc() + "," + DateTime.FromFileTimeUtc(132367392000000000).Ticks + "," + Fields(DateTime.FromFileTimeUtc(132367392000000000)));
    var later = dt.AddSeconds(3725.5);
    var span = later - dt;
    L("ts.a", span.Ticks + "," + span.TotalHours + "," + span.Hours + "," + span.Minutes + "," + span.Seconds + "," + span.Milliseconds + "," + span.TotalMilliseconds);
    L("ts.b", TimeSpan.FromSeconds(1.23456789).Ticks + "," + TimeSpan.FromMilliseconds(0.5).Ticks + "," + TimeSpan.FromMinutes(1.5).TotalSeconds + "," +
              new TimeSpan(1, 2, 3).TotalSeconds + "," + TimeSpan.FromSeconds(-1.5).Seconds + "," + TimeSpan.FromSeconds(-1.5).Milliseconds + "," +
              TimeSpan.FromDays(0.1).Ticks + "," + TimeSpan.FromHours(1e-9).Ticks);
    var t5 = new TimeSpan(1, 2, 3, 4, 5);
    L("ts.c", t5.Days + "," + t5.Hours + "," + t5.Minutes + "," + t5.Seconds + "," + t5.Milliseconds + "," + t5.TotalDays);
}

string text = o.ToString();
if (args.Length > 0)
{
    var inc = new StringBuilder();
    inc.Append("// Generated by tools/runtime-golden (dotnet ").Append(Environment.Version).Append("). Do not edit.\n");
    foreach (var line in text.Split('\n', StringSplitOptions.RemoveEmptyEntries))
        inc.Append("R\"BJ(").Append(line).Append(")BJ\",\n");
    File.WriteAllText(args[0], inc.ToString(), new UTF8Encoding(false));
    Console.WriteLine($"wrote {args[0]}: {text.Split('\n', StringSplitOptions.RemoveEmptyEntries).Length} lines");
}
else
    Console.Write(text);

class Item
{
    public int Key, Id;
    public Item(int key, int id) { Key = key; Id = id; }
}
