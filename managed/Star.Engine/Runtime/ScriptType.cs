using System.Reflection;
using System.Text;
using System.Text.Json;

namespace Star.Runtime;

internal sealed class ScriptProperty
{
    private readonly FieldInfo? _field;
    private readonly PropertyInfo? _property;

    public ScriptProperty(MemberInfo member)
    {
        Member = member;
        _field = member as FieldInfo;
        _property = member as PropertyInfo;
        Kind = Values.KindOf(Type) ?? "";
    }

    public MemberInfo Member { get; }
    public string Name => Member.Name;
    public string Kind { get; }
    public Type Type => _field?.FieldType ?? _property!.PropertyType;
    public bool IsUsable => Kind.Length > 0 && (_field is { IsInitOnly: false } || _property is { CanRead: true, CanWrite: true });

    public void Describe(Utf8JsonWriter json, object owner)
    {
        json.WriteString("name", Name);
        json.WriteString("label", Member.GetCustomAttribute<PropertyAttribute>()?.Title ?? Words(Name));
        json.WriteString("kind", Kind);
        json.WritePropertyName("value");
        Write(json, owner, null);
        if (Member.GetCustomAttribute<TipAttribute>() is { } tip)
            json.WriteString("tip", tip.Text);
        if (Member.GetCustomAttribute<GroupAttribute>() is { } group)
            json.WriteString("group", group.Name);
        if (Member.GetCustomAttribute<RangeAttribute>() is { } range)
        {
            json.WriteStartArray("range");
            json.WriteNumberValue(range.Min);
            json.WriteNumberValue(range.Max);
            json.WriteEndArray();
            if (range.Step > 0)
                json.WriteNumber("step", range.Step);
        }
        if (Type.IsEnum)
        {
            json.WriteStartArray("options");
            foreach (var option in Enum.GetNames(Type))
                json.WriteStringValue(option);
            json.WriteEndArray();
        }
    }

    public void Write(Utf8JsonWriter json, object script, Entity? owner)
    {
        if (Get(script) is { } value)
            Values.Write(json, value, owner);
        else
            json.WriteRawValue(Kind is "prefab" or "sound" ? "{}" : "\"\"");
    }

    public object? Get(object script) => _field != null ? _field.GetValue(script) : _property!.GetValue(script);

    public void Set(object script, object? value)
    {
        if (_field != null)
            _field.SetValue(script, value);
        else
            _property!.SetValue(script, value);
    }

    private static string Words(string name)
    {
        var words = new StringBuilder();
        foreach (var letter in name.TrimStart('_'))
        {
            var starts = char.IsUpper(letter) && words.Length > 0 && !char.IsUpper(words[^1]) && words[^1] != ' ';
            if (starts)
                words.Append(' ');
            words.Append(words.Length == 0 ? char.ToUpperInvariant(letter) : starts ? char.ToLowerInvariant(letter) : letter);
        }
        return words.ToString();
    }
}

internal sealed class ScriptType
{
    private const BindingFlags Members =
        BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;

    public ScriptType(Type type)
    {
        Type = type;
        Name = type.FullName!;
        Id = ComponentIds.Hash(Name);
        Properties = PropertiesOf(type).ToArray();
        HasLoad = Overrides(nameof(Script.OnLoad));
        HasUpdate = Overrides(nameof(Script.OnUpdate));
        HasLateUpdate = Overrides(nameof(Script.OnLateUpdate));
        HasFixedUpdate = Overrides(nameof(Script.OnFixedUpdate));
        HasGizmos = Overrides(nameof(Script.OnDrawGizmos));
        IsScreen = type.IsAssignableTo(typeof(Screen));
    }

    public Type Type { get; }
    public string Name { get; }
    public ulong Id { get; }
    public ScriptProperty[] Properties { get; }
    public bool HasLoad { get; }
    public bool HasUpdate { get; }
    public bool HasLateUpdate { get; }
    public bool HasFixedUpdate { get; }
    public bool HasGizmos { get; }
    public bool IsScreen { get; }
    public NetMember[] Synced => field ??= NetTypes.MembersOf(Type);

    public static bool IsScript(Type type) => type.IsAssignableTo(typeof(Script));

    public Script Create()
    {
        var script = (Script)Activator.CreateInstance(Type, nonPublic: true)!;
        script.Description = this;
        return script;
    }

    public void Describe(Utf8JsonWriter json)
    {
        var initial = Create();
        json.WriteStartObject();
        json.WriteString("name", Name);
        json.WriteBoolean("has_gizmos", HasGizmos);
        json.WriteStartArray("fields");
        foreach (var property in Properties)
        {
            json.WriteStartObject();
            property.Describe(json, initial);
            json.WriteEndObject();
        }
        json.WriteEndArray();
        json.WriteEndObject();
    }

    public byte[] ValuesOf(Script script)
    {
        using var text = new MemoryStream();
        using (var json = new Utf8JsonWriter(text))
        {
            json.WriteStartObject();
            foreach (var property in Properties)
            {
                json.WritePropertyName(property.Name);
                property.Write(json, script, script.Entity);
            }
            json.WriteEndObject();
        }
        return text.ToArray();
    }

    public void ReadValues(JsonElement json, Script script)
    {
        foreach (var property in Properties)
            if (json.TryGetProperty(property.Name, out var saved))
            {
                var value = Values.Read(saved, property.Type, script.Entity);
                if (value != null || !property.Type.IsValueType)
                    property.Set(script, value);
            }
    }

    private bool Overrides(string method) =>
        Type.GetMethod(method, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic)!.DeclaringType !=
        typeof(Script);

    private static IEnumerable<ScriptProperty> PropertiesOf(Type type)
    {
        var chain = new Stack<Type>();
        for (var part = type; part != null && part != typeof(Script); part = part.BaseType)
            chain.Push(part);
        return chain.SelectMany(part => part.GetMembers(Members))
                    .Where(member => member.IsDefined(typeof(PropertyAttribute)))
                    .OrderBy(member => member.DeclaringType == type)
                    .ThenBy(member => member.MetadataToken)
                    .Select(member => new ScriptProperty(member))
                    .Where(property =>
                    {
                        if (!property.IsUsable)
                            Log.Warning($"{type.Name}.{property.Name} cannot be a [Property]. It needs a type such as float, string, Vector3 or an enum, and a setter");
                        return property.IsUsable;
                    });
    }
}
