using System.Reflection;
using System.Runtime.Loader;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;

namespace Star.Compiler;

internal static class Generators
{
    private static readonly string Shipped = Path.Combine(Path.GetDirectoryName(typeof(Generators).Assembly.Location)!, "generators");
    private static (string Key, GeneratorDriver? Driver) _kept = ("", null);

    public static Compilation Run(Compilation compilation, CompileRequest request, CSharpParseOptions options, List<Diagnostic> problems)
    {
        var razor = request.Razor.Length > 0 ? RazorFiles.In(request) : null;
        var all = FilesIn(Shipped).Concat(request.Generators).Concat(razor != null ? FilesIn(Path.Combine(Shipped, "razor")) : []).ToArray();
        var key = string.Join('|', all.Select(file => $"{file}:{File.GetLastWriteTimeUtc(file).Ticks}"));
        if (_kept.Key != key)
            _kept = (key, CSharpGeneratorDriver.Create(all.SelectMany(In), parseOptions: options));

        var driver = _kept.Driver!;
        if (razor != null)
            driver = driver.ReplaceAdditionalTexts(razor.Texts).WithUpdatedAnalyzerConfigOptions(razor);
        _kept.Driver = driver.RunGeneratorsAndUpdateCompilation(compilation, out var updated, out var found);
        problems.AddRange(found);
        return razor != null ? updated.AddSyntaxTrees(razor.NameStyles(_kept.Driver.GetRunResult(), options)) : updated;
    }

    private static string[] FilesIn(string folder) => Directory.Exists(folder) ? Directory.GetFiles(folder, "*.dll") : [];

    private static IEnumerable<ISourceGenerator> In(string file)
    {
        var context = new GeneratorContext(Path.GetDirectoryName(file)!);
        var types = TypesOf(context.LoadFromStream(new MemoryStream(File.ReadAllBytes(file))));
        foreach (var type in types.Where(type => type.IsDefined(typeof(GeneratorAttribute), false) && !type.IsAbstract))
            switch (Activator.CreateInstance(type))
            {
                case IIncrementalGenerator generator: yield return generator.AsSourceGenerator(); break;
                case ISourceGenerator generator: yield return generator; break;
            }
    }

    private static IEnumerable<Type> TypesOf(Assembly assembly)
    {
        try
        {
            return assembly.GetTypes();
        }
        catch (ReflectionTypeLoadException partly)
        {
            return partly.Types.OfType<Type>();
        }
    }

    private sealed class GeneratorContext(string folder) : AssemblyLoadContext("Generator")
    {
        protected override Assembly? Load(AssemblyName name)
        {
            var shared = GetLoadContext(typeof(GeneratorContext).Assembly)!.Assemblies.FirstOrDefault(assembly => assembly.GetName().Name == name.Name);
            var beside = Path.Combine(folder, name.Name + ".dll");
            return shared ?? (File.Exists(beside) ? LoadFromAssemblyPath(beside) : null);
        }
    }
}
