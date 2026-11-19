using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Operations;

namespace Cs2Cpp;

// Decides which instance methods hold a strong reference to `this` for their whole run.
//
// In C# a running method keeps its object alive. Under reference counting it doesn't: `list[0]->Update()` borrows
// the list's reference, and if Update removes its object from that list (Announcement does exactly this) the rest of
// Update runs on freed memory. The keep-alive costs an atomic increment and decrement, so it goes only where a method
// may drop the last reference to its own object: it calls a Remove/Clear/Dispose-style method on another object,
// hands `this` to another object, or assigns a reference-typed field or property that isn't its own. Calls on `this`
// to methods that need it count too, since the caller keeps running after they return.
static class KeepAlive
{
    static readonly string[] DropPrefixes =
        ["Remove", "Clear", "Delete", "Dispose", "Kill", "Destroy", "Dequeue", "Close", "Finish", "Detach", "Unregister"];

    static readonly Dictionary<IMethodSymbol, bool> Memo = new(SymbolEqualityComparer.Default);
    static readonly object Gate = new();

    public static bool Needs(Context ctx, IMethodSymbol m, IOperation body)
    {
        lock (Gate) return NeedsLocked(ctx, m, body);
    }

    static bool NeedsLocked(Context ctx, IMethodSymbol m, IOperation body)
    {
        if (m.IsStatic || body == null) return false;
        if (m.ContainingType.TypeKind != TypeKind.Class) return false;
        if (m.MethodKind is MethodKind.Constructor or MethodKind.Destructor or MethodKind.StaticConstructor) return false;
        var key = (IMethodSymbol)m.OriginalDefinition;
        if (Memo.TryGetValue(key, out bool known)) return known;
        Memo[key] = false;  // cycle guard: a recursive call adds nothing new
        bool needs = Scan(ctx, body);
        Memo[key] = needs;
        return needs;
    }

    static bool IsThis(IOperation op) => op is IInstanceReferenceOperation { ReferenceKind: InstanceReferenceKind.ContainingTypeInstance };

    static bool Scan(Context ctx, IOperation body)
    {
        foreach (var op in body.DescendantsAndSelf())
        {
            switch (op)
            {
                case IInvocationOperation inv:
                {
                    var target = inv.TargetMethod;
                    if (inv.Instance != null && !IsThis(inv.Instance) && DropPrefixes.Any(p => target.Name.StartsWith(p, StringComparison.Ordinal)))
                        return true;
                    if (inv.Arguments.Any(a => IsThis(a.Value) || a.Value is IConversionOperation { Operand: var o } && IsThis(o)))
                        return true;
                    if (inv.Instance != null && IsThis(inv.Instance) && ctx.IsGenerated(target) && NeedsLocked(ctx, target, BodyOf(ctx, target)))
                        return true;
                    break;
                }
                case IObjectCreationOperation create:
                    if (create.Arguments.Any(a => IsThis(a.Value) || a.Value is IConversionOperation { Operand: var o } && IsThis(o)))
                        return true;
                    break;
                case ISimpleAssignmentOperation assign:
                {
                    var t = assign.Target;
                    if (t.Type is not { IsReferenceType: true } || t.Type.SpecialType == SpecialType.System_String) break;
                    if (t is IFieldReferenceOperation f && (f.Field.IsStatic || f.Instance != null && !IsThis(f.Instance))) return true;
                    if (t is IPropertyReferenceOperation p && (p.Property.IsStatic || p.Instance != null && !IsThis(p.Instance))) return true;
                    break;
                }
            }
        }
        return false;
    }

    static IOperation BodyOf(Context ctx, IMethodSymbol m)
    {
        if (m.PartialImplementationPart != null) m = m.PartialImplementationPart;
        foreach (var r in m.DeclaringSyntaxReferences)
        {
            var syn = r.GetSyntax();
            if (syn is TypeDeclarationSyntax) continue;
            switch (ctx.Model(syn.SyntaxTree).GetOperation(syn))
            {
                case IMethodBodyOperation mb when mb.BlockBody != null || mb.ExpressionBody != null:
                    return mb.BlockBody ?? (IOperation)mb.ExpressionBody;
                case IBlockOperation b:
                    return b;
            }
        }
        return null;
    }
}
