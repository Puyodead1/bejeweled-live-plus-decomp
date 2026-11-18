// Survey of the decompiled game for a C# -> C++ rewrite.
// args: <srcRoot> <outDir> <refDir>...
using System.Collections.Concurrent;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Operations;

string srcRoot = args[0];
string outDir = args[1];
Directory.CreateDirectory(outDir);

var files = Directory.EnumerateFiles(srcRoot, "*.cs", SearchOption.AllDirectories)
    .Where(f => !f.Contains("\\obj\\") && !f.Contains("\\bin\\") && !f.Contains("/obj/") && !f.Contains("/bin/"))
    .ToList();
var parse = new CSharpParseOptions(LanguageVersion.Latest);
var trees = files.Select(f => CSharpSyntaxTree.ParseText(File.ReadAllText(f), parse, f)).ToList();

var refs = new List<MetadataReference>();
foreach (string dir in args.Skip(2))
{
    foreach (string dll in Directory.EnumerateFiles(dir, "*.dll"))
    {
        try { refs.Add(MetadataReference.CreateFromFile(dll)); } catch { }
    }
}
var comp = CSharpCompilation.Create("All", trees, refs,
    new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, allowUnsafe: true));

var errors = comp.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error).ToList();
File.WriteAllLines(Path.Combine(outDir, "errors.txt"), errors.Take(200).Select(e => e.ToString()));
Console.WriteLine($"files={files.Count} errors={errors.Count}");

var api = new ConcurrentDictionary<string, int>();
var feat = new ConcurrentDictionary<string, int>();
var typesUsedAsGenericArgs = new ConcurrentDictionary<string, int>();
void Inc(ConcurrentDictionary<string, int> d, string k, int n = 1) => d.AddOrUpdate(k, n, (_, v) => v + n);

bool IsExternal(ISymbol s) => s?.ContainingAssembly != null && s.ContainingAssembly.Name != "All";

string Asm(ISymbol s) => s.ContainingAssembly?.Name ?? "?";

Parallel.ForEach(trees, tree =>
{
    var model = comp.GetSemanticModel(tree);
    var root = tree.GetRoot();
    foreach (var node in root.DescendantNodes())
    {
        Inc(feat, "syntax:" + node.Kind());
        switch (node)
        {
            case IdentifierNameSyntax or GenericNameSyntax:
            {
                var sym = model.GetSymbolInfo(node).Symbol;
                if (sym == null || !IsExternal(sym)) break;
                if (sym is IMethodSymbol m && m.MethodKind is MethodKind.Constructor) break;
                string key = sym switch
                {
                    INamedTypeSymbol t => $"{Asm(t)}\ttype\t{t.OriginalDefinition.ToDisplayString()}\t",
                    IMethodSymbol m2 => $"{Asm(m2)}\tmethod\t{m2.ContainingType?.OriginalDefinition.ToDisplayString()}\t{m2.Name}",
                    IPropertySymbol p => $"{Asm(p)}\tproperty\t{p.ContainingType?.OriginalDefinition.ToDisplayString()}\t{p.Name}",
                    IFieldSymbol f => $"{Asm(f)}\tfield\t{f.ContainingType?.OriginalDefinition.ToDisplayString()}\t{f.Name}",
                    IEventSymbol e => $"{Asm(e)}\tevent\t{e.ContainingType?.OriginalDefinition.ToDisplayString()}\t{e.Name}",
                    INamespaceSymbol => null,
                    _ => $"{Asm(sym)}\t{sym.Kind}\t{sym.ContainingType?.ToDisplayString()}\t{sym.Name}",
                };
                if (key != null) Inc(api, key);
                break;
            }
            case ObjectCreationExpressionSyntax or ImplicitObjectCreationExpressionSyntax:
            {
                var sym = model.GetSymbolInfo(node).Symbol as IMethodSymbol;
                if (sym != null && IsExternal(sym))
                    Inc(api, $"{Asm(sym)}\tnew\t{sym.ContainingType.OriginalDefinition.ToDisplayString()}\t.ctor");
                else if (sym != null && sym.ContainingType.TypeKind == TypeKind.Delegate)
                    Inc(feat, "sem:delegate-creation");
                break;
            }
            case LambdaExpressionSyntax or AnonymousMethodExpressionSyntax:
            {
                var df = model.AnalyzeDataFlow(node);
                if (df != null && df.Succeeded && df.Captured.Length > 0) Inc(feat, "sem:closure-capturing");
                break;
            }
            case InvocationExpressionSyntax inv:
            {
                var sym = model.GetSymbolInfo(inv).Symbol as IMethodSymbol;
                if (sym == null) break;
                if (sym.IsExtensionMethod && sym.ContainingType.ToDisplayString() == "System.Linq.Enumerable") Inc(feat, "sem:linq-call:" + sym.Name);
                if (sym.IsGenericMethod && !IsExternal(sym)) Inc(feat, "sem:own-generic-method-call");
                if (sym.ContainingType?.TypeKind == TypeKind.Delegate && sym.Name == "Invoke") Inc(feat, "sem:delegate-invoke");
                break;
            }
            case ForEachStatementSyntax fe:
            {
                var t = model.GetTypeInfo(fe.Expression).Type;
                Inc(feat, "sem:foreach-over:" + (t?.OriginalDefinition.ToDisplayString() ?? "?"));
                break;
            }
            case CastExpressionSyntax c:
            {
                var t = model.GetTypeInfo(c.Expression).Type;
                var to = model.GetTypeInfo(c.Type).Type;
                if (t?.IsValueType == true && to?.SpecialType == SpecialType.System_Object) Inc(feat, "sem:box-cast");
                break;
            }
            case BinaryExpressionSyntax b when b.IsKind(SyntaxKind.AddExpression):
            {
                var t = model.GetTypeInfo(b).Type;
                if (t?.SpecialType == SpecialType.System_String) Inc(feat, "sem:string-concat");
                break;
            }
            case SwitchStatementSyntax sw:
            {
                var t = model.GetTypeInfo(sw.Expression).Type;
                if (t?.SpecialType == SpecialType.System_String) Inc(feat, "sem:switch-on-string");
                break;
            }
            case ClassDeclarationSyntax cd:
            {
                var s = model.GetDeclaredSymbol(cd);
                if (s.IsGenericType) Inc(feat, "decl:generic-class");
                if (s.IsStatic) Inc(feat, "decl:static-class");
                if (s.IsAbstract) Inc(feat, "decl:abstract-class");
                if (s.BaseType != null && IsExternal(s.BaseType) && s.BaseType.SpecialType != SpecialType.System_Object)
                    Inc(feat, "decl:class-deriving-external:" + s.BaseType.OriginalDefinition.ToDisplayString());
                foreach (var i in s.Interfaces.Where(IsExternal))
                    Inc(feat, "decl:implements-external:" + i.OriginalDefinition.ToDisplayString());
                if (s.GetMembers().Any(m => m is IMethodSymbol { MethodKind: MethodKind.StaticConstructor })) Inc(feat, "decl:static-ctor");
                if (s.GetMembers().Any(m => m is IMethodSymbol { MethodKind: MethodKind.Destructor })) Inc(feat, "decl:finalizer");
                break;
            }
            case StructDeclarationSyntax sd:
            {
                Inc(feat, "decl:struct");
                break;
            }
            case MethodDeclarationSyntax md:
            {
                var s = model.GetDeclaredSymbol(md);
                if (s.IsVirtual) Inc(feat, "decl:virtual-method");
                if (s.IsOverride) Inc(feat, "decl:override-method");
                if (s.IsAbstract) Inc(feat, "decl:abstract-method");
                if (s.IsGenericMethod) Inc(feat, "decl:generic-method");
                if (s.Parameters.Any(p => p.RefKind == RefKind.Ref)) Inc(feat, "decl:method-with-ref-param");
                if (s.Parameters.Any(p => p.RefKind == RefKind.Out)) Inc(feat, "decl:method-with-out-param");
                if (s.Parameters.Any(p => p.IsParams)) Inc(feat, "decl:method-with-params");
                if (s.Parameters.Any(p => p.HasExplicitDefaultValue)) Inc(feat, "decl:method-with-default-param");
                if (md.Body?.DescendantNodes().OfType<YieldStatementSyntax>().Any() == true) Inc(feat, "decl:iterator-method");
                if (md.Modifiers.Any(SyntaxKind.AsyncKeyword)) Inc(feat, "decl:async-method");
                break;
            }
            case PropertyDeclarationSyntax pd:
            {
                Inc(feat, pd.AccessorList?.Accessors.All(a => a.Body == null && a.ExpressionBody == null) == true ? "decl:auto-property" : "decl:property");
                break;
            }
        }
    }
});

File.WriteAllLines(Path.Combine(outDir, "external_api.tsv"),
    new[] { "assembly\tkind\ttype\tmember\tcount" }.Concat(
    api.OrderBy(k => k.Key, StringComparer.Ordinal).Select(k => $"{k.Key}\t{k.Value}")));
File.WriteAllLines(Path.Combine(outDir, "features.txt"),
    feat.OrderBy(k => k.Key, StringComparer.Ordinal).Select(k => $"{k.Value,8}  {k.Key}"));

// Per-type external API rollup, for a quick read.
var byType = api.Select(k => (Parts: k.Key.Split('\t'), Count: k.Value))
    .GroupBy(x => (x.Parts[0], x.Parts[2]))
    .OrderBy(g => g.Key.Item1).ThenByDescending(g => g.Sum(x => x.Count));
File.WriteAllLines(Path.Combine(outDir, "external_types.txt"), byType.Select(g =>
    $"{g.Key.Item1,-28} {g.Sum(x => x.Count),6}  {g.Key.Item2}  [{string.Join(", ", g.Where(x => x.Parts[3] != "").OrderByDescending(x => x.Count).Select(x => x.Parts[3]).Distinct())}]"));
Console.WriteLine($"api entries={api.Count}");
