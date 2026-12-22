using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Text;

namespace Star.Compiler;

internal sealed class MemberWrapper(CSharpCompilation compilation)
{
    private const int WrapMethod = 1;
    private const int WrapPropertyGet = 2;
    private const int WrapPropertySet = 4;
    private const int Static = 8;
    private const int Instance = 16;

    private static readonly DiagnosticDescriptor CannotWrap =
        new("STAR001", "A member cannot be wrapped", "'{0}' can't be wrapped: {1}", "Star", DiagnosticSeverity.Error, true);

    private static readonly SymbolDisplayFormat Full = SymbolDisplayFormat.FullyQualifiedFormat.WithMiscellaneousOptions(
        SymbolDisplayMiscellaneousOptions.UseSpecialTypes | SymbolDisplayMiscellaneousOptions.EscapeKeywordIdentifiers |
        SymbolDisplayMiscellaneousOptions.IncludeNullableReferenceTypeModifier);

    private readonly INamedTypeSymbol? _generator = compilation.GetTypeByMetadataName("Star.CodeGeneratorAttribute");
    private readonly List<Diagnostic> _problems = [];
    private int _count;

    public IReadOnlyList<Diagnostic> Problems => _problems;

    public CSharpCompilation Apply()
    {
        var result = compilation;
        foreach (var tree in compilation.SyntaxTrees)
        {
            var changes = ChangesIn(tree);
            if (changes.Count > 0)
                result = result.ReplaceSyntaxTree(tree, tree.WithChangedText(tree.GetText().WithChanges(changes.OrderBy(change => change.Span.Start))));
        }
        return result;
    }

    private List<TextChange> ChangesIn(SyntaxTree tree)
    {
        var changes = new List<TextChange>();
        var members = tree.GetRoot()
                          .DescendantNodes(node => node is not BlockSyntax)
                          .OfType<MemberDeclarationSyntax>()
                          .Where(member => member.AttributeLists.Count > 0 && member is MethodDeclarationSyntax or PropertyDeclarationSyntax);
        SemanticModel? model = null;
        foreach (var member in members)
        {
            model ??= compilation.GetSemanticModel(tree);
            switch (model.GetDeclaredSymbol(member))
            {
                case IMethodSymbol method when CallbacksOf(method, WrapMethod) is { Count: > 0 } callbacks:
                    Wrap((MethodDeclarationSyntax)member, method, callbacks, changes);
                    break;
                case IPropertySymbol property:
                    Wrap((PropertyDeclarationSyntax)member, property, changes);
                    break;
            }
        }
        return changes;
    }

    private List<string> CallbacksOf(ISymbol member, int kind)
    {
        var place = member.IsStatic ? Static : Instance;
        return member.GetAttributes()
                     .SelectMany(attribute => attribute.AttributeClass?.GetAttributes() ?? [])
                     .Where(rule => SymbolEqualityComparer.Default.Equals(rule.AttributeClass, _generator) && rule.ConstructorArguments.Length == 2)
                     .Where(rule => rule.ConstructorArguments[0].Value is int flags && (flags & kind) != 0 && (flags & place) != 0)
                     .Select(rule => NameOf((string)rule.ConstructorArguments[1].Value!))
                     .ToList();
    }

    private string NameOf(string callback)
    {
        if (callback.LastIndexOf('.') is var dot && dot < 0)
            return callback;
        var type = compilation.GetTypeByMetadataName(callback[..dot]) ??
                   compilation.GetSymbolsWithName(callback[..dot].Split('.')[^1], SymbolFilter.Type).FirstOrDefault();
        return type != null ? type.ToDisplayString(Full) + callback[dot..] : callback;
    }

    private void Wrap(MethodDeclarationSyntax syntax, IMethodSymbol method, List<string> callbacks, List<TextChange> changes)
    {
        SyntaxNode? body = syntax.Body ?? (SyntaxNode?)syntax.ExpressionBody;
        if (body == null)
            return;
        if (method.Parameters.Any(parameter => parameter.RefKind != RefKind.None || parameter.Type.IsRefLikeType) || method.ReturnsByRef || method.ReturnsByRefReadonly)
        {
            Refuse(syntax.Identifier, "it has a ref, out or span in its signature");
            return;
        }
        if (IsStructInstance(method))
        {
            Refuse(syntax.Identifier, "it belongs to a struct");
            return;
        }

        var original = $"{syntax.Identifier.ValueText}__Original{++_count}";
        var types = syntax.TypeParameterList?.ToString() ?? "";
        var names = string.Concat(method.Parameters.Select(parameter => ", @" + parameter.Name));
        var isVoid = method.ReturnsVoid;
        var kind = isVoid ? "global::Star.WrappedMethod" : $"global::Star.WrappedMethod<{method.ReturnType.ToDisplayString(Full)}>";
        var member = MemberOf(method, syntax.Identifier.ValueText, original);
        var call = $"{original}{types}({string.Join(", ", method.Parameters.Select(parameter => "@" + parameter.Name))})";
        foreach (var callback in Enumerable.Reverse(callbacks))
            call = $"{callback}(new {kind}({member.Value}, () => {call}){names})";

        var modifiers = new StringBuilder("private ");
        foreach (var modifier in syntax.Modifiers.Where(token => token.Kind() is SyntaxKind.StaticKeyword or SyntaxKind.UnsafeKeyword or SyntaxKind.AsyncKeyword))
            modifiers.Append(modifier.ValueText).Append(' ');
        var parameters = string.Join(", ", method.Parameters.Select(parameter => $"{parameter.Type.ToDisplayString(Full)} @{parameter.Name}"));
        var rules = string.Join(" ", syntax.ConstraintClauses.Select(clause => OnOneLine(clause)));
        var returns = isVoid ? "void" : method.ReturnType.ToDisplayString(Full);
        Insert(changes, body.SpanStart, $"=> {call}; {member.Field} {modifiers}{returns} {original}{types}({parameters}) {rules} ");
        foreach (var modifier in syntax.Modifiers.Where(token => token.IsKind(SyntaxKind.AsyncKeyword)))
            changes.Add(new TextChange(modifier.Span, ""));
    }

    private void Wrap(PropertyDeclarationSyntax syntax, IPropertySymbol property, List<TextChange> changes)
    {
        var getters = CallbacksOf(property, WrapPropertyGet);
        var setters = CallbacksOf(property, WrapPropertySet);
        if (getters.Count + setters.Count == 0)
            return;
        if (IsStructInstance(property) || property.ReturnsByRef || property.ReturnsByRefReadonly)
        {
            Refuse(syntax.Identifier, property.ReturnsByRef || property.ReturnsByRefReadonly ? "it returns a ref" : "it belongs to a struct");
            return;
        }

        var type = property.Type.ToDisplayString(Full);
        var member = MemberOf(property, syntax.Identifier.ValueText, $"{syntax.Identifier.ValueText}__Original{++_count}");
        string Get(string value) => getters.AsEnumerable().Reverse().Aggregate(
            value, (inner, callback) => $"{callback}(new global::Star.WrappedPropertyGet<{type}>({member.Value}, {inner}))");
        string Set(string setter)
        {
            for (var i = setters.Count - 1; i >= 0; --i)
            {
                var value = i == 0 ? "value" : $"value{i}__";
                var call = $"{setters[i]}(new global::Star.WrappedPropertySet<{type}>({member.Value}, {value}, {setter}))";
                setter = i == 0 ? call : $"{value} => {call}";
            }
            return setter;
        }

        var isWrapped = false;
        if (syntax.ExpressionBody is { } expression && getters.Count > 0)
        {
            Insert(changes, expression.SpanStart, $"{{ get {{ return {Get("Original__()")}; {type} Original__() ");
            Insert(changes, syntax.SemicolonToken.Span.End, " } }");
            isWrapped = true;
        }
        foreach (var accessor in syntax.AccessorList?.Accessors ?? [])
        {
            var isGetter = accessor.IsKind(SyntaxKind.GetAccessorDeclaration);
            if (isGetter ? getters.Count == 0 : setters.Count == 0 || !accessor.IsKind(SyntaxKind.SetAccessorDeclaration))
                continue;
            isWrapped = true;
            SyntaxNode? body = accessor.Body ?? (SyntaxNode?)accessor.ExpressionBody;
            if (body == null)
            {
                changes.Add(new TextChange(accessor.SemicolonToken.Span, isGetter ? $" => {Get("field")};" : $" => {Set("changed__ => field = changed__")};"));
                continue;
            }
            Insert(changes, body.SpanStart, isGetter ? $"{{ return {Get("Original__()")}; {type} Original__() " : $"{{ {Set("Original__")}; void Original__({type} value) ");
            Insert(changes, accessor.Span.End, " }");
        }
        if (isWrapped)
            Insert(changes, syntax.Span.End, " " + member.Field);
    }

    private static (string Value, string Field) MemberOf(ISymbol member, string name, string unique)
    {
        var owner = member.ContainingType;
        var full = owner.ToDisplayString(Full);
        var plain = owner.ToDisplayString(SymbolDisplayFormat.CSharpErrorMessageFormat);
        return ($"new global::Star.WrappedMember({(member.IsStatic ? "null" : "this")}, \"{plain}\", \"{name}\", {unique}__Attributes)",
                $"private static readonly global::System.Attribute[] {unique}__Attributes = global::Star.WrappedMember.AttributesOf(typeof({full}), \"{name}\");");
    }

    private static bool IsStructInstance(ISymbol member) => member is { IsStatic: false, ContainingType.IsValueType: true };

    private static void Insert(List<TextChange> changes, int position, string text) => changes.Add(new TextChange(new TextSpan(position, 0), text));

    private static string OnOneLine(SyntaxNode node) => node.NormalizeWhitespace("", " ").ToString();

    private void Refuse(SyntaxToken member, string reason) => _problems.Add(Diagnostic.Create(CannotWrap, member.GetLocation(), member.ValueText, reason));
}
