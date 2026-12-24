using System.Reflection;

namespace Star.Runtime;

internal sealed class NetMember(MemberInfo member)
{
    public string Name => member.Name;
    public bool IsFromHost { get; } = member.GetCustomAttribute<SyncAttribute>()!.FromHost;
    public Type Type => member is FieldInfo plain ? plain.FieldType : ((PropertyInfo)member).PropertyType;
    public bool IsUsable => NetValue.IsSupported(Type) && member is FieldInfo { IsInitOnly: false } or PropertyInfo { CanRead: true, CanWrite: true };

    public byte[] Pack(Script script)
    {
        using var bytes = new MemoryStream();
        using var writer = new BinaryWriter(bytes);
        NetValue.Write(writer, Type, member is FieldInfo plain ? plain.GetValue(script) : ((PropertyInfo)member).GetValue(script));
        writer.Flush();
        return bytes.ToArray();
    }

    public void Set(Script script, object? value)
    {
        if (member is FieldInfo plain)
            plain.SetValue(script, value);
        else
            ((PropertyInfo)member).SetValue(script, value);
    }
}

internal sealed class NetMethod(ushort number, MethodInfo method)
{
    public ushort Number { get; } = number;
    public MethodInfo Method { get; } = method;
    public Type[] Parameters { get; } = [.. method.GetParameters().Select(parameter => parameter.ParameterType)];
    public RpcAttribute Rpc { get; } = method.GetCustomAttribute<RpcAttribute>()!;

    public bool Takes(object?[] arguments) =>
        arguments.Length == Parameters.Length &&
        Parameters.Zip(arguments).All(pair => pair.Second == null ? !pair.First.IsValueType || Nullable.GetUnderlyingType(pair.First) != null : pair.First.IsInstanceOfType(pair.Second));
}

internal static class NetTypes
{
    private const BindingFlags Members =
        BindingFlags.Static | BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;

    private static WeakReference<Assembly>? _known;
    private static NetMethod[] _methods = [];
    private static uint _layout;

    /// <summary>The same number on two machines whose code can talk to each other.</summary>
    public static uint Layout
    {
        get
        {
            Refresh();
            return _layout;
        }
    }

    public static NetMethod? Find(int number)
    {
        Refresh();
        return number < _methods.Length ? _methods[number] : null;
    }

    public static NetMethod? Find(string type, string name, object?[] arguments)
    {
        Refresh();
        return Array.Find(_methods, method => method.Method.Name == name && NameOf(method.Method.DeclaringType!) == type && method.Takes(arguments));
    }

    public static NetMember[] MembersOf(Type type)
    {
        var found = new List<NetMember>();
        for (var part = type; part != null && part != typeof(Script); part = part.BaseType)
            found.AddRange(part.GetMembers(Members).Where(member => member.IsDefined(typeof(SyncAttribute))).Select(member => new NetMember(member)));
        foreach (var member in found.Where(member => !member.IsUsable))
            Log.Warning($"{type.Name}.{member.Name} cannot be a [Sync]. It needs a setter and a type made of numbers, texts, entities or lists of them");
        return [.. found.Where(member => member.IsUsable).OrderBy(member => member.Name, StringComparer.Ordinal)];
    }

    private static void Refresh()
    {
        var code = GameCode.Code;
        if (code == null || (_known != null && _known.TryGetTarget(out var known) && known == code))
            return;
        _known = new WeakReference<Assembly>(code);
        var types = code.GetTypes().OrderBy(type => type.FullName, StringComparer.Ordinal).ToArray();
        _methods = types.SelectMany(type => type.GetMethods(Members).Where(method => method.IsDefined(typeof(RpcAttribute))).OrderBy(method => method.ToString(), StringComparer.Ordinal))
                        .Select((method, number) => new NetMethod((ushort)number, method))
                        .ToArray();
        foreach (var method in _methods.Where(method => !method.Parameters.All(NetValue.IsSupported)))
            Log.Warning($"{method.Method.DeclaringType!.Name}.{method.Method.Name} is an [Rpc] with an argument that cannot travel. Use numbers, texts, entities or lists of them");
        var words = _methods.Select(method => NameOf(method.Method.DeclaringType!) + method.Method)
                            .Concat(types.Where(ScriptType.IsScript).SelectMany(type => MembersOf(type).Select(member => $"{type.FullName}.{member.Name} {member.Type}")));
        _layout = words.Aggregate(2166136261u, (hash, word) => word.Aggregate(hash, (sum, letter) => (sum ^ letter) * 16777619u));
    }

    private static string NameOf(Type type) => type.FullName!.Replace('+', '.');
}
