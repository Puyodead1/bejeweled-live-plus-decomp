using System.Globalization;
using System.Text;
using Microsoft.CodeAnalysis;

namespace Cs2Cpp;

public static class Literals
{
    public static string Of(object v, ITypeSymbol t)
    {
        if (v == null)
        {
            if (t == null) return "nullptr";
            var k = Mapping.KindOf(t);
            return k switch
            {
                Kind.String => "::cs::String()",
                Kind.Value => Mapping.Storage(t) + "()",
                Kind.TypeParam => Mapping.Storage(t) + "()",
                _ => "nullptr",
            };
        }
        if (t is INamedTypeSymbol { TypeKind: TypeKind.Enum } e)
        {
            string bare = Mapping.Bare(e);
            foreach (var f in e.GetMembers().OfType<IFieldSymbol>())
                if (f.HasConstantValue && Equals(f.ConstantValue, v))
                    return bare + "::" + Names.Id(f.Name);
            return $"static_cast<{bare}>({Of(v, e.EnumUnderlyingType)})";
        }
        var st = t?.SpecialType ?? SpecialType.None;
        // A constant of type object/ValueType is a boxed value; use the value's own type.
        if (st is SpecialType.System_Object or SpecialType.None) return OfValue(v);
        return st switch
        {
            SpecialType.System_Boolean => (bool)v ? "true" : "false",
            SpecialType.System_Char => Char(Convert.ToChar(v)),
            SpecialType.System_SByte => $"int8_t({Convert.ToSByte(v)})",
            SpecialType.System_Byte => $"uint8_t({Convert.ToByte(v)})",
            SpecialType.System_Int16 => $"int16_t({Convert.ToInt16(v)})",
            SpecialType.System_UInt16 => $"uint16_t({Convert.ToUInt16(v)})",
            SpecialType.System_Int32 => Int32(Convert.ToInt32(v)),
            SpecialType.System_UInt32 => Convert.ToUInt32(v) + "u",
            SpecialType.System_Int64 => Int64(Convert.ToInt64(v)),
            SpecialType.System_UInt64 => $"uint64_t({Convert.ToUInt64(v)}ull)",
            SpecialType.System_Single => Float(Convert.ToSingle(v)),
            SpecialType.System_Double or SpecialType.System_Decimal => Double(Convert.ToDouble(v)),
            SpecialType.System_String => Str((string)v),
            SpecialType.System_IntPtr => $"intptr_t({v})",
            _ => OfValue(v),
        };
    }

    static string OfValue(object v) => v switch
    {
        bool b => b ? "true" : "false",
        char c => Char(c),
        sbyte x => $"int8_t({x})",
        byte x => $"uint8_t({x})",
        short x => $"int16_t({x})",
        ushort x => $"uint16_t({x})",
        int x => Int32(x),
        uint x => x + "u",
        long x => Int64(x),
        ulong x => $"uint64_t({x}ull)",
        float x => Float(x),
        double x => Double(x),
        decimal x => Double((double)x),
        string s => Str(s),
        _ => "/*?*/0",
    };

    static string Int32(int x) => x == int.MinValue ? "(-2147483647 - 1)" : x.ToString(CultureInfo.InvariantCulture);

    static string Int64(long x) => x == long.MinValue ? "std::numeric_limits<int64_t>::min()" : $"int64_t({x}ll)";

    static string Float(float f)
    {
        if (float.IsNaN(f)) return "std::numeric_limits<float>::quiet_NaN()";
        if (float.IsPositiveInfinity(f)) return "std::numeric_limits<float>::infinity()";
        if (float.IsNegativeInfinity(f)) return "(-std::numeric_limits<float>::infinity())";
        string s = f.ToString("R", CultureInfo.InvariantCulture);
        if (!s.Contains('.') && !s.Contains('E')) s += ".0";
        return s + "f";
    }

    static string Double(double d)
    {
        if (double.IsNaN(d)) return "std::numeric_limits<double>::quiet_NaN()";
        if (double.IsPositiveInfinity(d)) return "std::numeric_limits<double>::infinity()";
        if (double.IsNegativeInfinity(d)) return "(-std::numeric_limits<double>::infinity())";
        string s = d.ToString("R", CultureInfo.InvariantCulture);
        if (!s.Contains('.') && !s.Contains('E')) s += ".0";
        return s;
    }

    static string Char(char c)
    {
        if (c >= 0x20 && c < 0x7F && c != '\'' && c != '\\') return $"u'{c}'";
        return $"char16_t({(int)c})";
    }

    public static string Str(string s) => $"CS_LIT({RawStr(s)})";

    // A u"..." literal.
    public static string RawStr(string s)
    {
        var sb = new StringBuilder("u\"");
        for (int i = 0; i < s.Length; i++)
        {
            char c = s[i];
            if (c == '"') sb.Append("\\\"");
            else if (c == '\\') sb.Append("\\\\");
            else if (c == '?') sb.Append("\\?");
            else if (c >= 0x20 && c < 0x7F) sb.Append(c);
            else if (c < 0xA0) sb.Append('\\').Append(Convert.ToString(c, 8).PadLeft(3, '0'));
            else if (char.IsHighSurrogate(c) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1]))
            {
                sb.Append($"\\U{char.ConvertToUtf32(c, s[i + 1]):X8}");
                i++;
            }
            else if (char.IsSurrogate(c)) sb.Append($"\\x{(int)c:X4}\" u\"");
            else sb.Append($"\\u{(int)c:X4}");
        }
        return sb.Append('"').ToString();
    }
}
