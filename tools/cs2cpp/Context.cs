// Shared state: which types are translated, how C# types and names map to C++, and the externals in use.
using System.Collections.Concurrent;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Cs2Cpp;

public enum TypeOrigin { Generated, Runtime, Stub }

public sealed class Context
{
    public CSharpCompilationWrapper Comp { get; }
    public Compilation Compilation { get; }
    public string Root { get; }
    public string OutRoot { get; }
    readonly Dictionary<SyntaxTree, Module> treeModule;

    // Types translated per module, in declaration order.
    readonly Dictionary<Module, List<INamedTypeSymbol>> moduleTypes = new();
    public IReadOnlyList<INamedTypeSymbol> AllGenerated => moduleTypes.Values.SelectMany(v => v).ToList();

    // Fields stored as Ptr<T> (non-owning): "Namespace.Type.field".
    public HashSet<string> WeakFields { get; } = new();

    // External symbols the generated code touches; the stub writer declares them.
    public ConcurrentDictionary<ISymbol, byte> UsedExternals { get; } = new(SymbolEqualityComparer.Default);

    readonly ConcurrentBag<string> unsupported = new();
    public int UnsupportedCount => unsupported.Count;

    public Context(Compilation comp, Dictionary<SyntaxTree, Module> treeModule, string root, string outRoot)
    {
        Compilation = comp;
        Comp = new CSharpCompilationWrapper(comp);
        this.treeModule = treeModule;
        Root = root;
        OutRoot = outRoot;
    }

    public void Collect()
    {
        foreach (var tree in Compilation.SyntaxTrees)
        {
            var m = treeModule[tree];
            if (!moduleTypes.TryGetValue(m, out var list)) moduleTypes[m] = list = new();
            var model = Compilation.GetSemanticModel(tree);
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<Microsoft.CodeAnalysis.CSharp.Syntax.BaseTypeDeclarationSyntax>())
            {
                if (model.GetDeclaredSymbol(decl) is INamedTypeSymbol t && !list.Contains(t, SymbolEqualityComparer.Default))
                    list.Add(t);
            }
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<Microsoft.CodeAnalysis.CSharp.Syntax.DelegateDeclarationSyntax>())
            {
                if (model.GetDeclaredSymbol(decl) is INamedTypeSymbol t && !list.Contains(t, SymbolEqualityComparer.Default))
                    list.Add(t);
            }
        }
    }

    public List<INamedTypeSymbol> TypesOf(Module m) => moduleTypes.TryGetValue(m, out var l) ? l : new();

    public Module ModuleOf(ISymbol s)
    {
        var r = s?.OriginalDefinition.DeclaringSyntaxReferences.FirstOrDefault();
        return r != null && treeModule.TryGetValue(r.SyntaxTree, out var m) ? m : null;
    }

    public bool IsGenerated(ISymbol s)
    {
        if (s is IArrayTypeSymbol or IPointerTypeSymbol or ITypeParameterSymbol) return false;
        var m = ModuleOf(s);
        return m != null && m.Name != "platform";
    }

    // Generated types with static initialisation (static field or auto-property initialisers, or a static constructor).
    // Their cctor_() runs on first access to one of their static fields, through EnsureCctor_()
    // (cpp/runtime/include/cs/StaticInit.h), as C# runs a static constructor on first use of its type.
    readonly ConcurrentDictionary<INamedTypeSymbol, bool> staticInit = new(SymbolEqualityComparer.Default);

    public bool HasStaticInit(INamedTypeSymbol t) => t != null && staticInit.GetOrAdd(t.OriginalDefinition, ComputeStaticInit);

    bool ComputeStaticInit(INamedTypeSymbol t)
    {
        if (t.TypeKind is not (TypeKind.Class or TypeKind.Struct) || !IsGenerated(t) || Mapping.AllTypeParameters(t).Count > 0) return false;
        if (t.StaticConstructors.Any(c => !c.IsImplicitlyDeclared)) return true;
        static bool IsStatic(SyntaxTokenList mods) => mods.Any(m => m.Text == "static");
        foreach (var r in t.DeclaringSyntaxReferences)
        {
            if (r.GetSyntax() is not TypeDeclarationSyntax td) continue;
            foreach (var m in td.Members)
            {
                if (m is FieldDeclarationSyntax f && IsStatic(f.Modifiers) && !f.Modifiers.Any(x => x.Text == "const") &&
                    f.Declaration.Variables.Any(v => v.Initializer != null))
                    return true;
                if (m is PropertyDeclarationSyntax p && IsStatic(p.Modifiers) && p.Initializer != null) return true;
            }
        }
        return false;
    }

    public SemanticModel Model(SyntaxTree t) => Comp.Model(t);

    public void Unsupported(string what, SyntaxNode where)
    {
        string loc = where == null ? "" : $"{Path.GetFileName(where.SyntaxTree.FilePath)}:{where.GetLocation().GetLineSpan().StartLinePosition.Line + 1}";
        unsupported.Add($"{what}\t{loc}");
    }

    public void WriteReport(string path)
    {
        var groups = unsupported.Select(u => u.Split('\t')).GroupBy(p => p[0]).OrderByDescending(g => g.Count());
        var sb = new StringBuilder();
        foreach (var g in groups)
        {
            sb.AppendLine($"{g.Count(),6}  {g.Key}");
            foreach (var p in g.Take(8)) sb.AppendLine($"          {p[1]}");
        }
        File.WriteAllText(path, sb.ToString());
    }

    public void UseExternal(ISymbol s)
    {
        if (s == null) return;
        s = s.OriginalDefinition;
        if (s is INamedTypeSymbol nt && Mapping.RuntimeType(nt) != null) return;
        if (s.ContainingType != null && Mapping.RuntimeType(s.ContainingType.OriginalDefinition) != null) return;
        if (IsGenerated(s)) return;
        if (s is IArrayTypeSymbol or ITypeParameterSymbol or IPointerTypeSymbol) return;
        if (s is INamedTypeSymbol st && (Mapping.Primitive(st.SpecialType) != null || st.SpecialType == SpecialType.System_Object)) return;
        if (s is INamedTypeSymbol { TypeKind: TypeKind.Delegate }) return;
        UsedExternals.TryAdd(s, 0);
    }
}

// Semantic models are cached; Roslyn's are thread-safe to query.
public sealed class CSharpCompilationWrapper(Compilation comp)
{
    readonly ConcurrentDictionary<SyntaxTree, SemanticModel> models = new();
    public SemanticModel Model(SyntaxTree t) => models.GetOrAdd(t, x => comp.GetSemanticModel(x));
}

public static class Names
{
    static readonly HashSet<string> Reserved = new(StringComparer.Ordinal)
    {
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break", "case", "catch", "char",
        "char8_t", "char16_t", "char32_t", "class", "compl", "concept", "const", "consteval", "constexpr", "constinit",
        "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype", "default", "delete", "do", "double",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if",
        "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq", "nullptr", "operator", "or",
        "or_eq", "private", "protected", "public", "register", "reinterpret_cast", "requires", "return", "short", "signed",
        "sizeof", "static", "static_assert", "static_cast", "struct", "switch", "template", "this", "thread_local", "throw",
        "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile",
        "wchar_t", "while", "xor", "xor_eq", "final", "override", "import", "module",
        // macros from the C and C++ standard headers, and names the runtime reserves
        "NULL", "EOF", "errno", "assert", "stdin", "stdout", "stderr", "offsetof", "setjmp", "va_start", "va_end", "va_arg",
        "INFINITY", "NAN", "HUGE_VAL", "INT_MAX", "INT_MIN", "UINT_MAX", "RAND_MAX", "CHAR_BIT", "FLT_MAX", "DBL_MAX",
        "FLT_MIN", "DBL_MIN", "FLT_EPSILON", "DBL_EPSILON", "M_PI", "unix", "linux", "major", "minor", "cs", "std",
        "PI", "E", "CHAR_MAX", "CHAR_MIN", "SCHAR_MAX", "SCHAR_MIN", "UCHAR_MAX", "SHRT_MAX", "SHRT_MIN", "USHRT_MAX",
        "LONG_MAX", "LONG_MIN", "ULONG_MAX", "LLONG_MAX", "LLONG_MIN", "ULLONG_MAX", "INT8_MAX", "INT8_MIN", "INT16_MAX",
        "INT16_MIN", "INT32_MAX", "INT32_MIN", "INT64_MAX", "INT64_MIN", "UINT8_MAX", "UINT16_MAX", "UINT32_MAX",
        "UINT64_MAX", "SIZE_MAX", "FLT_DIG", "DBL_DIG", "MB_LEN_MAX", "BUFSIZ", "FILENAME_MAX", "SEEK_SET", "SEEK_CUR",
        "SEEK_END", "TRUE", "FALSE", "DELETE", "ERROR", "IN", "OUT", "OPTIONAL", "NEAR", "FAR", "near", "far", "small",
        "interface", "min", "max", "CALLBACK", "WINAPI", "PASCAL", "RGB", "DOMAIN", "OVERFLOW", "UNDERFLOW",
        "FP_NAN", "FP_INFINITE", "FP_ZERO", "FP_NORMAL", "FP_SUBNORMAL", "EXIT_SUCCESS", "EXIT_FAILURE",
    };

    public static string Id(string name)
    {
        if (string.IsNullOrEmpty(name)) return "_";
        var sb = new StringBuilder();
        foreach (char c in name) sb.Append(char.IsLetterOrDigit(c) || c == '_' ? (c < 128 ? c : 'U') : '_');
        string s = sb.ToString();
        if (Reserved.Contains(s)) return s + "_";
        // Names reserved to the implementation, and newlib's ctype macros (_U, _L, _N, ...).
        if (s.StartsWith("__") || (s.Length >= 2 && s[0] == '_' && char.IsUpper(s[1]))) return "u" + s;
        return s;
    }

    // A type parameter. Names that don't look like one (the decompiler produced `CustomDispose<IDisposable>`) get a
    // suffix, so they can't collide with a type of the same name inherited into class scope.
    public static string TypeParam(ITypeParameterSymbol p)
    {
        string n = Id(p.Name);
        bool looksLikeT = n == "T" || (n.Length > 1 && n[0] == 'T' && char.IsUpper(n[1]));
        return looksLikeT ? n : n + "_T";
    }

    // Name of a type at namespace scope: nested types are flattened into Outer_Inner.
    public static string FlatName(INamedTypeSymbol t)
    {
        var parts = new List<string>();
        for (var x = t.OriginalDefinition; x != null; x = x.ContainingType)
        {
            string n = Id(x.Name);
            // Foo and Foo<T> can't share a C++ name.
            INamespaceOrTypeSymbol container = (INamespaceOrTypeSymbol)x.ContainingType ?? x.ContainingNamespace;
            if (x.Arity > 0 && container != null && container.GetTypeMembers(x.Name).Any(o => o.Arity != x.Arity)) n += "_" + x.Arity;
            parts.Insert(0, n);
        }
        return string.Join("_", parts);
    }

    public static string Namespace(INamedTypeSymbol t)
    {
        var ns = t;
        while (ns.ContainingType != null) ns = ns.ContainingType;
        var n = ns.ContainingNamespace;
        if (n == null || n.IsGlobalNamespace) return "";
        return string.Join("::", n.ToDisplayString().Split('.').Select(Id));
    }

    public static string Qualified(INamedTypeSymbol t)
    {
        string ns = Namespace(t);
        return ns.Length == 0 ? "::" + FlatName(t) : "::" + ns + "::" + FlatName(t);
    }

    // File name for a generated type.
    public static string FileName(INamedTypeSymbol t)
    {
        var ns = t;
        while (ns.ContainingType != null) ns = ns.ContainingType;
        string n = ns.ContainingNamespace == null || ns.ContainingNamespace.IsGlobalNamespace ? "" : ns.ContainingNamespace.ToDisplayString() + ".";
        string generic = t.Arity > 0 ? "_T" + t.Arity : "";
        return n + FlatName(t) + generic;
    }

    public static string Member(ISymbol s)
    {
        if (s is IMethodSymbol m)
        {
            switch (m.MethodKind)
            {
                case MethodKind.UserDefinedOperator:
                    return m.Name;
                case MethodKind.Conversion:
                    return m.Name + "_" + TypeTag(m.OriginalDefinition.ReturnType);
                case MethodKind.ExplicitInterfaceImplementation:
                    return Id(m.ExplicitInterfaceImplementations.First().Name);
                case MethodKind.Ordinary when IsRefTwin(m):
                    return Id(m.Name) + "_ref";
            }
        }
        if (s is IPropertySymbol p && p.ExplicitInterfaceImplementations.Length > 0) return Id(p.ExplicitInterfaceImplementations[0].Name);
        return Id(s.Name);
    }

    static bool IsRefTwin(IMethodSymbol m)
    {
        m = m.OriginalDefinition;
        while (m.OverriddenMethod != null) m = m.OverriddenMethod.OriginalDefinition;
        if (!m.Parameters.Any(p => p.RefKind != RefKind.None) || m.ContainingType == null) return false;
        return m.ContainingType.GetMembers(m.Name).OfType<IMethodSymbol>().Any(o =>
            !SymbolEqualityComparer.Default.Equals(o, m) && o.Parameters.Length == m.Parameters.Length &&
            o.Parameters.Zip(m.Parameters).All(z => SymbolEqualityComparer.Default.Equals(z.First.Type, z.Second.Type)) &&
            o.Parameters.Count(p => p.RefKind != RefKind.None) < m.Parameters.Count(p => p.RefKind != RefKind.None));
    }

    // Short identifier for a type, used to disambiguate conversion operators.
    public static string TypeTag(ITypeSymbol t) => t switch
    {
        IArrayTypeSymbol a => TypeTag(a.ElementType) + "Array",
        INamedTypeSymbol n => Id(n.Name) + string.Concat(n.TypeArguments.Select(TypeTag)),
        _ => Id(t.Name),
    };
}
