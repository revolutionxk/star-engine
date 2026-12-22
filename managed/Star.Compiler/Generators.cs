using System.Reflection;
using System.Runtime.Loader;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;

namespace Star.Compiler;

internal static class Generators
{
    private static readonly string Shipped = Path.Combine(Path.GetDirectoryName(typeof(Generators).Assembly.Location)!, "generators");
    private static (string Key, GeneratorDriver? Driver) _kept = ("", null);

    public static Compilation Run(Compilation compilation, IEnumerable<string> files, CSharpParseOptions options, List<Diagnostic> problems)
    {
        var all = (Directory.Exists(Shipped) ? Directory.GetFiles(Shipped, "*.dll") : []).Concat(files).ToArray();
        var key = string.Join('|', all.Select(file => $"{file}:{File.GetLastWriteTimeUtc(file).Ticks}"));
        if (_kept.Key != key)
            _kept = (key, CSharpGeneratorDriver.Create(all.SelectMany(In), parseOptions: options));
        _kept.Driver = _kept.Driver!.RunGeneratorsAndUpdateCompilation(compilation, out var updated, out var found);
        problems.AddRange(found);
        return updated;
    }

    private static IEnumerable<ISourceGenerator> In(string file)
    {
        var context = new GeneratorContext();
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

    private sealed class GeneratorContext() : AssemblyLoadContext("Generator")
    {
        protected override Assembly? Load(AssemblyName name) =>
            GetLoadContext(typeof(GeneratorContext).Assembly)!.Assemblies.FirstOrDefault(assembly => assembly.GetName().Name == name.Name);
    }
}
