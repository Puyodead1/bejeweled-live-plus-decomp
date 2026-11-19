// Decides which reference fields become non-owning Ptr<T>, so that reference counting doesn't leak cycles.
//
// The field-type graph has an edge C -> T for every instance field of C whose type is (or holds, through an
// array or collection) T or a subclass of T. A field whose edge stays inside one strongly connected component
// can be part of a reference cycle. Those fields are listed in ownership.json with a decision:
//   "weak"   -> Ptr<T> (a back-reference: parent, owner, manager, app, listener, ...)
//   "strong" -> Ref<T>
// The first run fills in the decisions from the field names; edit the file to change one. Later runs keep the
// edited decisions and add fields that appear. A field the code assigns a freshly created object (`x = new T(...)`)
// owns it, so it stays strong whatever its name says, unless the decision is marked reviewed.
using System.Text.Json;
using System.Text.Json.Nodes;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Cs2Cpp;

public static class Ownership
{
    static readonly string[] WeakHints =
    {
        "parent", "owner", "manager", "app", "listener", "board", "container", "father", "host", "master",
        "creator", "callback", "delegate", "handler", "system", "prev", "previous",
    };

    public static string Key(IFieldSymbol f) => Mapping.MetadataName(f.ContainingType) + "." + f.Name;

    public static void Analyse(Context ctx, string path)
    {
        var types = ctx.AllGenerated.Where(t => t.TypeKind is TypeKind.Class or TypeKind.Struct).ToList();
        var typeSet = new HashSet<INamedTypeSymbol>(types, SymbolEqualityComparer.Default);
        var subclasses = new Dictionary<INamedTypeSymbol, List<INamedTypeSymbol>>(SymbolEqualityComparer.Default);
        foreach (var t in ctx.AllGenerated)
        {
            for (var b = t.BaseType; b != null; b = b.BaseType)
                Add(subclasses, b.OriginalDefinition, t);
            foreach (var i in t.AllInterfaces) Add(subclasses, i.OriginalDefinition, t);
        }

        // edges: type -> (field, target type)
        var edges = new Dictionary<INamedTypeSymbol, List<(IFieldSymbol Field, INamedTypeSymbol To)>>(SymbolEqualityComparer.Default);
        foreach (var t in types)
        {
            var list = edges[t] = new();
            for (var x = t; x != null && typeSet.Contains(x.OriginalDefinition); x = x.BaseType)
                foreach (var f in x.GetMembers().OfType<IFieldSymbol>().Where(f => !f.IsStatic && !f.IsConst))
                    foreach (var target in Targets(f.Type))
                    {
                        if (typeSet.Contains(target)) list.Add((f, target));
                        if (subclasses.TryGetValue(target, out var subs))
                            foreach (var s in subs.Where(typeSet.Contains)) list.Add((f, s));
                    }
        }

        var comp = Tarjan(types, t => edges[t].Select(e => e.To));
        var candidates = new SortedDictionary<string, IFieldSymbol>(StringComparer.Ordinal);
        foreach (var (from, list) in edges)
            foreach (var (f, to) in list)
                if (comp[from] == comp[to] && Mapping.KindOf(f.Type) == Kind.Ref && f.Type is INamedTypeSymbol)
                    candidates[Key(f)] = f;

        var ownsNew = FieldsAssignedNew(ctx, types);

        JsonObject existing = null;
        if (File.Exists(path)) existing = JsonNode.Parse(File.ReadAllText(path))?["fields"] as JsonObject;
        var outFields = new JsonObject();
        int weak = 0;
        foreach (var (key, f) in candidates)
        {
            string decision = existing?[key]?["decision"]?.GetValue<string>();
            bool reviewed = decision != null && (existing?[key]?["reviewed"]?.GetValue<bool>() ?? false);
            bool owns = ownsNew.Contains(key);
            if (!reviewed)
                decision = !owns && WeakHints.Any(h => f.Name.ToLowerInvariant().Contains(h)) ? "weak" : "strong";
            outFields[key] = new JsonObject
            {
                ["decision"] = decision,
                ["type"] = f.Type.ToDisplayString(),
                ["reviewed"] = reviewed,
            };
            if (owns) outFields[key]!["assignedNew"] = true;
            if (decision == "weak")
            {
                ctx.WeakFields.Add(key);
                weak++;
            }
        }
        var doc = new JsonObject
        {
            ["comment"] = "Fields that can close a reference cycle. \"weak\" fields are cs::Ptr<T> (non-owning); edit a decision and set reviewed=true to keep it.",
            ["fields"] = outFields,
        };
        File.WriteAllText(path, doc.ToJsonString(new JsonSerializerOptions { WriteIndented = true }) + "\n");
        Console.WriteLine($"ownership: {candidates.Count} cycle fields, {weak} weak");
    }

    // Keys of the fields that are assigned a newly created object somewhere (initialiser or assignment).
    static HashSet<string> FieldsAssignedNew(Context ctx, List<INamedTypeSymbol> types)
    {
        var result = new HashSet<string>(StringComparer.Ordinal);
        var trees = types.SelectMany(t => t.DeclaringSyntaxReferences).Select(r => r.SyntaxTree).Distinct().ToList();
        foreach (var tree in trees)
        {
            var model = ctx.Model(tree);
            foreach (var node in tree.GetRoot().DescendantNodes())
            {
                ISymbol target = null;
                ExpressionSyntax value = null;
                switch (node)
                {
                    case AssignmentExpressionSyntax a:
                        target = model.GetSymbolInfo(a.Left).Symbol;
                        value = a.Right;
                        break;
                    case VariableDeclaratorSyntax { Initializer: not null } v when v.Parent?.Parent is FieldDeclarationSyntax:
                        target = model.GetDeclaredSymbol(v);
                        value = v.Initializer.Value;
                        break;
                }
                while (value is ParenthesizedExpressionSyntax p) value = p.Expression;
                while (value is CastExpressionSyntax c) value = c.Expression;
                if (target is not IFieldSymbol { IsStatic: false } f) continue;
                if (value is BaseObjectCreationExpressionSyntax || IsFactoryCall(model, value))
                    result.Add(Key(f.OriginalDefinition));
            }
        }
        return result;
    }

    // A call of a method of the game that returns an object (CreateXxx factories, Load, Clone...): the result is
    // usually fresh, so the field may be its only owner. Borrowed results only cost a possible cycle leak.
    static bool IsFactoryCall(SemanticModel model, ExpressionSyntax value) =>
        value is InvocationExpressionSyntax inv
        && model.GetSymbolInfo(inv).Symbol is IMethodSymbol m
        && m.ReturnType.IsReferenceType
        && m.ReturnType.SpecialType != SpecialType.System_String
        && (m.Name.StartsWith("Create", StringComparison.Ordinal) || m.Name.StartsWith("Load", StringComparison.Ordinal)
            || m.Name.StartsWith("Clone", StringComparison.Ordinal) || m.Name.StartsWith("New", StringComparison.Ordinal)
            || m.Name.StartsWith("Alloc", StringComparison.Ordinal) || m.Name.StartsWith("Make", StringComparison.Ordinal)
            || m.Name.StartsWith("Duplicate", StringComparison.Ordinal) || m.Name.StartsWith("Copy", StringComparison.Ordinal)
            || m.Name.StartsWith("Build", StringComparison.Ordinal));

    static void Add(Dictionary<INamedTypeSymbol, List<INamedTypeSymbol>> d, INamedTypeSymbol k, INamedTypeSymbol v)
    {
        if (!d.TryGetValue(k, out var l)) d[k] = l = new();
        l.Add(v);
    }

    // Types a field can reach directly: the field type itself, array elements, generic collection arguments.
    static IEnumerable<INamedTypeSymbol> Targets(ITypeSymbol t)
    {
        switch (t)
        {
            case IArrayTypeSymbol a:
                foreach (var x in Targets(a.ElementType)) yield return x;
                break;
            case INamedTypeSymbol n:
                yield return n.OriginalDefinition;
                foreach (var arg in n.TypeArguments)
                    foreach (var x in Targets(arg)) yield return x;
                break;
        }
    }

    static Dictionary<INamedTypeSymbol, int> Tarjan(List<INamedTypeSymbol> nodes, Func<INamedTypeSymbol, IEnumerable<INamedTypeSymbol>> next)
    {
        var index = new Dictionary<INamedTypeSymbol, int>(SymbolEqualityComparer.Default);
        var low = new Dictionary<INamedTypeSymbol, int>(SymbolEqualityComparer.Default);
        var onStack = new HashSet<INamedTypeSymbol>(SymbolEqualityComparer.Default);
        var stack = new Stack<INamedTypeSymbol>();
        var comp = new Dictionary<INamedTypeSymbol, int>(SymbolEqualityComparer.Default);
        int counter = 0, compCount = 0;

        // Iterative, as the graph is large enough to make deep recursion uncomfortable.
        foreach (var start in nodes)
        {
            if (index.ContainsKey(start)) continue;
            var work = new Stack<(INamedTypeSymbol Node, IEnumerator<INamedTypeSymbol> It)>();
            index[start] = low[start] = counter++;
            stack.Push(start);
            onStack.Add(start);
            work.Push((start, next(start).GetEnumerator()));
            while (work.Count > 0)
            {
                var (v, it) = work.Peek();
                if (it.MoveNext())
                {
                    var w = it.Current;
                    if (!low.ContainsKey(w) && !nodes.Contains(w, SymbolEqualityComparer.Default)) continue;
                    if (!index.ContainsKey(w))
                    {
                        index[w] = low[w] = counter++;
                        stack.Push(w);
                        onStack.Add(w);
                        work.Push((w, next(w).GetEnumerator()));
                    }
                    else if (onStack.Contains(w))
                        low[v] = Math.Min(low[v], index[w]);
                }
                else
                {
                    work.Pop();
                    if (work.Count > 0)
                    {
                        var parent = work.Peek().Node;
                        low[parent] = Math.Min(low[parent], low[v]);
                    }
                    if (low[v] == index[v])
                    {
                        INamedTypeSymbol w;
                        do
                        {
                            w = stack.Pop();
                            onStack.Remove(w);
                            comp[w] = compCount;
                        } while (!SymbolEqualityComparer.Default.Equals(w, v));
                        compCount++;
                    }
                }
            }
        }
        return comp;
    }
}
