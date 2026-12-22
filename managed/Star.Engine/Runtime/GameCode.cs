using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.Loader;
using System.Text.Json;

namespace Star.Runtime;

internal static class GameCode
{
    private static CodeContext? _context;
    private static Dictionary<ulong, ScriptType> _types = [];

    public static IReadOnlyList<Type> Systems { get; private set; } = [];

    public static string NameOf(string file)
    {
        var root = _context?.Code?.GetCustomAttributes<AssemblyMetadataAttribute>()
                           .FirstOrDefault(data => data.Key == "Root")?.Value;
        return string.IsNullOrEmpty(root) ? file : Path.GetRelativePath(root, file).Replace('\\', '/');
    }

    public static string? StyleOf(Type type) =>
        _context?.Code?.GetCustomAttributes<AssemblyMetadataAttribute>()
                .FirstOrDefault(data => data.Key == "Razor:" + type.FullName)?.Value is { } file ? file + ".rcss" : null;

    public static ScriptType? Find(ulong id) => _types.GetValueOrDefault(id);

    public static ScriptType? Find(Type type) => _types.Values.FirstOrDefault(script => script.Type == type);

    public static byte[] Load(byte[] code, byte[] symbols)
    {
        Forget(code.Length > 0 ? Swap(code, symbols) : Drop());

        using var text = new MemoryStream();
        using (var json = new Utf8JsonWriter(text))
        {
            json.WriteStartArray();
            foreach (var type in _types.Values.OrderBy(type => type.Name, StringComparer.Ordinal))
                type.Describe(json);
            foreach (var type in (_context?.Code?.GetTypes() ?? []).Where(DataType.IsData).OrderBy(type => type.FullName, StringComparer.Ordinal))
                new DataType(type).Describe(json);
            json.WriteEndArray();
        }
        return text.ToArray();
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static WeakReference? Swap(byte[] code, byte[] symbols)
    {
        var context = new CodeContext();
        var assembly = context.LoadFromStream(new MemoryStream(code),
                                              symbols.Length > 0 ? new MemoryStream(symbols) : null);
        var types = assembly.GetTypes()
                            .Where(type => ScriptType.IsScript(type) && !type.IsAbstract && !type.IsGenericTypeDefinition &&
                                           type.GetConstructor(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, []) != null)
                            .Select(type => new ScriptType(type))
                            .ToDictionary(type => type.Id);

        Systems = assembly.GetTypes()
                          .Where(type => type.IsAssignableTo(typeof(GameSystem)) && !type.IsAbstract && !type.IsGenericTypeDefinition)
                          .OrderBy(type => type.GetCustomAttribute<OrderAttribute>()?.Number ?? 0)
                          .ThenBy(type => type.FullName, StringComparer.Ordinal)
                          .ToArray();
        if (_context is { Code: { } old })
        {
            var (scripts, systems) = new StateTransfer(old, assembly, types).Move(ScriptWorld.Scripts, ScriptWorld.Systems, Systems);
            ScriptWorld.Replace(scripts, systems);
        }
        context.Code = assembly;
        return Use(context, types);
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static WeakReference? Drop()
    {
        ScriptWorld.End();
        Systems = [];
        return Use(null, []);
    }

    private static WeakReference? Use(CodeContext? context, Dictionary<ulong, ScriptType> types)
    {
        var old = _context;
        _context = context;
        _types = types;
        if (old == null)
            return null;
        old.Code = null;
        old.Unload();
        return new WeakReference(old);
    }

    private static void Forget(WeakReference? old)
    {
        UiRenderer.ForgetTypes();
        for (var i = 0; old is { IsAlive: true } && i < 10; ++i)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
        }
        if (old is { IsAlive: true })
            Log.Warning("The old code is still in memory. A thread, a timer, an unfinished await or an event outside the game holds it");
    }

    private sealed class CodeContext() : AssemblyLoadContext("Game", isCollectible: true)
    {
        public Assembly? Code { get; set; }

        protected override Assembly? Load(AssemblyName name)
        {
            if (name.Name == typeof(Script).Assembly.GetName().Name)
                return typeof(Script).Assembly;
            return name.Name!.StartsWith("Microsoft.", StringComparison.Ordinal)
                       ? GetLoadContext(typeof(Script).Assembly)!.LoadFromAssemblyName(name)
                       : null;
        }
    }
}
