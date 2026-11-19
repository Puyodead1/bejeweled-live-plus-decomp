// Read-only analysis, run with --report-order (writes nothing).
//
// C# evaluates arguments and operands left to right. C++ leaves the order of function arguments (and of the operands of
// most binary operators) unspecified, and MSVC usually goes right to left. So where two arguments of one call, index or
// constructor each draw a random number or read from a buffer, the C++ draws them in the other order: Board's
// level-transition scramble `mBoard[mRand.Next() % 8, mRand.Next() % 8]` picked different cells that way. This lists
// every argument list and non-commutative binary operator where two or more operands have such a side effect, so the
// C++ can be fixed by hand (hoist the operands into locals, in C# order).
//
// A method has a side effect here when it advances a random generator, reads or pops from a stream, buffer or queue, or
// calls (transitively, within the sources) a method that does; ++, -- and assignments count too.
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace Cs2Cpp;

static class OrderReport
{
    static readonly HashSet<string> SeedTypes = new() { "MTRand", "Random", "QRand", "BinaryReader", "Stream", "Buffer", "SexyBuffer", "Queue", "Stack" };
    static readonly string[] SeedPrefixes = { "Next", "Rand", "SRand", "Read", "Pop", "Dequeue", "Get" };

    public static void Print(CSharpCompilation comp)
    {
        // Method bodies, by symbol, for the transitive check.
        var bodies = new Dictionary<IMethodSymbol, (SyntaxNode Body, SemanticModel Model)>(SymbolEqualityComparer.Default);
        foreach (var tree in comp.SyntaxTrees)
        {
            var model = comp.GetSemanticModel(tree);
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<BaseMethodDeclarationSyntax>())
            {
                SyntaxNode body = (SyntaxNode)decl.Body ?? decl.ExpressionBody;
                if (body != null && model.GetDeclaredSymbol(decl) is IMethodSymbol m) bodies[m] = (body, model);
            }
            foreach (var decl in tree.GetRoot().DescendantNodes().OfType<AccessorDeclarationSyntax>())
            {
                SyntaxNode body = (SyntaxNode)decl.Body ?? decl.ExpressionBody;
                if (body != null && model.GetDeclaredSymbol(decl) is IMethodSymbol m) bodies[m] = (body, model);
            }
        }
        var memo = new Dictionary<IMethodSymbol, bool>(SymbolEqualityComparer.Default);

        bool IsSeed(IMethodSymbol m)
        {
            string type = m.ContainingType?.Name ?? "";
            if (!SeedTypes.Contains(type)) return m.Name.Contains("Rand");
            return SeedPrefixes.Any(p => m.Name.StartsWith(p)) && !(type is "Queue" or "Stack" && m.Name.StartsWith("Get"));
        }

        bool Effectful(IMethodSymbol m)
        {
            m = m.OriginalDefinition;
            if (memo.TryGetValue(m, out bool r)) return r;
            memo[m] = false;  // recursion guard
            r = IsSeed(m);
            if (!r && bodies.TryGetValue(m, out var b))
                r = b.Body.DescendantNodes().OfType<InvocationExpressionSyntax>()
                    .Any(inv => b.Model.GetSymbolInfo(inv).Symbol is IMethodSymbol t && Effectful(t));
            memo[m] = r;
            return r;
        }

        bool HasEffect(SyntaxNode n, SemanticModel model) =>
            n.DescendantNodesAndSelf().Any(d => d switch
            {
                InvocationExpressionSyntax inv => model.GetSymbolInfo(inv).Symbol is IMethodSymbol t && Effectful(t),
                AssignmentExpressionSyntax => true,
                PrefixUnaryExpressionSyntax p => p.IsKind(SyntaxKind.PreIncrementExpression) || p.IsKind(SyntaxKind.PreDecrementExpression),
                PostfixUnaryExpressionSyntax => true,
                _ => false,
            });

        int count = 0;
        foreach (var tree in comp.SyntaxTrees)
        {
            var model = comp.GetSemanticModel(tree);
            foreach (var node in tree.GetRoot().DescendantNodes())
            {
                List<SyntaxNode> operands = node switch
                {
                    BaseArgumentListSyntax list => list.Arguments.Select(a => (SyntaxNode)a.Expression).ToList(),
                    InitializerExpressionSyntax init when !init.IsKind(SyntaxKind.ObjectInitializerExpression) => init.Expressions.Cast<SyntaxNode>().ToList(),
                    BinaryExpressionSyntax bin when !IsSequenced(bin) => new List<SyntaxNode> { bin.Left, bin.Right },
                    _ => null,
                };
                if (operands == null || operands.Count < 2) continue;
                // A receiver with an effect counts as the first operand of its argument list (C# evaluates it first).
                if (node is ArgumentListSyntax && node.Parent is InvocationExpressionSyntax { Expression: MemberAccessExpressionSyntax ma })
                    operands.Insert(0, ma.Expression);
                int effects = operands.Count(o => HasEffect(o, model));
                if (effects < 2) continue;
                // Report the outermost list only once per line: nested lists are listed on their own.
                var span = node.GetLocation().GetLineSpan();
                var inMethod = node.Ancestors().OfType<BaseMethodDeclarationSyntax>().FirstOrDefault();
                string where = inMethod != null && model.GetDeclaredSymbol(inMethod) is IMethodSymbol im ? $"{im.ContainingType.Name}.{im.Name}" : "?";
                string text = (node.Parent ?? node).ToString().Replace('\n', ' ').Replace('\r', ' ').Replace('\t', ' ');
                if (text.Length > 140) text = text[..140] + "...";
                Console.WriteLine($"ORDER {Path.GetFileName(span.Path)}:{span.StartLinePosition.Line + 1}  in {where}  {node.Kind()}  {text}");
                count++;
            }
        }
        Console.WriteLine($"{count} sites");
    }

    // &&, ||, ?? and the comma-free C# operators that C++17 also sequences left to right (<<, >> on streams don't apply).
    static bool IsSequenced(BinaryExpressionSyntax b) =>
        b.IsKind(SyntaxKind.LogicalAndExpression) || b.IsKind(SyntaxKind.LogicalOrExpression) || b.IsKind(SyntaxKind.CoalesceExpression) ||
        b.IsKind(SyntaxKind.IsExpression) || b.IsKind(SyntaxKind.AsExpression);
}
