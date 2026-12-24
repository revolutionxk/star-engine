using System.Reflection;
using System.Reflection.PortableExecutable;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Emit;
using Microsoft.CodeAnalysis.Text;

namespace Star.Compiler;

internal sealed record CompileRequest(string Name, string Root, string[] Files, string[] References, string[] Generators, string[] Razor, bool IsRelease);

internal sealed record CompileProblem(string File, int Line, int Column, string Code, string Message, bool IsError);

internal sealed record CompileAnswer(byte[] Code, byte[] Symbols, CompileProblem[] Problems);

internal static class CodeCompiler
{
    private const string Usings = """
        global using System;
        global using System.Collections.Generic;
        global using System.Linq;
        global using System.Threading.Tasks;
        global using Star;
        """;

    private static readonly CSharpParseOptions ParseOptions = new(LanguageVersion.Latest);
    private static readonly Dictionary<string, (DateTime Changed, SyntaxTree Tree)> Trees = [];
    private static readonly Dictionary<string, MetadataReference> References = [];
    private static int _version;

    public static CompileAnswer Compile(CompileRequest request)
    {
        lock (Trees)
            return CompileOne(request);
    }

    private static CompileAnswer CompileOne(CompileRequest request)
    {
        var root = request.IsRelease ? "" : request.Root;
        var screens = request.Razor.Length > 0 ? "global using Game;" : "";
        var shared = $"{Usings}\n{screens}\n[assembly: System.Reflection.AssemblyMetadata(\"Root\", {SymbolDisplay.FormatLiteral(root, quote: true)})]";
        var trees = request.Files.Select(file => TreeOf(file, request))
                           .Append(CSharpSyntaxTree.ParseText(shared, ParseOptions));
        var options = new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, allowUnsafe: true,
                                                   optimizationLevel: request.IsRelease ? OptimizationLevel.Release : OptimizationLevel.Debug,
                                                   nullableContextOptions: NullableContextOptions.Annotations);
        var compilation = CSharpCompilation.Create($"{request.Name}.{++_version}", trees, ReferencesOf(request), options);

        var found = new List<Diagnostic>();
        var wrapper = new MemberWrapper(compilation);
        var wrapped = wrapper.Apply();
        found.AddRange(wrapper.Problems);
        var complete = Generators.Run(wrapped, request, ParseOptions, found);

        using var code = new MemoryStream();
        using var symbols = new MemoryStream();
        var format = request.IsRelease ? DebugInformationFormat.PortablePdb : DebugInformationFormat.Embedded;
        var result = complete.Emit(code, request.IsRelease ? symbols : null, options: new EmitOptions(debugInformationFormat: format));
        var isUsable = result.Success && found.All(problem => problem.Severity != DiagnosticSeverity.Error);
        var problems = result.Diagnostics
                             .Concat(found)
                             .Where(problem => problem.Severity >= DiagnosticSeverity.Warning && !problem.IsSuppressed)
                             .OrderByDescending(problem => problem.Severity)
                             .Select(problem => Describe(problem, request.Root))
                             .ToArray();
        if (!isUsable)
            return new([], [], problems);
        return new(code.ToArray(), request.IsRelease ? symbols.ToArray() : SymbolsIn(code), problems);
    }

    private static unsafe byte[] SymbolsIn(MemoryStream code)
    {
        code.Position = 0;
        using var file = new PEReader(code, PEStreamOptions.LeaveOpen);
        var entry = file.ReadDebugDirectory().First(entry => entry.Type == DebugDirectoryEntryType.EmbeddedPortablePdb);
        using var symbols = file.ReadEmbeddedPortablePdbDebugDirectoryData(entry);
        var reader = symbols.GetMetadataReader();
        return new ReadOnlySpan<byte>(reader.MetadataPointer, reader.MetadataLength).ToArray();
    }

    private static SyntaxTree TreeOf(string file, CompileRequest request)
    {
        var changed = File.GetLastWriteTimeUtc(file);
        var name = request.IsRelease ? Path.GetRelativePath(request.Root, file).Replace('\\', '/') : file;
        if (Trees.TryGetValue(name, out var known) && known.Changed == changed)
            return known.Tree;
        var tree = CSharpSyntaxTree.ParseText(SourceText.From(File.ReadAllText(file), Encoding.UTF8), ParseOptions, name);
        Trees[name] = (changed, tree);
        return tree;
    }

    private static IEnumerable<MetadataReference> ReferencesOf(CompileRequest request)
    {
        var runtime = Path.GetDirectoryName(typeof(object).Assembly.Location)!;
        var beside = request.References.SelectMany(file => Directory.GetFiles(Path.GetDirectoryName(file)!, "Microsoft.*.dll"))
                            .Where(file => !Path.GetFileName(file).StartsWith("Microsoft.CodeAnalysis", StringComparison.Ordinal));
        return Directory.GetFiles(runtime, "*.dll").Where(IsManaged).Concat(request.References).Concat(beside).Select(file =>
        {
            if (!References.TryGetValue(file, out var reference))
                References[file] = reference = MetadataReference.CreateFromFile(file);
            return reference;
        });
    }

    private static bool IsManaged(string file)
    {
        if (References.ContainsKey(file))
            return true;
        try
        {
            return AssemblyName.GetAssemblyName(file) != null;
        }
        catch (BadImageFormatException)
        {
            return false;
        }
    }

    private static CompileProblem Describe(Diagnostic problem, string root)
    {
        var place = problem.Location.GetMappedLineSpan();
        var file = Path.IsPathRooted(place.Path) ? Path.GetRelativePath(root, place.Path).Replace('\\', '/') : place.Path ?? "";
        return new(file, place.StartLinePosition.Line + 1, place.StartLinePosition.Character + 1, problem.Id,
                   problem.GetMessage(), problem.Severity == DiagnosticSeverity.Error);
    }
}
