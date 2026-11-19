using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Operations;

namespace Cs2Cpp;

public sealed partial class BodyWriter
{
    public string Expr(IOperation op)
    {
        if (op == null) return "";
        if (op.ConstantValue.HasValue && op is not IAnonymousFunctionOperation && op.Kind != OperationKind.DelegateCreation)
            return Literals.Of(op.ConstantValue.Value, op.Type);
        switch (op)
        {
            case ILiteralOperation l:
                return Literals.Of(l.ConstantValue.HasValue ? l.ConstantValue.Value : null, l.Type);
            case ILocalReferenceOperation lr:
                if (lr.IsDeclaration && !hoisted.Contains(lr.Local)) return Unsupported("declaration expression", op);
                return LocalName(lr.Local);
            case IParameterReferenceOperation pr:
                return LocalName(pr.Parameter);
            case IInstanceReferenceOperation ir:
                return This(ir);
            case IFieldReferenceOperation f:
                return Field(f);
            case IPropertyReferenceOperation p:
                return PropertyGet(p);
            case IEventReferenceOperation ev:
                return MemberPrefix(ev.Instance, ev.Event) + Names.Member(ev.Event);
            case IArrayElementReferenceOperation ae:
                return ArrayElement(ae);
            case IInvocationOperation inv:
                return Invocation(inv);
            case IObjectCreationOperation oc:
                return ObjectCreation(oc);
            case IArrayCreationOperation ac:
                return ArrayCreation(ac);
            case ITypeParameterObjectCreationOperation tpc:
                return $"::cs::NewOf<{Mapping.Storage(tpc.Type)}>()";
            case IDelegateCreationOperation dc:
                return DelegateCreation(dc);
            case IConversionOperation c:
                return Conversion(c);
            case ISimpleAssignmentOperation a:
                return Assignment(a);
            case ICompoundAssignmentOperation ca:
                return CompoundAssignment(ca);
            case IEventAssignmentOperation ea:
                return EventAssignment(ea);
            case IIncrementOrDecrementOperation inc:
                return Increment(inc);
            case IBinaryOperation b:
                return Binary(b);
            case IUnaryOperation u:
                return Unary(u);
            case IConditionalOperation c:
                return Ternary(c);
            case ICoalesceOperation co:
                return Coalesce(co);
            case ICoalesceAssignmentOperation coa:
                return CoalesceAssignment(coa);
            case IConditionalAccessOperation ca2:
                return ConditionalAccess(ca2);
            case IConditionalAccessInstanceOperation:
                return conditionalReceivers.Count > 0 ? conditionalReceivers.Peek() : Unsupported("conditional access receiver", op);
            case IIsTypeOperation it:
                return IsType(Expr(it.ValueOperand), it.ValueOperand.Type, it.TypeOperand, it.IsNegated);
            case IIsPatternOperation ip:
                return IsPattern(ip);
            case IDefaultValueOperation dv:
                return Mapping.Default(dv.Type);
            case IInterpolatedStringOperation iso:
                return Interpolated(iso);
            case IThrowOperation th:
                return th.Exception == null ? "throw" : $"throw ::cs::Ref<::cs::Exception>({Expr(th.Exception)})";
            case ISwitchExpressionOperation se:
                return SwitchExpression(se);
            case IDiscardOperation d:
                return discards.TryGetValue(d, out var dn) ? dn : Unsupported("discard", op);
            case IAnonymousFunctionOperation af:
                return Unsupported("lambda without delegate type", af);
            case ITypeOfOperation to:
                return $"::cs::TypeOf<{BareOf(to.TypeOperand)}>()";
            case IDeclarationExpressionOperation de:
                return Expr(de.Expression);
            case IParenthesizedOperation pa:
                return Expr(pa.Operand);
            case IArgumentOperation arg:
                return Expr(arg.Value);
            case INameOfOperation:
            case ISizeOfOperation:
                return Unsupported(op.Kind.ToString(), op);
            default:
                return Unsupported("expression " + op.Kind, op);
        }
    }

    // --------------------------------------------------------------------------------------- this / members

    string This(IInstanceReferenceOperation ir)
    {
        switch (ir.ReferenceKind)
        {
            case InstanceReferenceKind.ImplicitReceiver:
                return implicitReceivers.Count > 0 ? implicitReceivers.Peek() : Unsupported("implicit receiver", ir);
            case InstanceReferenceKind.ContainingTypeInstance:
                if (type.IsValueType) return "(*this)";
                return $"::cs::Ref<{Mapping.Bare(type)}>(this)";
            default:
                return Unsupported("instance reference " + ir.ReferenceKind, ir);
        }
    }

    bool IsThis(IOperation inst) => inst is IInstanceReferenceOperation { ReferenceKind: InstanceReferenceKind.ContainingTypeInstance };

    // Prefix to reach a member: "Owner::", "this->", "(expr)->", "expr.".
    string MemberPrefix(IOperation inst, ISymbol member)
    {
        if (member.IsStatic || inst == null)
        {
            var owner = member.ContainingType;
            string bare = Mapping.Bare(owner);
            return bare + "::";
        }
        if (IsThis(inst)) return "this->";
        if (inst is IInstanceReferenceOperation { ReferenceKind: InstanceReferenceKind.ImplicitReceiver or InstanceReferenceKind.PatternInput } && implicitReceivers.Count > 0)
            return implicitReceivers.Peek() + (inst.Type.IsValueType ? "." : "->");
        string e = Expr(inst);
        return Paren(e) + Access(inst.Type);
    }

    static string Access(ITypeSymbol t)
    {
        var k = Mapping.KindOf(t);
        return k is Kind.String or Kind.Value ? "." : "->";
    }

    string Field(IFieldReferenceOperation f)
    {
        var field = f.Field;
        if (!ctx.IsGenerated(field)) ctx.UseExternal(field);
        string access = MemberPrefix(f.Instance, field) + Names.Member(field);
        // A static field of a type with static initialisation: run its cctor_() first (C# does on first use).
        if (field.IsStatic && !field.IsConst && ctx.HasStaticInit(field.ContainingType) &&
            !(InCctor && SymbolEqualityComparer.Default.Equals(field.ContainingType.OriginalDefinition, type.OriginalDefinition)))
            return $"({Mapping.Bare(field.ContainingType)}::EnsureCctor_(), {access})";
        return access;
    }

    static string MetaKey(ISymbol s) => Mapping.MetadataName(s.ContainingType.OriginalDefinition) + "." + s.Name;

    string PropertyGet(IPropertyReferenceOperation p)
    {
        var prop = p.Property;
        string key = MetaKey(prop);
        var origin = Mapping.Origin(prop.ContainingType);
        string args = string.Join(", ", Args(p.Arguments, prop.Parameters, false));
        switch (key)
        {
            case "System.Collections.Generic.KeyValuePair`2.Key":
            case "System.Collections.Generic.KeyValuePair`2.Value":
            case "System.Collections.Generic.LinkedListNode`1.Value":
                return MemberPrefix(p.Instance, prop) + prop.Name;
            case "System.DateTime.DayOfWeek":
                return MemberPrefix(p.Instance, prop) + "DayOfWeekValue()";
            case "System.Array.Length":
                if (p.Instance?.Type is IArrayTypeSymbol { Rank: > 1 }) return MemberPrefix(p.Instance, prop) + "Length()";
                break;
            case "System.Type.Assembly":
                return $"{Mapping.Storage(prop.Type)}()";
            case "System.Type.IsValueType" when p.Instance is ITypeOfOperation to:
                return $"::cs::IsValueType<{Mapping.Storage(to.TypeOperand)}>()";
        }
        if (origin == TypeOrigin.Generated && !ModuleWriter.ExternalProperty(prop))
        {
            if (prop.IsIndexer) return MemberPrefix(p.Instance, prop) + $"get_Item({args})";
            return MemberPrefix(p.Instance, prop) + $"get_{Names.Member(prop)}()";
        }
        if (origin == TypeOrigin.Stub) ctx.UseExternal(prop);
        if (prop.IsIndexer)
        {
            if (origin == TypeOrigin.Runtime) return $"{Paren(Expr(p.Instance))}[{args}]";
            return MemberPrefix(p.Instance, prop) + $"get_Item({args})";
        }
        return MemberPrefix(p.Instance, prop) + Names.Id(prop.Name) + "()";
    }

    string PropertySet(IPropertyReferenceOperation p, string value)
    {
        var prop = p.Property;
        var origin = Mapping.Origin(prop.ContainingType);
        var args = Args(p.Arguments, prop.Parameters, false).ToList();
        if (origin == TypeOrigin.Generated && !ModuleWriter.ExternalProperty(prop))
        {
            if (prop.IsIndexer) return MemberPrefix(p.Instance, prop) + $"set_Item({string.Join(", ", args.Append(value))})";
            return MemberPrefix(p.Instance, prop) + $"set_{Names.Member(prop)}({value})";
        }
        if (origin == TypeOrigin.Stub) ctx.UseExternal(prop);
        if (prop.IsIndexer)
        {
            if (origin == TypeOrigin.Runtime)
            {
                if (MetaKey(prop).StartsWith("System.Collections.Generic.Dictionary`2."))
                    return Paren(Expr(p.Instance)) + $"->Set({string.Join(", ", args.Append(value))})";
                return $"{Paren(Expr(p.Instance))}[{string.Join(", ", args)}] = {value}";
            }
            return MemberPrefix(p.Instance, prop) + $"set_Item({string.Join(", ", args.Append(value))})";
        }
        return MemberPrefix(p.Instance, prop) + $"Set{Names.Id(prop.Name)}({value})";
    }

    string ArrayElement(IArrayElementReferenceOperation ae)
    {
        string arr = Paren(Expr(ae.ArrayReference));
        var idx = ae.Indices.Select(Expr).ToList();
        if (idx.Count == 1) return $"{arr}[{idx[0]}]";
        return $"{arr}->at({string.Join(", ", idx)})";
    }

    // ------------------------------------------------------------------------------------------ invocations

    IEnumerable<string> Args(IEnumerable<IArgumentOperation> args, IReadOnlyList<IParameterSymbol> ps, bool overloaded)
    {
        foreach (var a in args.OrderBy(a => a.Parameter?.Ordinal ?? 0))
        {
            var v = a.Value;
            if (v is IConversionOperation { IsImplicit: true } ec && IsSequenceInterface(ec.Type) && Mapping.KindOf(ec.Operand.Type) == Kind.Ref &&
                a.Parameter?.ContainingSymbol is IMethodSymbol pm &&
                (Mapping.Origin(pm.ContainingType) == TypeOrigin.Runtime || (Mapping.Origin(pm.ContainingType) == TypeOrigin.Stub && StubWriter.TakesAnyRange(pm.OriginalDefinition))))
            {
                yield return Expr(ec.Operand);
                continue;
            }
            if (overloaded && a.Parameter != null && a.Parameter.RefKind == RefKind.None)
            {
                var k = Mapping.KindOf(a.Parameter.Type);
                if (k is Kind.Ref or Kind.String && (v.ConstantValue is { HasValue: true, Value: null }))
                {
                    yield return Mapping.Storage(a.Parameter.Type) + "()";
                    continue;
                }
                if (k == Kind.Ref && v is IFieldReferenceOperation)
                {
                    yield return $"{Mapping.Storage(a.Parameter.Type)}({Expr(v)})";
                    continue;
                }
                // An upcast written or implied in C# picks the overload: keep it (`CopyFrom((Base)x)` must not call itself).
                if (k == Kind.Ref && v is IConversionOperation conv && conv.Conversion.IsImplicit && conv.Conversion.IsReference &&
                    !SymbolEqualityComparer.Default.Equals(conv.Operand.Type, a.Parameter.Type) && Mapping.KindOf(conv.Operand.Type) == Kind.Ref)
                {
                    yield return $"{Mapping.Storage(a.Parameter.Type)}({Expr(conv.Operand)})";
                    continue;
                }
            }
            yield return Expr(v);
        }
    }

    public static bool IsSequenceInterface(ITypeSymbol t) =>
        t is INamedTypeSymbol n && Mapping.MetadataName(n) is "System.Collections.Generic.IEnumerable`1" or "System.Collections.Generic.ICollection`1"
            or "System.Collections.Generic.IList`1" or "System.Collections.Generic.IReadOnlyList`1" or "System.Collections.IEnumerable";

    static bool IsOverloaded(IMethodSymbol m, INamedTypeSymbol from = null)
    {
        var name = m.Name;
        for (var t = from ?? m.ContainingType; t != null; t = t.BaseType)
            if (t.GetMembers(name).OfType<IMethodSymbol>().Count(x => !SymbolEqualityComparer.Default.Equals(x.OriginalDefinition, m.OriginalDefinition)) > 0)
                return true;
        return false;
    }

    string Invocation(IInvocationOperation inv)
    {
        var m = inv.TargetMethod;
        string special = SpecialInvocation(inv);
        if (special != null) return special;

        // Overloads declared in the receiver's class count too: C++ sees them through `using Base::M;`.
        bool overloaded = IsOverloaded(m, inv.Instance?.Type as INamedTypeSymbol);
        string args = string.Join(", ", Args(inv.Arguments, m.Parameters, overloaded));
        var origin = Mapping.Origin(m.ContainingType);
        if (origin == TypeOrigin.Stub) ctx.UseExternal(m);

        if (m.MethodKind == MethodKind.DelegateInvoke)
            return Paren(Expr(inv.Instance)) + $"->Invoke({args})";
        if (m.MethodKind == MethodKind.LocalFunction)
            return $"{LocalName(m)}({args})";

        string name = Names.Member(m);
        string targs = "";
        if (m.IsGenericMethod && origin != TypeOrigin.Runtime)
            targs = "<" + string.Join(", ", m.TypeArguments.Select(Mapping.Storage)) + ">";

        if (m.IsStatic || inv.Instance == null)
        {
            string owner = Mapping.Bare(m.ContainingType);
            if (Mapping.IsRuntimeNamespace(owner)) return $"{owner}::{name}({args})";
            return $"{owner}::{(targs.Length > 0 ? "template " : "")}{name}{targs}({args})";
        }
        // base.M(...): a non-virtual call of the base implementation.
        if (inv.Instance is IInstanceReferenceOperation { ReferenceKind: InstanceReferenceKind.ContainingTypeInstance } && !inv.IsVirtual &&
            (m.IsVirtual || m.IsOverride || m.IsAbstract || inv.Instance.Syntax is Microsoft.CodeAnalysis.CSharp.Syntax.BaseExpressionSyntax) &&
            !SymbolEqualityComparer.Default.Equals(m.ContainingType, type))
            return $"{Mapping.Bare(m.ContainingType)}::{name}{targs}({args})";
        string prefix = MemberPrefix(inv.Instance, m);
        if (targs.Length > 0) prefix += "template ";
        return $"{prefix}{name}{targs}({args})";
    }

    // Calls into the BCL that don't follow the plain mapping.
    string SpecialInvocation(IInvocationOperation inv)
    {
        var m = inv.TargetMethod;
        var owner = m.ContainingType;
        string key = MetaKey(m);
        var args = inv.Arguments.OrderBy(a => a.Parameter?.Ordinal ?? 0).ToList();
        string A(int i) => Expr(args[i].Value);
        var recvType = inv.Instance?.Type;

        // Methods of System.Object (and overrides of them) called on scalars, strings and enums.
        if (inv.Instance != null && recvType != null && (Mapping.KindOf(recvType) == Kind.Scalar || recvType.SpecialType == SpecialType.System_String))
        {
            string r = Paren(Expr(inv.Instance));
            bool isString = recvType.SpecialType == SpecialType.System_String;
            switch (m.Name)
            {
                case "ToString" when args.Count == 0:
                    return isString ? r : $"::cs::ToStr({r})";
                case "ToString" when args.Count == 1 && args[0].Value.Type?.SpecialType == SpecialType.System_String && !isString:
                    return $"::cs::ToStringFormat({r}, {A(0)})";
                case "GetHashCode" when args.Count == 0 && !isString:
                    return $"::cs::ScalarHash({r})";
                case "Equals" when args.Count == 1 && !isString:
                    return $"::cs::ValueEquals({r}, {Expr(StripBoxing(args[0].Value))})";
                case "CompareTo" when args.Count == 1 && !isString:
                {
                    string o = Expr(StripBoxing(args[0].Value));
                    return $"({r} < {Paren(o)} ? -1 : ({r} > {Paren(o)} ? 1 : 0))";
                }
                case "HasFlag" when recvType.TypeKind == TypeKind.Enum:
                {
                    string f = Paren(Expr(StripBoxing(args[0].Value)));
                    return $"(({r} & {f}) == {f})";
                }
            }
        }
        if (owner.SpecialType != SpecialType.None && Mapping.Primitive(owner.SpecialType) != null && m.IsStatic)
        {
            // int.Parse, float.TryParse, char.IsDigit, ...
            string prim = Mapping.Primitive(owner.SpecialType);
            switch (m.Name)
            {
                // NumberStyles and IFormatProvider arguments are dropped: the runtime parses with the invariant culture.
                case "Parse":
                    return $"::cs::Parse<{prim}>({A(0)})";
                case "TryParse":
                    return $"::cs::TryParse({A(0)}, {A(args.Count - 1)})";
                case "IsNaN":
                case "IsInfinity":
                    return $"::cs::{m.Name}({A(0)})";
                case "IsPositiveInfinity":
                    return $"({A(0)} == std::numeric_limits<{prim}>::infinity())";
                case "IsNegativeInfinity":
                    return $"({A(0)} == -std::numeric_limits<{prim}>::infinity())";
            }
            if (owner.SpecialType == SpecialType.System_Char)
            {
                if (m.Name == "ToString") return $"::cs::ToStr({A(0)})";
                if (args.Count == 2 && args[0].Value.Type?.SpecialType == SpecialType.System_String)
                    return $"::cs::Char::{m.Name}({Paren(A(0))}[{A(1)}])";
                // CultureInfo arguments are dropped.
                return $"::cs::Char::{m.Name}({string.Join(", ", args.Where(a => a.Value.Type?.SpecialType == SpecialType.System_Char).Select(a => Expr(a.Value)))})";
            }
            return null;
        }
        if (m.Name == "GetEnumerator" && inv.Instance != null && args.Count == 0 && recvType is INamedTypeSymbol rnt &&
            Mapping.Origin(rnt) == TypeOrigin.Runtime && Mapping.KindOf(rnt) == Kind.Ref)
            return $"::cs::SeqEnumerator<{BareOf(rnt)}>({Paren(Expr(inv.Instance))}.get())";
        if (m.Name == "CopyTo" && inv.Instance != null && recvType is IArrayTypeSymbol && args.Count == 2)
            return $"{Paren(Expr(inv.Instance))}->CopyTo({Expr(StripConversions(args[0].Value))}, {A(1)})";
        // base.GetHashCode()/Equals()/ToString() in a struct: ValueType's reflection-based versions.
        if (type.IsValueType && inv.Instance is IInstanceReferenceOperation && !inv.IsVirtual &&
            Mapping.MetadataName(owner) is "System.ValueType" or "System.Object")
        {
            switch (m.Name)
            {
                case "GetHashCode": return "0";
                case "ToString": return Literals.Str(type.ToDisplayString());
                case "Equals" when type.GetMembers("Equals").OfType<IMethodSymbol>().Any(e => e.Parameters.Length == 1 &&
                                       SymbolEqualityComparer.Default.Equals(e.Parameters[0].Type, type)):
                {
                    // ValueType.Equals compares the fields; the struct's own Equals(S) does the same job.
                    string o = A(0);
                    return $"(::cs::IsBoxed<{Mapping.Storage(type)}>({o}) && this->Equals(::cs::unbox<{Mapping.Storage(type)}>({o})))";
                }
                case "Equals": return Unsupported("ValueType.Equals", inv);
            }
        }
        switch (key)
        {
            case "System.String.Format":
            case "System.String.Concat":
            {
                var parts = new List<string>();
                foreach (var a in args)
                {
                    if (a.ArgumentKind == ArgumentKind.ParamArray && a.Value is IArrayCreationOperation ac && ac.Initializer != null)
                        parts.AddRange(ac.Initializer.ElementValues.Select(e => Expr(StripBoxing(e))));
                    else parts.Add(Expr(StripBoxing(a.Value)));
                }
                return $"::cs::String::{m.Name}({string.Join(", ", parts)})";
            }
            case "System.Activator.CreateInstance" when args.Count == 1 && !m.IsGenericMethod:
                return $"{Paren(A(0))}->CreateInstance()";
            case "System.Object.ReferenceEquals":
                return $"::cs::ReferenceEquals({A(0)}, {A(1)})";
            case "System.Object.Equals" when m.IsStatic:
                return $"::cs::ObjectEquals({A(0)}, {A(1)})";
            case "System.Object.GetType":
                return Unsupported("GetType", inv);
            case "System.Object.MemberwiseClone":
                return Unsupported("MemberwiseClone", inv);
        }
        // Array statics take the element type from the array argument.
        if (Mapping.MetadataName(owner) == "System.Array" && m.IsStatic)
        {
            ITypeSymbol el = m.IsGenericMethod ? m.TypeArguments[0] : (args.Count > 0 ? (StripConversions(args[0].Value).Type as IArrayTypeSymbol)?.ElementType : null);
            if (el == null) return Unsupported("Array." + m.Name, inv);
            var list = new List<string>();
            foreach (var a in args)
            {
                var v = a.Value;
                if (a.Parameter?.RefKind == RefKind.None) v = StripConversions(v);
                list.Add(Expr(v));
            }
            return $"::cs::Array<{Mapping.Storage(el)}>::{m.Name}({string.Join(", ", list)})";
        }
        return null;
    }

    static IOperation StripBoxing(IOperation v)
    {
        while (v is IConversionOperation c && c.IsImplicit && (c.Type?.SpecialType == SpecialType.System_Object || c.Type?.TypeKind == TypeKind.Interface))
            v = c.Operand;
        return v;
    }

    static IOperation StripConversions(IOperation v)
    {
        while (v is IConversionOperation { IsImplicit: true } c && Mapping.KindOf(c.Operand.Type) == Kind.Ref) v = c.Operand;
        return v;
    }

    string ObjectCreation(IObjectCreationOperation oc)
    {
        var t = (INamedTypeSymbol)oc.Type;
        var ctor = oc.Constructor;
        if (ctor != null && Mapping.Origin(t) == TypeOrigin.Stub) ctx.UseExternal(ctor);
        string args = ctor == null ? "" : string.Join(", ", Args(oc.Arguments, ctor.Parameters, t.InstanceConstructors.Length > 1));
        string bare = Mapping.Bare(t);
        string created;
        if (t.TypeKind == TypeKind.Delegate) return Unsupported("delegate object creation", oc);
        if (t.SpecialType == SpecialType.System_String) return $"::cs::NewString({args})";
        if (t.IsValueType) created = $"{bare}({args})";
        else created = $"::cs::New<{bare}>({args})";
        if (oc.Initializer == null || oc.Initializer.Initializers.Length == 0) return created;
        string o = Temp("init");
        var code = new List<string> { $"auto {o} = {created};" };
        implicitReceivers.Push(o);
        foreach (var i in oc.Initializer.Initializers)
            code.Add(Expr(i) + ";");
        implicitReceivers.Pop();
        return $"[&]() {{ {string.Join(" ", code)} return {o}; }}()";
    }

    string ArrayCreation(IArrayCreationOperation ac)
    {
        var at = (IArrayTypeSymbol)ac.Type;
        string el = Mapping.Storage(at.ElementType);
        if (at.Rank == 1)
        {
            if (ac.Initializer != null && ac.Initializer.ElementValues.Length > 0)
                return $"::cs::MakeArray<{el}>({{{string.Join(", ", ac.Initializer.ElementValues.Select(Expr))}}})";
            return $"::cs::New<::cs::Array<{el}>>({Expr(ac.DimensionSizes[0])})";
        }
        string kind = at.Rank == 2 ? "Array2D" : "Array3D";
        string created = $"::cs::New<::cs::{kind}<{el}>>({string.Join(", ", ac.DimensionSizes.Select(Expr))})";
        if (ac.Initializer == null || ac.Initializer.ElementValues.Length == 0) return created;
        {
            var flat = new List<IOperation>();
            void Collect(IArrayInitializerOperation init)
            {
                foreach (var e in init.ElementValues)
                    if (e is IArrayInitializerOperation inner) Collect(inner);
                    else flat.Add(e);
            }
            Collect(ac.Initializer);
            bool constant = flat.All(e => e.ConstantValue.HasValue);
            string arr = Temp("arr");
            return $"[&]() {{ {(constant ? "static " : "")}const {el} init_[] = {{{string.Join(", ", flat.Select(Expr))}}}; " +
                   $"auto {arr} = {created}; std::copy(std::begin(init_), std::end(init_), {arr}->begin()); return {arr}; }}()";
        }
        string a = Temp("arr");
        var parts = new List<string> { $"auto {a} = {created};" };
        for (int r = 0; r < ac.Initializer.ElementValues.Length; r++)
        {
            var row = (IArrayInitializerOperation)ac.Initializer.ElementValues[r];
            for (int c = 0; c < row.ElementValues.Length; c++)
                parts.Add($"{a}->at({r}, {c}) = {Expr(row.ElementValues[c])};");
        }
        return $"[&]() {{ {string.Join(" ", parts)} return {a}; }}()";
    }

    string DelegateCreation(IDelegateCreationOperation dc)
    {
        var dt = (INamedTypeSymbol)dc.Type;
        string d = Mapping.DelegateType(dt);
        var target = dc.Target;
        while (target is IConversionOperation c) target = c.Operand;
        switch (target)
        {
            case IAnonymousFunctionOperation af:
                return $"{d}::FromLambda({Lambda(af, dt.DelegateInvokeMethod)})";
            case IMethodReferenceOperation mr:
            {
                var m = mr.Method;
                if (Mapping.Origin(m.ContainingType) == TypeOrigin.Stub) ctx.UseExternal(m);
                string owner = Mapping.Bare(m.ContainingType);
                bool ext = Mapping.Origin(m.ContainingType) != TypeOrigin.Generated || ModuleWriter.UsesExternalConvention(m);
                string ps = string.Join(", ", m.Parameters.Select(p => ModuleWriter.ParamTypeFor(m, p)));
                string ret = Mapping.Storage(m.ReturnType);
                string name = Names.Member(m);
                string targs = m.IsGenericMethod ? "<" + string.Join(", ", m.TypeArguments.Select(Mapping.Storage)) + ">" : "";
                if (m.IsStatic)
                {
                    string fn = $"&{owner}::{name}{targs}";
                    if (IsOverloaded(m)) fn = $"static_cast<{ret} (*)({ps})>({fn})";
                    return $"{d}::FromStatic({fn})";
                }
                string mp = $"&{owner}::{name}{targs}";
                if (IsOverloaded(m)) mp = $"static_cast<{ret} ({owner}::*)({ps})>({mp})";
                if (mr.Instance == null || IsThis(mr.Instance))
                {
                    if (type.IsValueType) return Unsupported("delegate to struct method", dc);
                    return $"{d}::BindWeak(this, {mp})";
                }
                string recvType = Mapping.Storage(mr.Instance.Type);
                return $"{d}::Bind({recvType}({Expr(mr.Instance)}), {mp})";
            }
            default:
                return Unsupported("delegate target " + target?.Kind, dc);
        }
    }

    string Lambda(IAnonymousFunctionOperation af, IMethodSymbol invoke)
    {
        var sym = af.Symbol;
        string ps = string.Join(", ", sym.Parameters.Select(p => Mapping.ParamType(p.Type, p.RefKind, false) + " " + LocalName(p)));
        string ret = Mapping.Storage(invoke.ReturnType);
        var code = new Code();
        code.Indent = 1;
        lambdaDepth++;
        Body(af.Body, code);
        lambdaDepth--;
        string capture = staticContext ? "[=]" : "[=, this]";
        return $"{capture}({ps}) mutable -> {ret} {{\n{code}}}";
    }

    // ------------------------------------------------------------------------------------------- conversions

    string Conversion(IConversionOperation c)
    {
        var from = c.Operand.Type;
        var to = c.Type;
        if (c.Operand.ConstantValue.HasValue && c.Operand.ConstantValue.Value == null) return Literals.Of(null, to);
        if (c.IsTryCast)
        {
            string x = Expr(c.Operand);
            if (to.SpecialType == SpecialType.System_String) return $"::cs::ObjAsStr({x})";
            if (Mapping.KindOf(to) == Kind.Ref) return $"::cs::as<{BareOf(to)}>({x})";
            return Unsupported("as to value type", c);
        }
        if (c.Operand is IAnonymousFunctionOperation or IMethodReferenceOperation)
            return Unsupported("conversion of method group", c);
        var cs = c.GetConversion();
        if (cs.IsUserDefined && cs.MethodSymbol != null)
        {
            var m = cs.MethodSymbol;
            if (Mapping.Origin(m.ContainingType) == TypeOrigin.Stub) ctx.UseExternal(m);
            string arg = Expr(c.Operand);
            return $"{Mapping.Bare(m.ContainingType)}::{Names.Member(m)}({arg})";
        }
        return ConvertText(Expr(c.Operand), from, to, c.IsImplicit, c);
    }

    // Class name of a reference type, for cast<>/as<>/is<>.
    static string BareOf(ITypeSymbol t)
    {
        if (t is IArrayTypeSymbol at)
        {
            string el = Mapping.Storage(at.ElementType);
            return at.Rank == 1 ? $"::cs::Array<{el}>" : at.Rank == 2 ? $"::cs::Array2D<{el}>" : $"::cs::Array3D<{el}>";
        }
        if (t is INamedTypeSymbol nt) return t.SpecialType == SpecialType.System_Object ? "::cs::Object" : Mapping.Bare(nt);
        if (t is ITypeParameterSymbol tp) return $"typename {Names.TypeParam(tp)}::element_type";
        return "::cs::Object";
    }

    string ConvertText(string x, ITypeSymbol from, ITypeSymbol to, bool isImplicit, IOperation where)
    {
        if (from == null || to == null) return x;
        if (SymbolEqualityComparer.Default.Equals(from, to)) return x;
        var fk = Mapping.KindOf(from);
        var tk = Mapping.KindOf(to);
        string ts = Mapping.Storage(to);

        if (fk == Kind.TypeParam || tk == Kind.TypeParam)
        {
            if (tk == Kind.TypeParam && fk != Kind.TypeParam)
                return fk == Kind.Ref ? $"::cs::UnboxAny<{ts}>({x})" : $"{ts}({x})";
            if (fk == Kind.TypeParam && tk == Kind.Ref) return $"::cs::BoxAny({x})";
            return x;
        }
        // Nullable<T>
        if (to is INamedTypeSymbol { OriginalDefinition.SpecialType: SpecialType.System_Nullable_T })
            return $"{ts}({x})";
        if (from is INamedTypeSymbol { OriginalDefinition.SpecialType: SpecialType.System_Nullable_T })
        {
            if (tk == Kind.Ref) return $"(({x}).HasValue() ? ::cs::BoxAny(({x}).Value()) : ::cs::Ref<::cs::Object>())";
            return $"{Paren(x)}.Value()";
        }
        if (fk == Kind.String && tk == Kind.Ref && to is INamedTypeSymbol { TypeArguments.Length: 1 } seq &&
            seq.TypeArguments[0].SpecialType == SpecialType.System_Char && IsSequenceInterface(seq))
            return $"{Paren(x)}.ToCharArray()";
        if (fk == Kind.String && tk == Kind.Ref) return $"::cs::StrToObj({x})";
        if (fk == Kind.Ref && tk == Kind.String) return $"::cs::ObjToStr({x})";
        if (tk == Kind.Ref && fk == Kind.Value && to.TypeKind == TypeKind.Interface)
            return $"{ts}(::cs::New<::cs::Box<{Mapping.Storage(from)}>>({x}))";
        if (tk == Kind.Ref && fk is Kind.Scalar or Kind.Value) return $"::cs::box<{Mapping.Storage(from)}>({x})";
        if (fk == Kind.Ref && tk is Kind.Scalar or Kind.Value) return $"::cs::unbox<{ts}>({x})";
        if (fk == Kind.Ref && tk == Kind.Ref)
        {
            if (to.TypeKind == TypeKind.Delegate && from.TypeKind == TypeKind.Delegate) return x;
            if (isImplicit || IsSubtype(from, to)) return x;
            return $"::cs::cast<{BareOf(to)}>({x})";
        }
        if (fk == Kind.Scalar && tk == Kind.Scalar)
        {
            bool fromFloat = from.SpecialType is SpecialType.System_Single or SpecialType.System_Double or SpecialType.System_Decimal;
            bool toFloat = to.SpecialType is SpecialType.System_Single or SpecialType.System_Double or SpecialType.System_Decimal;
            bool toIntegral = !toFloat && to.SpecialType != SpecialType.System_Boolean;
            if (fromFloat && toIntegral)
            {
                if (to.TypeKind == TypeKind.Enum)
                    return $"static_cast<{ts}>(::cs::FloatToInt<{Mapping.Storage(((INamedTypeSymbol)to).EnumUnderlyingType)}>({x}))";
                return $"::cs::FloatToInt<{ts}>({x})";
            }
            if (from is IPointerTypeSymbol || to is IPointerTypeSymbol) return $"reinterpret_cast<{ts}>({x})";
            return $"static_cast<{ts}>({x})";
        }
        if (fk == Kind.Value && tk == Kind.Value) return $"{ts}({x})";
        return Unsupported($"conversion {from.ToDisplayString()} -> {to.ToDisplayString()}", where);
    }

    static bool IsSubtype(ITypeSymbol from, ITypeSymbol to)
    {
        if (to.SpecialType == SpecialType.System_Object) return true;
        for (var t = from; t != null; t = t.BaseType)
            if (SymbolEqualityComparer.Default.Equals(t, to)) return true;
        return from.AllInterfaces.Contains(to as INamedTypeSymbol, SymbolEqualityComparer.Default);
    }

    // ------------------------------------------------------------------------------------------ assignment

    bool ValueUnused(IOperation op) =>
        op.Parent is IExpressionStatementOperation || op.Parent is IObjectOrCollectionInitializerOperation ||
        (op.Parent is IForLoopOperation);

    string Assignment(ISimpleAssignmentOperation a)
    {
        string value = Expr(a.Value);
        if (a.Target is IPropertyReferenceOperation p)
        {
            if (ValueUnused(a)) return PropertySet(p, value);
            string v = Temp("v");
            return $"[&]() {{ {Mapping.Storage(a.Target.Type)} {v} = {value}; {PropertySet(p, v)}; return {v}; }}()";
        }
        string target = Expr(a.Target);
        return $"{target} = {value}";
    }

    string CompoundAssignment(ICompoundAssignmentOperation ca)
    {
        var tt = ca.Target.Type;
        // event/delegate += and -=
        if (tt?.TypeKind == TypeKind.Delegate)
        {
            string d = Mapping.DelegateType((INamedTypeSymbol)tt);
            string fn = ca.OperatorKind == BinaryOperatorKind.Add ? "Combine" : "Remove";
            return AssignWith(ca.Target, cur => $"{d}::{fn}({cur}, {Expr(ca.Value)})", ca);
        }
        if (tt?.SpecialType == SpecialType.System_String && ca.OperatorKind == BinaryOperatorKind.Add)
            return AssignWith(ca.Target, cur => $"::cs::String::Concat({cur}, {Expr(StripBoxing(ca.Value))})", ca);

        bool native = ca.OperatorMethod == null && ca.Target is not IPropertyReferenceOperation &&
                      tt != null && tt.TypeKind != TypeKind.Enum && Mapping.KindOf(tt) == Kind.Scalar &&
                      ca.OperatorKind is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract or BinaryOperatorKind.Multiply
                          or BinaryOperatorKind.And or BinaryOperatorKind.Or or BinaryOperatorKind.ExclusiveOr
                      || (ca.OperatorKind == BinaryOperatorKind.Divide && IsFloat(tt) && ca.Target is not IPropertyReferenceOperation);
        if (tt?.TypeKind == TypeKind.Enum && ca.OperatorKind is BinaryOperatorKind.And or BinaryOperatorKind.Or or BinaryOperatorKind.ExclusiveOr &&
            ca.Target is not IPropertyReferenceOperation)
            native = true;
        if (native)
            return $"{Expr(ca.Target)} {BinaryOpText(ca.OperatorKind)}= {Expr(ca.Value)}";

        var valueType = ca.Value.Type;
        return AssignWith(ca.Target, cur =>
        {
            string r = BinaryCore(ca.OperatorKind, cur, ca.Target.Type, Expr(ca.Value), valueType, ca.Type, ca.OperatorMethod, ca);
            // The result of the operator may be wider (int for byte += int); C# narrows it back.
            return r;
        }, ca, castTo: tt);
    }

    static bool IsFloat(ITypeSymbol t) => t?.SpecialType is SpecialType.System_Single or SpecialType.System_Double;

    // target = f(target), for properties, compound operators and events.
    string AssignWith(IOperation target, Func<string, string> f, IOperation whole, ITypeSymbol castTo = null)
    {
        string Cast(string v) => castTo != null && Mapping.KindOf(castTo) == Kind.Scalar ? $"static_cast<{Mapping.Storage(castTo)}>({v})" : v;
        if (target is IPropertyReferenceOperation p)
        {
            string cur = PropertyGet(p);
            string set = PropertySet(p, Cast(f(cur)));
            if (ValueUnused(whole)) return set;
            return $"[&]() {{ {set}; return {PropertyGet(p)}; }}()";
        }
        string t = Expr(target);
        return $"{t} = {Cast(f(t))}";
    }

    string EventAssignment(IEventAssignmentOperation ea)
    {
        var evType = (INamedTypeSymbol)ea.EventReference.Type;
        if (ea.EventReference is IEventReferenceOperation er && Mapping.Origin(er.Event.ContainingType) == TypeOrigin.Stub) ctx.UseExternal(er.Event);
        string d = Mapping.DelegateType(evType);
        string t = Expr(ea.EventReference);
        return $"{t} = {d}::{(ea.Adds ? "Combine" : "Remove")}({t}, {Expr(ea.HandlerValue)})";
    }

    string Increment(IIncrementOrDecrementOperation inc)
    {
        var tt = inc.Target.Type;
        string op = (inc.Kind == OperationKind.Decrement) ? "--" : "++";
        bool simple = inc.Target is not IPropertyReferenceOperation && tt?.TypeKind != TypeKind.Enum && inc.OperatorMethod == null;
        if (simple)
        {
            string t = Expr(inc.Target);
            return inc.IsPostfix ? $"{t}{op}" : $"{op}{t}";
        }
        if (inc.OperatorMethod != null) return Unsupported("user-defined ++", inc);
        string one = $"static_cast<{Mapping.Storage(tt)}>(1)";
        Func<string, string> step = cur =>
        {
            if (tt.TypeKind == TypeKind.Enum)
            {
                string u = Mapping.Storage(((INamedTypeSymbol)tt).EnumUnderlyingType);
                return $"static_cast<{Mapping.Storage(tt)}>(static_cast<{u}>({cur}) {((inc.Kind == OperationKind.Decrement) ? "-" : "+")} 1)";
            }
            return $"static_cast<{Mapping.Storage(tt)}>({cur} {((inc.Kind == OperationKind.Decrement) ? "-" : "+")} {one})";
        };
        if (ValueUnused(inc) || !inc.IsPostfix) return AssignWith(inc.Target, step, inc);
        // postfix whose value is used
        string v = Temp("old");
        string read = inc.Target is IPropertyReferenceOperation p ? PropertyGet(p) : Expr(inc.Target);
        return $"[&]() {{ auto {v} = {read}; {AssignWith(inc.Target, step, inc.Parent)}; return {v}; }}()";
    }

    // ------------------------------------------------------------------------------------------- operators

    static string BinaryOpText(BinaryOperatorKind k) => k switch
    {
        BinaryOperatorKind.Add => "+",
        BinaryOperatorKind.Subtract => "-",
        BinaryOperatorKind.Multiply => "*",
        BinaryOperatorKind.Divide => "/",
        BinaryOperatorKind.Remainder => "%",
        BinaryOperatorKind.LeftShift => "<<",
        BinaryOperatorKind.RightShift => ">>",
        BinaryOperatorKind.And => "&",
        BinaryOperatorKind.Or => "|",
        BinaryOperatorKind.ExclusiveOr => "^",
        BinaryOperatorKind.ConditionalAnd => "&&",
        BinaryOperatorKind.ConditionalOr => "||",
        BinaryOperatorKind.Equals => "==",
        BinaryOperatorKind.ObjectValueEquals => "==",
        BinaryOperatorKind.NotEquals => "!=",
        BinaryOperatorKind.ObjectValueNotEquals => "!=",
        BinaryOperatorKind.LessThan => "<",
        BinaryOperatorKind.LessThanOrEqual => "<=",
        BinaryOperatorKind.GreaterThan => ">",
        BinaryOperatorKind.GreaterThanOrEqual => ">=",
        _ => "/*?op*/",
    };

    static string OperatorName(BinaryOperatorKind k) => k switch
    {
        BinaryOperatorKind.Add => "op_Addition",
        BinaryOperatorKind.Subtract => "op_Subtraction",
        BinaryOperatorKind.Multiply => "op_Multiply",
        BinaryOperatorKind.Divide => "op_Division",
        BinaryOperatorKind.Remainder => "op_Modulus",
        BinaryOperatorKind.Equals => "op_Equality",
        BinaryOperatorKind.NotEquals => "op_Inequality",
        BinaryOperatorKind.LessThan => "op_LessThan",
        BinaryOperatorKind.GreaterThan => "op_GreaterThan",
        _ => "op_" + k,
    };

    string Binary(IBinaryOperation b)
    {
        if (b.OperatorKind is BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals && b.OperatorMethod == null &&
            IsNull(b.LeftOperand) && !IsNull(b.RightOperand) && !b.IsLifted)
            return $"{Paren(Expr(b.RightOperand))} {(b.OperatorKind == BinaryOperatorKind.Equals ? "==" : "!=")} nullptr";
        // string concatenation chains -> one Concat call
        if (b.OperatorKind == BinaryOperatorKind.Add && b.Type?.SpecialType == SpecialType.System_String && b.OperatorMethod == null)
        {
            var parts = new List<IOperation>();
            Flatten(b, parts);
            return $"::cs::String::Concat({string.Join(", ", parts.Select(p => Expr(StripBoxing(p))))})";
        }
        if (b.IsLifted) return Lifted(b);
        if (b.OperatorKind is BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals && (IsBoxedValue(b.LeftOperand) || IsBoxedValue(b.RightOperand)) &&
            (IsNull(b.LeftOperand) || IsNull(b.RightOperand)))
            return b.OperatorKind == BinaryOperatorKind.Equals ? "false" : "true";
        return BinaryCore(b.OperatorKind, Expr(b.LeftOperand), b.LeftOperand.Type, Expr(b.RightOperand), b.RightOperand.Type,
                          b.Type, b.OperatorMethod, b, b.RightOperand);
    }

    static bool IsNullableT(ITypeSymbol t) => t is INamedTypeSymbol { OriginalDefinition.SpecialType: SpecialType.System_Nullable_T };
    static ITypeSymbol Underlying(ITypeSymbol t) => IsNullableT(t) ? ((INamedTypeSymbol)t).TypeArguments[0] : t;

    // int? + int, int? < int?, ...: null if an operand is null; comparisons are false (== compares HasValue too).
    string Lifted(IBinaryOperation b)
    {
        var lt = b.LeftOperand.Type;
        var rt = b.RightOperand.Type;
        bool ln = IsNullableT(lt), rn = IsNullableT(rt);
        string la = ln ? "a_.Value()" : "a_", rb = rn ? "b_.Value()" : "b_";
        var has = new List<string>();
        if (ln) has.Add("a_.HasValue()");
        if (rn) has.Add("b_.HasValue()");
        string hasAll = has.Count == 0 ? "true" : string.Join(" && ", has);
        string core = BinaryCore(b.OperatorKind, la, Underlying(lt), rb, Underlying(rt), Underlying(b.Type), b.OperatorMethod, b);
        string head = $"auto a_ = {Expr(b.LeftOperand)}; auto b_ = {Expr(b.RightOperand)};";
        string body;
        if (IsNullableT(b.Type))
        {
            string rs = Mapping.Storage(b.Type);
            body = $"return ({hasAll}) ? {rs}({core}) : {rs}();";
        }
        else if (b.OperatorKind is BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals)
        {
            string anyNull = ln && rn ? "a_.HasValue() == b_.HasValue() && (!a_.HasValue() || " + core + ")" : $"({hasAll}) && {core}";
            if (b.OperatorKind == BinaryOperatorKind.NotEquals)
            {
                string eq = BinaryCore(BinaryOperatorKind.Equals, la, Underlying(lt), rb, Underlying(rt), Underlying(b.Type), b.OperatorMethod, b);
                anyNull = ln && rn ? $"!(a_.HasValue() == b_.HasValue() && (!a_.HasValue() || {eq}))" : $"!(({hasAll}) && {eq})";
            }
            body = $"return {anyNull};";
        }
        else body = $"return ({hasAll}) && {core};";
        return $"[&]() {{ {head} {body} }}()";
    }

    static bool IsNull(IOperation o) => o.ConstantValue is { HasValue: true, Value: null };

    static bool IsBoxedValue(IOperation o) =>
        o is IConversionOperation c && c.Operand.Type is { IsValueType: true } vt &&
        vt.OriginalDefinition.SpecialType != SpecialType.System_Nullable_T && Mapping.KindOf(c.Type) == Kind.Ref;

    static void Flatten(IOperation op, List<IOperation> parts)
    {
        if (op is IBinaryOperation { OperatorKind: BinaryOperatorKind.Add, OperatorMethod: null } b && b.Type?.SpecialType == SpecialType.System_String)
        {
            Flatten(b.LeftOperand, parts);
            Flatten(b.RightOperand, parts);
        }
        else parts.Add(op);
    }

    string BinaryCore(BinaryOperatorKind k, string l, ITypeSymbol lt, string r, ITypeSymbol rt, ITypeSymbol resultType,
                      IMethodSymbol opMethod, IOperation where, IOperation rightOp = null)
    {
        if (opMethod != null)
        {
            var owner = opMethod.ContainingType;
            string mn = Mapping.MetadataName(owner);
            if (mn is "System.Delegate" or "System.MulticastDelegate")
            {
                if (r == "nullptr" || l == "nullptr") return $"{Paren(l)} {BinaryOpText(k)} {Paren(r)}";
                string eq = $"{Paren(l)}->Equals({r})";
                return k == BinaryOperatorKind.Equals ? $"::cs::DelegateEquals({l}, {r})" : $"!::cs::DelegateEquals({l}, {r})";
            }
            if (mn == "System.String") return $"{Paren(l)} {BinaryOpText(k)} {Paren(r)}";
            if (Mapping.Origin(owner) == TypeOrigin.Runtime) return $"{Paren(l)} {BinaryOpText(k)} {Paren(r)}";
            if (Mapping.Origin(owner) == TypeOrigin.Stub) ctx.UseExternal(opMethod);
            return $"{Mapping.Bare(owner)}::{opMethod.Name}({l}, {r})";
        }
        bool lEnum = lt?.TypeKind == TypeKind.Enum, rEnum = rt?.TypeKind == TypeKind.Enum;
        if ((lEnum || rEnum) && k is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract)
        {
            string U(string x, ITypeSymbol t) => t?.TypeKind == TypeKind.Enum
                ? $"static_cast<{Mapping.Storage(((INamedTypeSymbol)t).EnumUnderlyingType)}>({x})" : x;
            string e = $"{U(l, lt)} {BinaryOpText(k)} {U(r, rt)}";
            if (resultType?.TypeKind == TypeKind.Enum) return $"static_cast<{Mapping.Storage(resultType)}>({e})";
            return $"static_cast<{Mapping.Storage(resultType)}>({e})";
        }
        bool integral = resultType != null && Mapping.KindOf(resultType) == Kind.Scalar && !IsFloat(resultType) &&
                        resultType.SpecialType != SpecialType.System_Boolean && resultType.TypeKind != TypeKind.Enum;
        switch (k)
        {
            case BinaryOperatorKind.Divide when integral:
                return $"::cs::Div<{Mapping.Storage(resultType)}>({l}, {r})";
            case BinaryOperatorKind.Remainder when integral:
                return $"::cs::Rem<{Mapping.Storage(resultType)}>({l}, {r})";
            case BinaryOperatorKind.Remainder when IsFloat(resultType):
                return $"static_cast<{Mapping.Storage(resultType)}>(std::fmod({l}, {r}))";
            case BinaryOperatorKind.LeftShift:
            case BinaryOperatorKind.RightShift:
            {
                int bits = resultType?.SpecialType is SpecialType.System_Int64 or SpecialType.System_UInt64 ? 64 : 32;
                if (rightOp?.ConstantValue is { HasValue: true, Value: int n } && n >= 0 && n < bits)
                    return $"{Paren(l)} {BinaryOpText(k)} {n}";
                return $"::cs::{(k == BinaryOperatorKind.LeftShift ? "Shl" : "Shr")}({l}, {r})";
            }
            case BinaryOperatorKind.UnsignedRightShift:
            {
                string ty = Mapping.Storage(resultType);
                return $"static_cast<{ty}>(::cs::Shr(static_cast<std::make_unsigned_t<{ty}>>({l}), {r}))";
            }
            case BinaryOperatorKind.And or BinaryOperatorKind.Or or BinaryOperatorKind.ExclusiveOr
                when resultType?.SpecialType == SpecialType.System_Boolean:
                return $"static_cast<bool>({Paren(l)} {BinaryOpText(k)} {Paren(r)})";
            case BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals or BinaryOperatorKind.ObjectValueEquals or BinaryOperatorKind.ObjectValueNotEquals:
            {
                // Reference comparison of a string with an object compares identities.
                bool ls = lt?.SpecialType == SpecialType.System_String, rs = rt?.SpecialType == SpecialType.System_String;
                if (ls != rs && (Mapping.KindOf(lt) == Kind.Ref || Mapping.KindOf(rt) == Kind.Ref) && l != "nullptr" && r != "nullptr")
                {
                    string L = ls ? $"::cs::StrToObj({l})" : l, R = rs ? $"::cs::StrToObj({r})" : r;
                    return $"{(k is BinaryOperatorKind.NotEquals or BinaryOperatorKind.ObjectValueNotEquals ? "!" : "")}::cs::ReferenceEquals({L}, {R})";
                }
                break;
            }
        }
        return $"{Paren(l)} {BinaryOpText(k)} {Paren(r)}";
    }

    string Unary(IUnaryOperation u)
    {
        string x = Expr(u.Operand);
        if (u.OperatorMethod != null)
        {
            var owner = u.OperatorMethod.ContainingType;
            if (Mapping.Origin(owner) == TypeOrigin.Stub) ctx.UseExternal(u.OperatorMethod);
            if (Mapping.Origin(owner) != TypeOrigin.Runtime) return $"{Mapping.Bare(owner)}::{u.OperatorMethod.Name}({x})";
        }
        string t = Mapping.Storage(u.Type);
        return u.OperatorKind switch
        {
            UnaryOperatorKind.Not => "!" + Paren(x),
            UnaryOperatorKind.BitwiseNegation => u.Type?.TypeKind == TypeKind.Enum ? "~" + Paren(x) : $"static_cast<{t}>(~{Paren(x)})",
            UnaryOperatorKind.Minus => IsFloat(u.Type) ? "-" + Paren(x) : $"::cs::WrapNeg<{t}>({x})",
            UnaryOperatorKind.Plus => x,
            _ => Unsupported("unary " + u.OperatorKind, u),
        };
    }

    string Ternary(IConditionalOperation c)
    {
        string cond = Expr(c.Condition);
        string a = Expr(c.WhenTrue), b = Expr(c.WhenFalse);
        var k = Mapping.KindOf(c.Type);
        if (k is Kind.Ref or Kind.String or Kind.Value or Kind.TypeParam)
        {
            string t = Mapping.Storage(c.Type);
            if (!a.StartsWith("throw ")) a = $"{t}({a})";
            if (!b.StartsWith("throw ")) b = $"{t}({b})";
        }
        return $"({cond} ? {a} : {b})";
    }

    string Coalesce(ICoalesceOperation co)
    {
        string t = Mapping.Storage(co.Type);
        string v = Temp("c");
        string a = Expr(co.Value);
        string b = Expr(co.WhenNull);
        if (co.Value.Type is INamedTypeSymbol { OriginalDefinition.SpecialType: SpecialType.System_Nullable_T })
            return $"[&]() -> {t} {{ auto {v} = {a}; return {v}.HasValue() ? {t}({v}.Value()) : {t}({b}); }}()";
        if (b.StartsWith("throw ")) return $"[&]() -> {t} {{ auto {v} = {a}; if ({v} == nullptr) {b}; return {t}({v}); }}()";
        return $"[&]() -> {t} {{ auto {v} = {a}; return {v} != nullptr ? {t}({v}) : {t}({b}); }}()";
    }

    string CoalesceAssignment(ICoalesceAssignmentOperation coa)
    {
        string t = Expr(coa.Target);
        return $"({t} != nullptr ? {t} : ({t} = {Expr(coa.Value)}))";
    }

    string ConditionalAccess(IConditionalAccessOperation ca)
    {
        string v = Temp("ca");
        string recv = Expr(ca.Operation);
        bool nullable = ca.Operation.Type is INamedTypeSymbol { OriginalDefinition.SpecialType: SpecialType.System_Nullable_T };
        conditionalReceivers.Push(nullable ? v + ".Value()" : v);
        string inner = Expr(ca.WhenNotNull);
        conditionalReceivers.Pop();
        string test = nullable ? $"{v}.HasValue()" : $"{v} != nullptr";
        if (ca.Type == null || ca.Type.SpecialType == SpecialType.System_Void || ValueUnused(ca))
            return $"[&]() {{ auto {v} = {recv}; if ({test}) {{ {inner}; }} }}()";
        string t = Mapping.Storage(ca.Type);
        return $"[&]() -> {t} {{ auto {v} = {recv}; return {test} ? {t}({inner}) : {t}(); }}()";
    }

    string IsType(string x, ITypeSymbol from, ITypeSymbol t, bool negated)
    {
        string r;
        if (t.SpecialType == SpecialType.System_String) r = $"::cs::ObjIsStr({x})";
        else if (Mapping.KindOf(t) == Kind.Ref) r = $"::cs::is<{BareOf(t)}>({x})";
        else r = $"::cs::IsBoxed<{Mapping.Storage(t)}>({x})";
        return negated ? "!" + r : r;
    }

    string IsPattern(IIsPatternOperation ip)
    {
        var v = ip.Value;
        bool simple = v is ILocalReferenceOperation or IParameterReferenceOperation or IFieldReferenceOperation { Instance: null or IInstanceReferenceOperation };
        if (simple) return Pattern(ip.Pattern, Expr(v), v.Type, null);
        string s = Temp("s");
        return $"[&]() {{ auto {s} = {Expr(v)}; return {Pattern(ip.Pattern, s, v.Type, null)}; }}()";
    }

    // A pattern tested against `subject` (an lvalue). Declared variables are already hoisted.
    string Pattern(IPatternOperation p, string subject, ITypeSymbol subjectType, Code code)
    {
        switch (p)
        {
            case IConstantPatternOperation cp:
                return Equality(subject, subjectType, cp.Value);
            case IDiscardPatternOperation:
                return "true";
            case INegatedPatternOperation np:
                return "!" + Paren(Pattern(np.Pattern, subject, subjectType, code));
            case IBinaryPatternOperation bp:
                return $"({Pattern(bp.LeftPattern, subject, subjectType, code)} {(bp.OperatorKind == BinaryOperatorKind.Or ? "||" : "&&")} {Pattern(bp.RightPattern, subject, subjectType, code)})";
            case IRelationalPatternOperation rp:
                return $"{subject} {BinaryOpText(rp.OperatorKind)} {Paren(Expr(rp.Value))}";
            case ITypePatternOperation tp:
                return IsType(subject, subjectType, tp.MatchedType, false);
            case IRecursivePatternOperation rp when rp.DeconstructionSubpatterns.Length == 0:
            {
                var t = rp.MatchedType ?? subjectType;
                bool sameType = SymbolEqualityComparer.Default.Equals(t, subjectType);
                var conds = new List<string>();
                string recv;
                if (rp.DeclaredSymbol != null)
                {
                    recv = LocalName(rp.DeclaredSymbol);
                    if (sameType) conds.Add($"(({recv} = {subject}) != nullptr)");
                    else if (Mapping.KindOf(t) == Kind.Ref) conds.Add($"(({recv} = ::cs::as<{BareOf(t)}>({subject})) != nullptr)");
                    else return Unsupported("recursive pattern on a value type", p);
                }
                else if (sameType)
                {
                    recv = subject;
                    if (Mapping.KindOf(t) == Kind.Ref) conds.Add($"({subject} != nullptr)");
                }
                else if (Mapping.KindOf(t) == Kind.Ref)
                {
                    recv = $"::cs::as<{BareOf(t)}>({subject})";
                    conds.Add($"({recv} != nullptr)");
                }
                else return Unsupported("recursive pattern on a value type", p);
                foreach (var sp in rp.PropertySubpatterns)
                {
                    implicitReceivers.Push(recv);
                    string member = Expr(sp.Member);
                    implicitReceivers.Pop();
                    conds.Add(Pattern(sp.Pattern, member, sp.Member.Type, code));
                }
                return conds.Count == 0 ? "true" : "(" + string.Join(" && ", conds) + ")";
            }
            case IDeclarationPatternOperation dp:
            {
                var t = dp.MatchedType ?? subjectType;
                if (dp.DeclaredSymbol == null) return IsType(subject, subjectType, t, false);
                string n = LocalName(dp.DeclaredSymbol);
                if (SymbolEqualityComparer.Default.Equals(t, subjectType) || dp.MatchesNull)
                    return $"(({n} = {subject}), true)";
                if (t.SpecialType == SpecialType.System_String) return $"(({n} = ::cs::ObjAsStr({subject})) != nullptr)";
                if (Mapping.KindOf(t) == Kind.Ref) return $"(({n} = ::cs::as<{BareOf(t)}>({subject})) != nullptr)";
                return $"(::cs::IsBoxed<{Mapping.Storage(t)}>({subject}) && (({n} = ::cs::unbox<{Mapping.Storage(t)}>({subject})), true))";
            }
            default:
                return Unsupported("pattern " + p.Kind, p);
        }
    }

    string SwitchExpression(ISwitchExpressionOperation se)
    {
        string t = Mapping.Storage(se.Type);
        string v = Temp("sw");
        var parts = new List<string> { $"auto {v} = {Expr(se.Value)};" };
        foreach (var arm in se.Arms)
        {
            string cond = Pattern(arm.Pattern, v, se.Value.Type, null);
            if (arm.Guard != null) cond += " && " + Paren(Expr(arm.Guard));
            string val = Expr(arm.Value);
            if (!val.StartsWith("throw ")) val = $"return {t}({val})";
            parts.Add($"if ({cond}) {{ {val}; }}");
        }
        parts.Add("::cs::ThrowInvalidOperation(\"switch expression\");");
        // declared pattern variables live inside the lambda
        var decls = se.Arms.SelectMany(a => a.Locals).Where(l => hoisted.Add(l)).Select(l => $"{Mapping.Storage(l.Type)} {LocalName(l)}{{}};");
        return $"[&]() -> {t} {{ {string.Join(" ", decls.Concat(parts))} }}()";
    }

    string Interpolated(IInterpolatedStringOperation iso)
    {
        var parts = new List<string>();
        foreach (var part in iso.Parts)
        {
            switch (part)
            {
                case IInterpolatedStringTextOperation txt:
                    parts.Add(Expr(txt.Text));
                    break;
                case IInterpolationOperation ip:
                {
                    string e = Expr(StripBoxing(ip.Expression));
                    string fmt = ip.FormatString?.ConstantValue.Value as string;
                    string align = ip.Alignment?.ConstantValue.Value?.ToString();
                    if (fmt == null && align == null) parts.Add(e);
                    else parts.Add($"::cs::String::Format({Literals.Str("{0" + (align != null ? "," + align : "") + (fmt != null ? ":" + fmt : "") + "}")}, {e})");
                    break;
                }
                default:
                    parts.Add(Unsupported("interpolation part", part));
                    break;
            }
        }
        return parts.Count == 0 ? "::cs::String::Empty" : $"::cs::String::Concat({string.Join(", ", parts)})";
    }
}
