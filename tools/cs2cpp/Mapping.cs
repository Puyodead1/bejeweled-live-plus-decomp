// C# type -> C++ type.
using Microsoft.CodeAnalysis;

namespace Cs2Cpp;

public enum Kind { Void, Scalar, String, Value, Ref, TypeParam }

public static class Mapping
{
    public static Context Ctx;

    // BCL types the runtime implements, by metadata name.
    static readonly Dictionary<string, string> Runtime = new()
    {
        ["System.Object"] = "::cs::Object",
        ["System.Exception"] = "::cs::Exception",
        ["System.SystemException"] = "::cs::SystemException",
        ["System.NullReferenceException"] = "::cs::NullReferenceException",
        ["System.IndexOutOfRangeException"] = "::cs::IndexOutOfRangeException",
        ["System.InvalidCastException"] = "::cs::InvalidCastException",
        ["System.ArgumentException"] = "::cs::ArgumentException",
        ["System.ArgumentNullException"] = "::cs::ArgumentNullException",
        ["System.ArgumentOutOfRangeException"] = "::cs::ArgumentOutOfRangeException",
        ["System.InvalidOperationException"] = "::cs::InvalidOperationException",
        ["System.NotImplementedException"] = "::cs::NotImplementedException",
        ["System.NotSupportedException"] = "::cs::NotSupportedException",
        ["System.Collections.Generic.KeyNotFoundException"] = "::cs::KeyNotFoundException",
        ["System.FormatException"] = "::cs::FormatException",
        ["System.ArithmeticException"] = "::cs::ArithmeticException",
        ["System.OverflowException"] = "::cs::OverflowException",
        ["System.DivideByZeroException"] = "::cs::DivideByZeroException",
        ["System.IO.IOException"] = "::cs::IOException",
        ["System.IO.EndOfStreamException"] = "::cs::EndOfStreamException",
        ["System.IO.FileNotFoundException"] = "::cs::FileNotFoundException",
        ["System.IO.DirectoryNotFoundException"] = "::cs::DirectoryNotFoundException",
        ["System.UnauthorizedAccessException"] = "::cs::UnauthorizedAccessException",
        ["System.Collections.Generic.List`1"] = "::cs::List",
        ["System.Collections.Generic.Dictionary`2"] = "::cs::Dictionary",
        ["System.Collections.Generic.KeyValuePair`2"] = "::cs::KeyValuePair",
        ["System.Collections.Generic.LinkedList`1"] = "::cs::LinkedList",
        ["System.Collections.Generic.LinkedListNode`1"] = "::cs::LinkedListNode",
        ["System.Collections.Generic.Stack`1"] = "::cs::Stack",
        ["System.Collections.Generic.Queue`1"] = "::cs::Queue",
        ["System.Collections.Generic.HashSet`1"] = "::cs::HashSet",
        ["System.Collections.Generic.IComparer`1"] = "::cs::IComparer",
        ["System.Collections.Generic.Comparer`1"] = "::cs::Comparer",
        ["System.IComparable`1"] = "::cs::IComparable",
        ["System.Collections.Generic.IEqualityComparer`1"] = "::cs::IEqualityComparer",
        ["System.Collections.Concurrent.ConcurrentQueue`1"] = "::cs::ConcurrentQueue",
        ["System.Text.StringBuilder"] = "::cs::StringBuilder",
        ["System.Type"] = "::cs::Type",
        ["System.Text.Encoding"] = "::cs::Encoding",
        ["System.IO.Stream"] = "::cs::Stream",
        ["System.IO.MemoryStream"] = "::cs::MemoryStream",
        ["System.IO.FileStream"] = "::cs::FileStream",
        ["System.IO.BinaryReader"] = "::cs::BinaryReader",
        ["System.IO.BinaryWriter"] = "::cs::BinaryWriter",
        ["System.IO.SeekOrigin"] = "::cs::SeekOrigin",
        ["System.IO.FileMode"] = "::cs::FileMode",
        ["System.IO.FileAccess"] = "::cs::FileAccess",
        ["System.IO.FileShare"] = "::cs::FileShare",
        ["System.DateTime"] = "::cs::DateTime",
        ["System.TimeSpan"] = "::cs::TimeSpan",
        ["System.DayOfWeek"] = "::cs::DayOfWeek",
        ["System.DateTimeKind"] = "::cs::DateTimeKind",
        ["System.Random"] = "::cs::Random",
        ["System.MidpointRounding"] = "::cs::MidpointRounding",
        ["System.StringComparison"] = "::cs::StringComparison",
        ["System.StringSplitOptions"] = "::cs::StringSplitOptions",
        ["System.IDisposable"] = "::cs::IDisposable",
        ["System.Nullable`1"] = "::cs::Nullable",
        ["System.Comparison`1"] = "::cs::Comparison",
        // static classes, which are namespaces in the runtime
        ["System.Math"] = "::cs::Math",
        ["System.MathF"] = "::cs::Math",
        ["System.Convert"] = "::cs::Convert",
        ["System.BitConverter"] = "::cs::BitConverter",
        ["System.IO.File"] = "::cs::File",
        ["System.IO.Directory"] = "::cs::Directory",
        ["System.IO.Path"] = "::cs::Path",
        ["System.Linq.Enumerable"] = "::cs::Linq",
        ["System.String"] = "::cs::String",
        ["System.Array"] = "::cs::Array",
        ["System.Char"] = "::cs",
    };

    static readonly HashSet<string> RuntimeNamespaces = new() { "::cs::Math", "::cs::Convert", "::cs::BitConverter", "::cs::File", "::cs::Directory", "::cs::Path", "::cs::Linq", "::cs" };

    public static string MetadataName(INamedTypeSymbol t)
    {
        t = t.OriginalDefinition;
        if (t.ContainingType != null) return MetadataName(t.ContainingType) + "+" + t.MetadataName;
        var ns = t.ContainingNamespace;
        return ns == null || ns.IsGlobalNamespace ? t.MetadataName : ns.ToDisplayString() + "." + t.MetadataName;
    }

    public static string RuntimeType(INamedTypeSymbol t)
    {
        if (t == null) return null;
        string mn = MetadataName(t);
        if (Runtime.TryGetValue(mn, out var r)) return r;
        if (t.ContainingType != null && Runtime.ContainsKey(MetadataName(t.ContainingType))) return "nested";
        return null;
    }

    public static bool IsRuntimeNamespace(string cpp) => RuntimeNamespaces.Contains(cpp);

    public static TypeOrigin Origin(INamedTypeSymbol t)
    {
        if (Ctx.IsGenerated(t)) return TypeOrigin.Generated;
        if (RuntimeType(t) != null || Primitive(t.SpecialType) != null) return TypeOrigin.Runtime;
        return TypeOrigin.Stub;
    }

    public static Kind KindOf(ITypeSymbol t)
    {
        if (t == null) return Kind.Void;
        switch (t)
        {
            case ITypeParameterSymbol: return Kind.TypeParam;
            case IPointerTypeSymbol: return Kind.Scalar;
            case IArrayTypeSymbol: return Kind.Ref;
        }
        switch (t.SpecialType)
        {
            case SpecialType.System_Void: return Kind.Void;
            case SpecialType.System_Boolean:
            case SpecialType.System_Char:
            case SpecialType.System_SByte:
            case SpecialType.System_Byte:
            case SpecialType.System_Int16:
            case SpecialType.System_UInt16:
            case SpecialType.System_Int32:
            case SpecialType.System_UInt32:
            case SpecialType.System_Int64:
            case SpecialType.System_UInt64:
            case SpecialType.System_Single:
            case SpecialType.System_Double:
            case SpecialType.System_Decimal:
            case SpecialType.System_IntPtr:
            case SpecialType.System_UIntPtr:
                return Kind.Scalar;
            case SpecialType.System_String: return Kind.String;
            case SpecialType.System_Object: return Kind.Ref;
        }
        if (t.TypeKind == TypeKind.Enum) return Kind.Scalar;
        if (t.TypeKind == TypeKind.Dynamic) return Kind.Ref;
        if (t.IsValueType) return Kind.Value;
        return Kind.Ref;
    }

    public static bool IsScalar(ITypeSymbol t) => KindOf(t) == Kind.Scalar;
    public static bool IsRef(ITypeSymbol t) => KindOf(t) == Kind.Ref;

    public static string Primitive(SpecialType st) => st switch
    {
        SpecialType.System_Void => "void",
        SpecialType.System_Boolean => "bool",
        SpecialType.System_Char => "char16_t",
        SpecialType.System_SByte => "int8_t",
        SpecialType.System_Byte => "uint8_t",
        SpecialType.System_Int16 => "int16_t",
        SpecialType.System_UInt16 => "uint16_t",
        SpecialType.System_Int32 => "int32_t",
        SpecialType.System_UInt32 => "uint32_t",
        SpecialType.System_Int64 => "int64_t",
        SpecialType.System_UInt64 => "uint64_t",
        SpecialType.System_Single => "float",
        SpecialType.System_Double => "double",
        SpecialType.System_Decimal => "double",
        SpecialType.System_IntPtr => "intptr_t",
        SpecialType.System_UIntPtr => "uintptr_t",
        SpecialType.System_String => "::cs::String",
        _ => null,
    };

    // The C++ type that holds a value of `t`.
    public static string Storage(ITypeSymbol t)
    {
        if (t == null) return "void";
        switch (t)
        {
            case ITypeParameterSymbol tp: return Names.TypeParam(tp);
            case IPointerTypeSymbol p: return Storage(p.PointedAtType) + "*";
            case IArrayTypeSymbol a:
                string el = Storage(a.ElementType);
                return a.Rank switch
                {
                    1 => $"::cs::Ref<::cs::Array<{el}>>",
                    2 => $"::cs::Ref<::cs::Array2D<{el}>>",
                    _ => $"::cs::Ref<::cs::Array3D<{el}>>",
                };
        }
        string prim = Primitive(t.SpecialType);
        if (prim != null) return prim;
        if (t.SpecialType == SpecialType.System_Object || t.TypeKind == TypeKind.Dynamic) return "::cs::Ref<::cs::Object>";
        if (t is INamedTypeSymbol nt)
        {
            if (nt.TypeKind == TypeKind.Delegate) return $"::cs::Ref<{DelegateType(nt)}>";
            string bare = Bare(nt);
            if (nt.TypeKind == TypeKind.Enum || nt.IsValueType) return bare;
            return $"::cs::Ref<{bare}>";
        }
        return "::cs::Ref<::cs::Object>";
    }

    // The class name: for New<>, cast<>, static member access and base lists.
    public static string Bare(INamedTypeSymbol t)
    {
        if (t.TypeKind == TypeKind.Delegate) return DelegateType(t);
        string prim = Primitive(t.SpecialType);
        if (prim != null) return prim;
        string rt = RuntimeType(t);
        string name;
        if (rt == "nested")
        {
            // List<T>.Enumerator, Dictionary<K,V>.Enumerator, ...: one runtime template over begin()/end().
            if (t.Name == "Enumerator") return $"::cs::SeqEnumerator<{Bare(t.ContainingType)}>";
            // Dictionary<K,V>.KeyCollection and friends
            name = Bare(t.ContainingType) + "::" + t.Name;
            return name;
        }
        if (rt != null) name = rt;
        else
        {
            Ctx.UseExternal(t);
            name = Names.Qualified(t.OriginalDefinition);
        }
        var args = AllTypeArguments(t);
        if (args.Count > 0 && !IsRuntimeNamespace(name)) name += "<" + string.Join(", ", args.Select(Storage)) + ">";
        return name;
    }

    // Type arguments including those of containing types (flattened nested generics take them all).
    public static List<ITypeSymbol> AllTypeArguments(INamedTypeSymbol t)
    {
        var list = new List<ITypeSymbol>();
        if (t.ContainingType != null && RuntimeType(t) == null) list.AddRange(AllTypeArguments(t.ContainingType));
        list.AddRange(t.TypeArguments);
        return list;
    }

    public static List<ITypeParameterSymbol> AllTypeParameters(INamedTypeSymbol t)
    {
        var list = new List<ITypeParameterSymbol>();
        if (t.ContainingType != null) list.AddRange(AllTypeParameters(t.ContainingType));
        list.AddRange(t.TypeParameters);
        return list;
    }

    public static string TemplateHead(INamedTypeSymbol t)
    {
        var tps = AllTypeParameters(t.OriginalDefinition);
        return tps.Count == 0 ? "" : "template <" + string.Join(", ", tps.Select(p => "class " + Names.TypeParam(p))) + ">\n";
    }

    public static string DelegateType(INamedTypeSymbol d)
    {
        if (MetadataName(d) == "System.Comparison`1") return $"::cs::Comparison<{Storage(d.TypeArguments[0])}>";
        var inv = d.DelegateInvokeMethod;
        string ret = Storage(inv.ReturnType);
        return $"::cs::Delegate<{ret}({string.Join(", ", inv.Parameters.Select(p => ParamType(p.Type, p.RefKind, false)))})>";
    }

    // How a parameter is passed. `external` follows the runtime's convention (non-scalars by const reference),
    // which overrides of runtime/stub virtuals must match.
    public static string ParamType(ITypeSymbol t, RefKind rk, bool external)
    {
        string s = Storage(t);
        if (rk is RefKind.Ref or RefKind.Out) return s + "&";
        if (rk == RefKind.In || rk == RefKind.RefReadOnlyParameter) return "const " + s + "&";
        var k = KindOf(t);
        if (k is Kind.Scalar or Kind.TypeParam) return s;
        if (external) return "const " + s + "&";
        return s;
    }

    // Default value of a C# type as a C++ expression.
    public static string Default(ITypeSymbol t)
    {
        var k = KindOf(t);
        if (k == Kind.Ref) return "nullptr";
        if (t.SpecialType == SpecialType.System_Boolean) return "false";
        return Storage(t) + "()";
    }
}
