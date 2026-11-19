// Read-only analysis, run with --report-hiding (writes nothing).
//
// A C# method declared `new` hides a virtual base method with the same signature; calls through the base type still
// reach the base method. In C++ a same-signature function overrides a virtual base function whether or not it says
// `override`, so the hiding method silently takes over base-typed calls (SpeedBoard::WantWarningGlow(bool) recursed
// forever that way). This lists every such method, its overrides, and every call that binds to it, so the C++ can be
// fixed by hand: rename the hiding method and its overrides, and point exactly these calls at the new name.
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Cs2Cpp;

static class HidingReport
{
    public static void Print(CSharpCompilation comp)
    {
        var hiding = new List<IMethodSymbol>();
        foreach (var tree in comp.SyntaxTrees)
        {
            var model = comp.GetSemanticModel(tree);
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<MethodDeclarationSyntax>())
            {
                if (!decl.Modifiers.Any(SyntaxKind.NewKeyword) || decl.Modifiers.Any(SyntaxKind.StaticKeyword)) continue;
                if (model.GetDeclaredSymbol(decl) is not IMethodSymbol m) continue;
                var hidden = HiddenVirtual(m);
                if (hidden == null) continue;
                hiding.Add(m);
                Console.WriteLine($"HIDES {m.ContainingType.Name}.{Sig(m)}  hides virtual {hidden.ContainingType.Name}.{Sig(hidden)}  ({Loc(decl)})");
            }
        }
        var set = new HashSet<IMethodSymbol>(hiding, SymbolEqualityComparer.Default);
        foreach (var tree in comp.SyntaxTrees)
        {
            var model = comp.GetSemanticModel(tree);
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<MethodDeclarationSyntax>())
            {
                if (model.GetDeclaredSymbol(decl) is not IMethodSymbol m || !m.IsOverride) continue;
                for (var o = m.OverriddenMethod; o != null; o = o.OverriddenMethod)
                    if (set.Contains(o.OriginalDefinition))
                    {
                        Console.WriteLine($"OVERRIDES {m.ContainingType.Name}.{Sig(m)}  overrides hiding {o.ContainingType.Name}.{o.Name}  ({Loc(decl)})");
                        break;
                    }
            }
            foreach (var node in tree.GetRoot().DescendantNodes())
            {
                if (node is not (InvocationExpressionSyntax or IdentifierNameSyntax or MemberAccessExpressionSyntax)) continue;
                if (node is IdentifierNameSyntax && node.Parent is MemberAccessExpressionSyntax ma && ma.Name == node) continue;
                if (node is IdentifierNameSyntax or MemberAccessExpressionSyntax && node.Parent is InvocationExpressionSyntax) continue;
                if (model.GetSymbolInfo(node).Symbol is not IMethodSymbol target) continue;
                var def = target.OriginalDefinition;
                bool bound = false;  // the hiding method itself, or an override of it
                for (var o = def; o != null && !bound; o = o.OverriddenMethod?.OriginalDefinition) bound = set.Contains(o);
                if (!bound) continue;
                var inMethod = node.Ancestors().OfType<BaseMethodDeclarationSyntax>().FirstOrDefault();
                string where = inMethod != null && model.GetDeclaredSymbol(inMethod) is IMethodSymbol im ? $"{im.ContainingType.Name}.{im.Name}" : "?";
                string text = node.ToString().Replace('\n', ' ');
                if (text.Length > 90) text = text[..90] + "...";
                Console.WriteLine($"CALL {def.ContainingType.Name}.{def.Name}  in {where}  ({Loc(node)})  {text}");
            }
        }
    }

    static IMethodSymbol HiddenVirtual(IMethodSymbol m)
    {
        for (var b = m.ContainingType.BaseType; b != null; b = b.BaseType)
            foreach (var c in b.GetMembers(m.Name).OfType<IMethodSymbol>())
            {
                if (c.IsStatic || !(c.IsVirtual || c.IsAbstract || c.IsOverride)) continue;
                if (c.Parameters.Length != m.Parameters.Length) continue;
                bool same = true;
                for (int i = 0; i < c.Parameters.Length && same; i++)
                    same = SymbolEqualityComparer.Default.Equals(c.Parameters[i].Type, m.Parameters[i].Type) &&
                           c.Parameters[i].RefKind == m.Parameters[i].RefKind;
                if (same) return c;
            }
        return null;
    }

    static string Sig(IMethodSymbol m) => $"{m.Name}({string.Join(", ", m.Parameters.Select(p => p.Type.Name))})";

    static string Loc(SyntaxNode n)
    {
        var span = n.GetLocation().GetLineSpan();
        return $"{Path.GetFileName(span.Path)}:{span.StartLinePosition.Line + 1}";
    }
}
