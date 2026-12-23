using System.Diagnostics.CodeAnalysis;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Diagnostics;
using Microsoft.CodeAnalysis.Text;

namespace Star.Compiler;

internal sealed class RazorFiles : AnalyzerConfigOptionsProvider
{
    private const string Imports = """
        @using System
        @using System.Collections.Generic
        @using System.Linq
        @using Microsoft.AspNetCore.Components
        @using Microsoft.AspNetCore.Components.Web
        @using Star
        """;

    private readonly string _root;

    private RazorFiles(CompileRequest request)
    {
        _root = request.IsRelease ? "" : request.Root;
        var imports = Path.Combine(_root, "Code", "_Imports.razor");
        Texts = [.. request.Razor.Select(file => new RazorText(PathOf(file, request), File.ReadAllText(file)))];
        if (Texts.All(text => Path.GetFullPath(text.Path) != Path.GetFullPath(imports)))
            Texts = Texts.Add(new RazorText(imports, Imports));
        GlobalOptions = new Options(new()
        {
            ["build_property.RazorLangVersion"] = "Latest",
            ["build_property.RootNamespace"] = "Game",
        });
    }

    public System.Collections.Immutable.ImmutableArray<AdditionalText> Texts { get; }

    public override AnalyzerConfigOptions GlobalOptions { get; }

    public static RazorFiles In(CompileRequest request) => new(request);

    public override AnalyzerConfigOptions GetOptions(SyntaxTree tree) => Options.None;

    public override AnalyzerConfigOptions GetOptions(AdditionalText text) => new Options(new()
    {
        ["build_metadata.AdditionalFiles.TargetPath"] = Convert.ToBase64String(Encoding.UTF8.GetBytes(Path.GetRelativePath(Path.Combine(_root, "Code"), text.Path))),
    });

    public SyntaxTree NameStyles(GeneratorDriverRunResult result, CSharpParseOptions options)
    {
        var names = new StringBuilder();
        var files = Texts.ToLookup(text => Path.GetFileNameWithoutExtension(text.Path), text => text.Path);
        foreach (var tree in result.GeneratedTrees)
            foreach (var type in tree.GetRoot().DescendantNodes(node => node is not ClassDeclarationSyntax).OfType<ClassDeclarationSyntax>())
                foreach (var file in files[type.Identifier.ValueText].Take(1))
                {
                    var space = type.Ancestors().OfType<BaseNamespaceDeclarationSyntax>().FirstOrDefault()?.Name.ToString();
                    var name = space != null ? $"{space}.{type.Identifier.ValueText}" : type.Identifier.ValueText;
                    var path = (_root.Length > 0 ? Path.GetRelativePath(_root, file) : file).Replace('\\', '/');
                    names.AppendLine($"[assembly: System.Reflection.AssemblyMetadata(\"Razor:{name}\", {SymbolDisplay.FormatLiteral(path, quote: true)})]");
                }
        return CSharpSyntaxTree.ParseText(names.ToString(), options);
    }

    private static string PathOf(string file, CompileRequest request) =>
        request.IsRelease ? Path.GetRelativePath(request.Root, file) : file;

    private sealed class RazorText(string path, string text) : AdditionalText
    {
        private readonly SourceText _text = SourceText.From(text, Encoding.UTF8);

        public override string Path { get; } = path;

        public override SourceText GetText(CancellationToken cancellation = default) => _text;
    }

    private sealed class Options(Dictionary<string, string> values) : AnalyzerConfigOptions
    {
        public static readonly Options None = new([]);

        public override bool TryGetValue(string key, [NotNullWhen(true)] out string? value) => values.TryGetValue(key, out value);
    }
}
