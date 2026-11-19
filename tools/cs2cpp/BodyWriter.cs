// Method bodies: Roslyn's IOperation tree -> C++ statements and expressions.
//
// IOperation is used rather than syntax because it makes every implicit conversion, constant, property access
// and operator overload explicit.
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Operations;

namespace Cs2Cpp;

public sealed partial class BodyWriter
{
    readonly Context ctx;
    readonly INamedTypeSymbol type;
    readonly bool staticContext;
    readonly bool typeIsTemplate;
    // Writing the type's own cctor_(): its static fields are reached directly, without EnsureCctor_().
    public bool InCctor { get; init; }
    int temp;
    readonly Stack<string> implicitReceivers = new();
    readonly Stack<string> conditionalReceivers = new();
    readonly Dictionary<ISymbol, string> renamed = new(SymbolEqualityComparer.Default);
    readonly HashSet<ISymbol> hoisted = new(SymbolEqualityComparer.Default);
    readonly Dictionary<IOperation, string> discards = new();
    int lambdaDepth;

    public BodyWriter(Context ctx, INamedTypeSymbol type, bool staticContext)
    {
        this.ctx = ctx;
        this.type = type;
        this.staticContext = staticContext;
        typeIsTemplate = Mapping.AllTypeParameters(type).Count > 0;
    }

    string Temp(string hint) => $"{hint}_{++temp}";

    public void Rename(ISymbol s, string name) => renamed[s] = name;

    string LocalName(ISymbol s) => renamed.TryGetValue(s, out var n) ? n : Names.Id(s.Name);

    string Unsupported(string what, IOperation op)
    {
        ctx.Unsupported(what, op?.Syntax);
        string t = op?.Type == null || op.Type.SpecialType == SpecialType.System_Void ? null : Mapping.Storage(op.Type);
        return t == null ? $"::cs::Unsupported(\"{what}\")" : $"::cs::UnsupportedValue<{t}>(\"{what}\")";
    }

    static string Paren(string s)
    {
        if (s.Length == 0) return s;
        bool simple = true;
        int depth = 0;
        char quote = '\0';
        for (int i = 0; i < s.Length; i++)
        {
            char c = s[i];
            if (quote != '\0')
            {
                if (c == '\\') i++;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c is '"' or '\'') quote = c;
            else if (c is '(' or '[') depth++;
            else if (c is ')' or ']') depth--;
            else if (depth == 0 && (c == ' ' || c == '?' || c == ',')) { simple = false; break; }
        }
        if (s[0] is '-' or '!' or '~' or '*' or '&' or '+') simple = false;
        return simple ? s : "(" + s + ")";
    }

    // ---------------------------------------------------------------------------------------------- statements

    public void Body(IOperation body, Code code)
    {
        if (body is IBlockOperation b)
            foreach (var s in b.Operations) Stmt(s, code);
        else if (body != null)
            Stmt(body, code);
    }

    public void Stmt(IOperation op, Code code)
    {
        switch (op)
        {
            case IBlockOperation b:
                code.Open();
                foreach (var s in b.Operations) Stmt(s, code);
                code.Close();
                break;
            case IVariableDeclarationGroupOperation g:
                foreach (var d in g.Declarations)
                    foreach (var v in d.Declarators)
                    {
                        var init = v.GetVariableInitializer()?.Value ?? d.Initializer?.Value;
                        if (init != null) Hoist(init, code);
                        code.Line(Declare(v.Symbol, init) + ";");
                    }
                break;
            case IExpressionStatementOperation es:
                Hoist(es.Operation, code);
                if (es.Operation is IThrowOperation th) code.Line(ThrowStmt(th));
                else code.Line(Expr(es.Operation) + ";");
                break;
            case IThrowOperation th2:
                Hoist(th2, code);
                code.Line(ThrowStmt(th2));
                break;
            case IReturnOperation r:
                if (r.Kind == OperationKind.YieldReturn || r.Kind == OperationKind.YieldBreak)
                {
                    code.Line(Unsupported("yield", r) + ";");
                    break;
                }
                if (r.ReturnedValue == null) code.Line("return;");
                else
                {
                    Hoist(r.ReturnedValue, code);
                    code.Line("return " + Expr(r.ReturnedValue) + ";");
                }
                break;
            case IConditionalOperation c:
                If(c, code, false);
                break;
            case IWhileLoopOperation w:
                While(w, code);
                break;
            case IForLoopOperation f:
                For(f, code);
                break;
            case IForEachLoopOperation fe:
                ForEach(fe, code);
                break;
            case ISwitchOperation sw:
                Switch(sw, code);
                break;
            case IBranchOperation br:
                Branch(br, code);
                break;
            case ILabeledOperation l:
                code.Line(Names.Id(l.Label.Name) + ":;");
                if (l.Operation != null) Stmt(l.Operation, code);
                break;
            case ITryOperation t:
                Try(t, code);
                break;
            case IUsingOperation u:
                Using(u, code);
                break;
            case ILockOperation lk:
                Lock(lk, code);
                break;
            case IEmptyOperation:
                break;
            case ILocalFunctionOperation lf:
                LocalFunction(lf, code);
                break;
            case IUsingDeclarationOperation ud:
                Stmt(ud.DeclarationGroup, code);
                foreach (var d in ud.DeclarationGroup.Declarations.SelectMany(d => d.Declarators))
                {
                    string n = LocalName(d.Symbol);
                    code.Line($"auto {Temp("dispose")} = ::cs::Finally([&]() {{ if ({n} != nullptr) {n}->Dispose(); }});");
                }
                break;
            default:
                code.Line(Unsupported("statement " + op.Kind, op) + ";");
                break;
        }
    }

    string Declare(ILocalSymbol local, IOperation init)
    {
        hoisted.Add(local);
        string t = Mapping.Storage(local.Type);
        if (local.IsRef) return init == null ? Unsupported("ref local without initializer", init) : $"{t}& {LocalName(local)} = {Expr(init)}";
        if (init == null) return $"{t} {LocalName(local)}{{}}";
        return $"{t} {LocalName(local)} = {Expr(init)}";
    }

    string ThrowStmt(IThrowOperation t)
    {
        if (t.Exception == null) return "throw;";
        return $"::cs::Throw({Expr(t.Exception)});";
    }

    void If(IConditionalOperation c, Code code, bool isElse)
    {
        if (!isElse) Hoist(c.Condition, code);
        code.Line((isElse ? "else if (" : "if (") + Expr(c.Condition) + ")");
        Nested(c.WhenTrue, code);
        if (c.WhenFalse == null) return;
        if (c.WhenFalse is IConditionalOperation c2 && !NeedsHoist(c2.Condition))
            If(c2, code, true);
        else
        {
            code.Line("else");
            Nested(c.WhenFalse, code);
        }
    }

    // A statement in a nested position, always braced so hoisted declarations have a scope.
    void Nested(IOperation s, Code code)
    {
        if (s is IBlockOperation) Stmt(s, code);
        else
        {
            code.Open();
            Stmt(s, code);
            code.Close();
        }
    }

    void While(IWhileLoopOperation w, Code code)
    {
        bool hoist = w.Condition != null && NeedsHoist(w.Condition);
        if (hoist)
        {
            code.Open();
            Hoist(w.Condition, code);
        }
        string cond = w.Condition == null ? "true" : Expr(w.Condition);
        if (w.ConditionIsUntil) cond = "!" + Paren(cond);
        if (w.ConditionIsTop)
        {
            code.Line($"while ({cond})");
            Nested(w.Body, code);
        }
        else
        {
            code.Line("do");
            Nested(w.Body, code);
            code.Line($"while ({cond});");
        }
        if (hoist) code.Close();
    }

    void For(IForLoopOperation f, Code code)
    {
        string init = null;
        bool wrapped = false;
        if (f.Before.Length == 1 && f.Before[0] is IVariableDeclarationGroupOperation g &&
            g.Declarations.SelectMany(d => d.Declarators).Select(v => v.Symbol.Type).Distinct(SymbolEqualityComparer.Default).Count() == 1 &&
            !g.Declarations.SelectMany(d => d.Declarators).Any(v => NeedsHoist(v.GetVariableInitializer()?.Value)))
        {
            var decls = g.Declarations.SelectMany(d => d.Declarators).ToList();
            string t = Mapping.Storage(decls[0].Symbol.Type);
            init = t + " " + string.Join(", ", decls.Select(v =>
            {
                hoisted.Add(v.Symbol);
                var iv = v.GetVariableInitializer()?.Value;
                return LocalName(v.Symbol) + (iv == null ? "{}" : " = " + Expr(iv));
            }));
        }
        else if (f.Before.All(b => b is IExpressionStatementOperation es && !NeedsHoist(es.Operation)))
            init = string.Join(", ", f.Before.Cast<IExpressionStatementOperation>().Select(b => Expr(b.Operation)));
        else
        {
            wrapped = true;
            code.Open();
            foreach (var b in f.Before) Stmt(b, code);
            init = "";
        }
        if (f.Condition != null && NeedsHoist(f.Condition))
        {
            if (!wrapped)
            {
                wrapped = true;
                code.Open();
            }
            Hoist(f.Condition, code);
        }
        string cond = f.Condition == null ? "" : Expr(f.Condition);
        string step = string.Join(", ", f.AtLoopBottom.Select(b => b is IExpressionStatementOperation es ? Expr(es.Operation) : Unsupported("for step", b)));
        code.Line($"for ({init}; {cond}; {step})");
        Nested(f.Body, code);
        if (wrapped) code.Close();
    }

    void ForEach(IForEachLoopOperation fe, Code code)
    {
        var local = fe.Locals.FirstOrDefault();
        if (local == null)
        {
            code.Line(Unsupported("foreach deconstruction", fe) + ";");
            return;
        }
        hoisted.Add(local);
        var coll = fe.Collection;
        while (coll is IConversionOperation { IsImplicit: true } conv) coll = conv.Operand;
        Hoist(coll, code);
        string c = Expr(coll);
        var info = ctx.Model(fe.Syntax.SyntaxTree).GetForEachStatementInfo((CommonForEachStatementSyntax)fe.Syntax);
        string t = Mapping.Storage(local.Type);
        string name = LocalName(local);
        if (coll.Type?.SpecialType == SpecialType.System_String)
        {
            code.Line($"for ({t} {name} : {Paren(c)}.Value())");
            Nested(fe.Body, code);
            return;
        }
        bool identity = info.ElementType == null || SymbolEqualityComparer.Default.Equals(info.ElementType, local.Type) ||
                        info.ElementConversion.IsIdentity;
        if (identity)
        {
            code.Line($"for ({t} {name} : {c})");
            Nested(fe.Body, code);
            return;
        }
        string e = Temp("e");
        code.Line($"for (auto&& {e} : {c})");
        code.Open();
        code.Line($"{t} {name} = {ConvertText(e, info.ElementType, local.Type, info.ElementConversion.IsImplicit, fe)};");
        Body(fe.Body, code);
        code.Close();
    }

    void Branch(IBranchOperation br, Code code)
    {
        switch (br.BranchKind)
        {
            case BranchKind.Break:
                code.Line("break;");
                break;
            case BranchKind.Continue:
                code.Line("continue;");
                break;
            case BranchKind.GoTo:
                if (br.Syntax is GotoStatementSyntax gs && !gs.IsKind(SyntaxKind.GotoStatement))
                    code.Line(Unsupported("goto case", br) + ";");
                else
                    code.Line("goto " + Names.Id(br.Target.Name) + ";");
                break;
            default:
                code.Line(Unsupported("branch " + br.BranchKind, br) + ";");
                break;
        }
    }

    void Switch(ISwitchOperation sw, Code code)
    {
        var vt = sw.Value.Type;
        bool integral = vt != null && (Mapping.IsScalar(vt) && vt.SpecialType is not (SpecialType.System_Single or SpecialType.System_Double));
        bool simple = integral && sw.Cases.All(c => c.Clauses.All(cl =>
            cl.CaseKind == CaseKind.Default || (cl is ISingleValueCaseClauseOperation sv && sv.Value.ConstantValue.HasValue)));
        Hoist(sw.Value, code);
        if (simple)
        {
            code.Line($"switch ({Expr(sw.Value)})");
            code.Open();
            foreach (var c in sw.Cases)
            {
                foreach (var cl in c.Clauses)
                    code.Line(cl.CaseKind == CaseKind.Default ? "default:" : $"case {Expr(((ISingleValueCaseClauseOperation)cl).Value)}:");
                code.Open();
                foreach (var s in c.Body) Stmt(s, code);
                code.Close();
            }
            code.Close();
            return;
        }
        // Anything else: pick the section index first, then switch on it (keeps break/continue meaning).
        code.Open();
        string v = Temp("sw");
        string idx = Temp("case");
        code.Line($"{Mapping.Storage(vt)} {v} = {Expr(sw.Value)};");
        code.Line($"int32_t {idx} = -1;");
        bool first = true;
        for (int i = 0; i < sw.Cases.Length; i++)
            foreach (var cl in sw.Cases[i].Clauses)
            {
                if (cl.CaseKind == CaseKind.Default) continue;
                string cond = cl switch
                {
                    ISingleValueCaseClauseOperation sv => Equality(v, vt, sv.Value),
                    IPatternCaseClauseOperation pc => Pattern(pc.Pattern, v, vt, code) + (pc.Guard != null ? " && " + Paren(Expr(pc.Guard)) : ""),
                    IRelationalCaseClauseOperation rc => $"{v} {BinaryOpText(rc.Relation)} {Paren(Expr(rc.Value))}",
                    _ => Unsupported("case clause " + cl.CaseKind, sw),
                };
                code.Line($"{(first ? "" : "else ")}if ({cond}) {idx} = {i};");
                first = false;
            }
        code.Line($"switch ({idx})");
        code.Open();
        for (int i = 0; i < sw.Cases.Length; i++)
        {
            var c = sw.Cases[i];
            if (c.Clauses.Any(cl => cl.CaseKind == CaseKind.Default)) code.Line("default:");
            if (c.Clauses.Any(cl => cl.CaseKind != CaseKind.Default)) code.Line($"case {i}:");
            code.Open();
            foreach (var s in c.Body) Stmt(s, code);
            code.Close();
        }
        code.Close();
        code.Close();
    }

    string Equality(string left, ITypeSymbol lt, IOperation right)
    {
        if (right.ConstantValue.HasValue && right.ConstantValue.Value == null) return $"{left} == nullptr";
        return $"{left} == {Paren(Expr(right))}";
    }

    void Try(ITryOperation t, Code code)
    {
        bool hasFinally = t.Finally != null;
        if (hasFinally)
        {
            code.Open();
            var fin = new Code { Indent = code.Indent + 1 };
            Body(t.Finally, fin);
            code.Line($"auto {Temp("finally")} = ::cs::Finally([&]() {{");
            code.Raw(fin.ToString());
            code.Line("});");
        }
        if (t.Catches.Length == 0)
        {
            Stmt(t.Body, code);
        }
        else
        {
            code.Line("try");
            Stmt(t.Body, code);
            string ex = Temp("ex");
            code.Line($"catch (const ::cs::Ref<::cs::Exception>& {ex})");
            code.Open();
            bool first = true;
            bool catchAll = false;
            foreach (var c in t.Catches)
            {
                var ct = c.ExceptionType;
                bool all = ct == null || ct.SpecialType == SpecialType.System_Object || Mapping.MetadataName((INamedTypeSymbol)ct) == "System.Exception";
                var local = c.Locals.FirstOrDefault();
                string cond;
                string decl = null;
                if (all)
                {
                    cond = null;
                    if (local != null) decl = $"::cs::Ref<::cs::Exception> {LocalName(local)} = {ex};";
                }
                else
                {
                    string bare = Mapping.Bare((INamedTypeSymbol)ct);
                    if (local != null)
                    {
                        cond = $"::cs::Ref<{bare}> {LocalName(local)} = ::cs::as<{bare}>({ex})";
                    }
                    else cond = $"::cs::is<{bare}>({ex})";
                }
                if (local != null) hoisted.Add(local);
                if (c.Filter != null)
                {
                    code.Line(Unsupported("exception filter", c) + ";");
                }
                if (cond == null)
                {
                    if (!first) code.Line("else");
                    code.Open();
                    if (decl != null) code.Line(decl);
                    Body(c.Handler, code);
                    code.Close();
                    catchAll = true;
                    break;
                }
                code.Line($"{(first ? "" : "else ")}if ({cond})");
                code.Open();
                Body(c.Handler, code);
                code.Close();
                first = false;
            }
            if (!catchAll)
            {
                code.Line("else");
                code.Line("    throw;");
            }
            code.Close();
        }
        if (hasFinally) code.Close();
    }

    void Using(IUsingOperation u, Code code)
    {
        code.Open();
        var names = new List<string>();
        if (u.Resources is IVariableDeclarationGroupOperation g)
        {
            Stmt(g, code);
            names.AddRange(g.Declarations.SelectMany(d => d.Declarators).Select(d => LocalName(d.Symbol)));
        }
        else if (u.Resources != null)
        {
            string r = Temp("res");
            code.Line($"{Mapping.Storage(u.Resources.Type)} {r} = {Expr(u.Resources)};");
            names.Add(r);
        }
        foreach (string n in names)
            code.Line($"auto {Temp("dispose")} = ::cs::Finally([&]() {{ if ({n} != nullptr) {n}->Dispose(); }});");
        Body(u.Body, code);
        code.Close();
    }

    void Lock(ILockOperation lk, Code code)
    {
        code.Open();
        string target;
        var v = lk.LockedValue;
        while (v is IConversionOperation { IsImplicit: true } c) v = c.Operand;
        if (v is IInstanceReferenceOperation) target = "static_cast<const ::cs::Object*>(this)";
        else if (v is ITypeOfOperation to) target = $"&typeid({Mapping.Storage(to.TypeOperand)})";
        else if (v.Type?.SpecialType == SpecialType.System_String) target = Paren(Expr(v)) + ".Obj().get()";
        else target = Paren(Expr(v)) + ".get()";
        code.Line($"::cs::LockGuard {Temp("lock")}({target});");
        Body(lk.Body, code);
        code.Close();
    }

    void LocalFunction(ILocalFunctionOperation lf, Code code)
    {
        var m = lf.Symbol;
        string ps = string.Join(", ", m.Parameters.Select(p => Mapping.ParamType(p.Type, p.RefKind, false) + " " + LocalName(p)));
        code.Line($"std::function<{Mapping.Storage(m.ReturnType)}({string.Join(", ", m.Parameters.Select(p => Mapping.ParamType(p.Type, p.RefKind, false)))})> {LocalName(m)};");
        code.Line($"{LocalName(m)} = [&]({ps}) -> {Mapping.Storage(m.ReturnType)}");
        code.Open();
        lambdaDepth++;
        Body(lf.Body ?? lf.IgnoredBody, code);
        lambdaDepth--;
        code.Close("};");
    }

    // -------------------------------------------------------------------------------- hoisted declarations

    // `out var x` and pattern variables are declared before the statement that introduces them.
    bool NeedsHoist(IOperation op) => op != null && HoistTargets(op).Any();

    IEnumerable<(ISymbol Symbol, ITypeSymbol Type, IOperation Discard)> HoistTargets(IOperation op)
    {
        if (op == null) yield break;
        var stack = new Stack<IOperation>();
        stack.Push(op);
        while (stack.Count > 0)
        {
            var o = stack.Pop();
            switch (o)
            {
                case IAnonymousFunctionOperation:
                case ILocalFunctionOperation:
                    continue;
                case ILocalReferenceOperation { IsDeclaration: true } lr when !hoisted.Contains(lr.Local):
                    yield return (lr.Local, lr.Local.Type, null);
                    break;
                case IDeclarationPatternOperation dp when dp.DeclaredSymbol != null && !hoisted.Contains(dp.DeclaredSymbol):
                    yield return (dp.DeclaredSymbol, ((ILocalSymbol)dp.DeclaredSymbol).Type, null);
                    break;
                case IRecursivePatternOperation rp when rp.DeclaredSymbol != null && !hoisted.Contains(rp.DeclaredSymbol):
                    yield return (rp.DeclaredSymbol, ((ILocalSymbol)rp.DeclaredSymbol).Type, null);
                    break;
                case IDiscardOperation d when !discards.ContainsKey(d):
                    yield return (null, d.Type, d);
                    break;
            }
            foreach (var ch in o.ChildOperations.Reverse()) stack.Push(ch);
        }
    }

    void Hoist(IOperation op, Code code)
    {
        foreach (var (sym, t, discard) in HoistTargets(op).ToList())
        {
            if (sym != null)
            {
                if (!hoisted.Add(sym)) continue;
                code.Line($"{Mapping.Storage(t)} {LocalName(sym)}{{}};");
            }
            else
            {
                string n = Temp("discard");
                discards[discard] = n;
                code.Line($"{Mapping.Storage(t)} {n}{{}};");
            }
        }
    }
}
