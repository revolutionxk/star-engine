using System.Text.Json;

namespace Star.Runtime;

internal static class Values
{
    private static readonly Dictionary<Type, string> Kinds = new()
    {
        [typeof(bool)] = "bool",
        [typeof(int)] = "int",
        [typeof(uint)] = "uint",
        [typeof(float)] = "float",
        [typeof(double)] = "double",
        [typeof(string)] = "text",
        [typeof(Vector3)] = "vector3",
        [typeof(Color)] = "color",
        [typeof(Quaternion)] = "rotation",
        [typeof(Entity)] = "entity",
        [typeof(Prefab)] = "prefab",
        [typeof(PrefabId)] = "prefab_id",
        [typeof(Sound)] = "sound",
        [typeof(Vector2)] = "vector2",
        [typeof(Vector4)] = "vector4",
        [typeof(long)] = "long",
        [typeof(ulong)] = "ulong",
        [typeof(short)] = "short",
        [typeof(ushort)] = "ushort",
        [typeof(byte)] = "byte",
        [typeof(sbyte)] = "sbyte",
        [typeof(EntityId)] = "ulong",
    };

    public static string? KindOf(Type type) => type.IsEnum ? type.GetEnumUnderlyingType() == typeof(int) ? "enum" : null : Kinds.GetValueOrDefault(type);

    public static bool IsOfEngine(Type type) => type.Assembly == typeof(Values).Assembly && !type.IsEnum && Kinds.ContainsKey(type);

    public static unsafe void Write(Utf8JsonWriter json, object? value, Entity? owner = null)
    {
        switch (value)
        {
            case bool flag: json.WriteBooleanValue(flag); break;
            case int number: json.WriteNumberValue(number); break;
            case uint number: json.WriteNumberValue(number); break;
            case float number: json.WriteNumberValue(float.IsFinite(number) ? number : 0); break;
            case double number: json.WriteNumberValue(double.IsFinite(number) ? number : 0); break;
            case long or ulong or short or ushort or byte or sbyte: json.WriteRawValue($"{value}"); break;
            case EntityId id: json.WriteNumberValue(id.Value); break;
            case Vector2 v: WriteParts(json, v.X, v.Y); break;
            case Vector3 v: WriteParts(json, v.X, v.Y, v.Z); break;
            case Vector4 v: WriteParts(json, v.X, v.Y, v.Z, v.W); break;
            case Color c: WriteParts(json, c.R, c.G, c.B, c.A); break;
            case Quaternion q: WriteParts(json, q.X, q.Y, q.Z, q.W); break;
            case Entity entity: json.WriteStringValue(Native.TextAt(Native.Functions.EntityPath(owner?.Id ?? 0, entity.Id))); break;
            case Prefab prefab: prefab.Write(json); break;
            case Sound sound: sound.Write(json); break;
            case PrefabId id: (id.Prefab ?? Prefab.Of(id)).Write(json); break;
            default: json.WriteStringValue(value?.ToString() ?? ""); break;
        }
    }

    public static object? Read(JsonElement json, Type type, Entity? owner = null)
    {
        if (type.IsEnum)
            return Enum.TryParse(type, json.GetString(), out var option) ? option : null;
        if (type == typeof(bool)) return json.GetBoolean();
        if (type == typeof(int)) return json.GetInt32();
        if (type == typeof(uint)) return json.GetUInt32();
        if (type == typeof(float)) return json.GetSingle();
        if (type == typeof(double)) return json.GetDouble();
        if (type == typeof(string)) return json.GetString() ?? "";
        if (type == typeof(Vector2)) return new Vector2(Part(json, "x"), Part(json, "y"));
        if (type == typeof(Vector4))
            return new Vector4(Part(json, "x"), Part(json, "y"), Part(json, "z"), Part(json, "w"));
        if (Kinds.ContainsKey(type) && type.IsPrimitive) return json.Deserialize(type);
        if (type == typeof(Vector3)) return new Vector3(Part(json, "x"), Part(json, "y"), Part(json, "z"));
        if (type == typeof(Color))
            return new Color(Part(json, "x"), Part(json, "y"), Part(json, "z"), Part(json, "w"));
        if (type == typeof(Quaternion))
            return new Quaternion(Part(json, "x"), Part(json, "y"), Part(json, "z"), Part(json, "w"));
        if (type == typeof(Prefab)) return Prefab.Read(json);
        if (type == typeof(Sound)) return Sound.Read(json);
        if (type == typeof(EntityId)) return new EntityId(json.GetUInt64());
        if (type == typeof(PrefabId)) return PrefabId.Parse(Prefab.Read(json)?.Uuid ?? "");
        if (type == typeof(Entity))
            return json.GetString() is { Length: > 0 } path ? path[0] == '.' ? owner?.Near(path) : Entity.Find(path) : null;
        return null;
    }

    private static float Part(JsonElement json, string name) =>
        json.TryGetProperty(name, out var part) ? part.GetSingle() : 0;

    private static void WriteParts(Utf8JsonWriter json, params ReadOnlySpan<float> parts)
    {
        ReadOnlySpan<string> names = ["x", "y", "z", "w"];
        json.WriteStartObject();
        for (var i = 0; i < parts.Length; ++i)
            json.WriteNumber(names[i], parts[i]);
        json.WriteEndObject();
    }
}
