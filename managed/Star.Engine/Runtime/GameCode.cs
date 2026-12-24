using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.Loader;
using System.Text.Json;

namespace Star.Runtime;

internal static class GameCode
{
    private const int ManyVersions = 4;

    private static readonly List<WeakReference> Kept = [];
    private static CodeContext? _context;
    private static Dictionary<ulong, ScriptType> _types = [];

    public static IReadOnlyList<Type> Systems { get; private set; } = [];
    public static Type? LoadingScreen { get; private set; }
    public static Assembly? Code => _context?.Version?.Code;

    public static string NameOf(string file)
    {
        var root = _context?.Version?.Code.GetCustomAttributes<AssemblyMetadataAttribute>()
                           .FirstOrDefault(data => data.Key == "Root")?.Value;
        return string.IsNullOrEmpty(root) ? file : Path.GetRelativePath(root, file).Replace('\\', '/');
    }

    public static string? StyleOf(Type type) =>
        _context?.Version?.Code.GetCustomAttributes<AssemblyMetadataAttribute>()
                .FirstOrDefault(data => data.Key == "Razor:" + type.FullName)?.Value is { } file ? file + ".rcss" : null;

    public static bool Owns(Type type) => type.Assembly == _context?.Version?.Code;

    public static ScriptType? Find(ulong id) => _types.GetValueOrDefault(id);

    public static ScriptType? Find(Type type) => _types.Values.FirstOrDefault(script => script.Type == type);

    public static byte[] Load(byte[] code, byte[] symbols)
    {
        ScriptWorld.ForgetShown();
        Loading.CloseScreen();
        Forget(code.Length > 0 ? Swap(code, symbols) : Drop());

        using var text = new MemoryStream();
        using (var json = new Utf8JsonWriter(text))
        {
            json.WriteStartArray();
            foreach (var type in _types.Values.OrderBy(type => type.Name, StringComparer.Ordinal))
                type.Describe(json);
            foreach (var type in (_context?.Version?.Code.GetTypes() ?? []).Where(DataType.IsData).OrderBy(type => type.FullName, StringComparer.Ordinal))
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
                                           !type.IsAssignableTo(typeof(Star.LoadingScreen)) && type.GetConstructor(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, []) != null)
                            .Select(type => new ScriptType(type))
                            .ToDictionary(type => type.Id);

        Systems = assembly.GetTypes()
                          .Where(type => type.IsAssignableTo(typeof(GameSystem)) && !type.IsAbstract && !type.IsGenericTypeDefinition)
                          .OrderBy(type => type.GetCustomAttribute<OrderAttribute>()?.Number ?? 0)
                          .ThenBy(type => type.FullName, StringComparer.Ordinal)
                          .ToArray();
        LoadingScreen = assembly.GetTypes().FirstOrDefault(type => type.IsAssignableTo(typeof(Star.LoadingScreen)) && !type.IsAbstract);
        context.Version = new GameVersion(assembly, symbols);
        if (_context is { Version: { } old })
        {
            var transfer = new StateTransfer(old, context.Version, types);
            var (scripts, systems) = transfer.Move(ScriptWorld.Scripts, ScriptWorld.Systems, Systems);
            ScriptWorld.Replace(scripts, systems, transfer);
        }
        return Use(context, types);
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static WeakReference? Drop()
    {
        ScriptWorld.End();
        Systems = [];
        LoadingScreen = null;
        return Use(null, []);
    }

    private static WeakReference? Use(CodeContext? context, Dictionary<ulong, ScriptType> types)
    {
        var old = _context;
        _context = context;
        _types = types;
        if (old == null)
            return null;
        old.Version = null;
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
        Kept.RemoveAll(context => !context.IsAlive);
        if (old is { IsAlive: true })
            Kept.Add(old);
        if (Kept.Count >= ManyVersions)
            Log.Warning($"{Kept.Count} earlier versions of the code are still in memory. A thread, a timer or an event outside the game holds them");
    }

    private sealed class CodeContext() : AssemblyLoadContext("Game", isCollectible: true)
    {
        public GameVersion? Version { get; set; }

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
