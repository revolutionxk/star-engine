using System.Text;
using System.Text.Json;
using Star.Runtime;

namespace Star;

/// <summary>An entity saved in its own file, with its components, scripts and children. Make it a [Property] and drop the file on it.</summary>
public sealed unsafe class Prefab : IEquatable<Prefab>
{
    private static readonly Dictionary<ulong, Prefab> Spawned = [];
    private readonly byte[] _uuid;
    private readonly byte[] _name;

    private Prefab(string name, string uuid)
    {
        Name = name;
        Uuid = uuid;
        _uuid = Encoding.UTF8.GetBytes(uuid + '\0');
        _name = Encoding.UTF8.GetBytes(name + '\0');
    }

    /// <summary>The file, such as "Assets/Prefabs/Bullet.starprefab".</summary>
    public string Name { get; }

    /// <summary>Finds a prefab by the name of its file, such as "Bullet".</summary>
    public static Prefab Find(string name)
    {
        var file = name.EndsWith(".starprefab", StringComparison.Ordinal) ? name : name + ".starprefab";
        return new(file.StartsWith("Assets/", StringComparison.Ordinal) ? file : "Assets/Prefabs/" + file, "");
    }

    /// <summary>Creates a copy in the scene. Its scripts exist at once, and start before their first update.</summary>
    public Entity Spawn(Vector3? position = null, Quaternion? rotation = null, Entity? parent = null)
    {
        Structure.Change();
        var place = position ?? default;
        var turn = rotation ?? default;
        fixed (byte* uuid = _uuid, name = _name)
        {
            var entity = Entity.From(Native.Functions.PrefabSpawn(uuid, name, parent?.Id ?? 0, position.HasValue ? &place : null,
                                                                  rotation.HasValue ? &turn : null)) ??
                         throw new InvalidOperationException($"{this} was not created");
            Spawned[entity.Id] = this;
            return entity;
        }
    }

    /// <summary>Creates a copy and returns one of its scripts or components.</summary>
    public T Spawn<T>(Vector3? position = null, Quaternion? rotation = null, Entity? parent = null) where T : Component
    {
        var entity = Spawn(position, rotation, parent);
        return entity.Get<T>() ?? throw new InvalidOperationException($"{this} has no {typeof(T).Name}");
    }

    public bool Equals(Prefab? other) => other is not null && (Uuid.Length > 0 && other.Uuid.Length > 0 ? Uuid == other.Uuid : Name == other.Name);

    public override bool Equals(object? other) => Equals(other as Prefab);

    public override int GetHashCode() => Name.GetHashCode();

    public static bool operator ==(Prefab? a, Prefab? b) => a?.Equals(b) ?? b is null;

    public static bool operator !=(Prefab? a, Prefab? b) => !(a == b);

    public override string ToString() => $"the prefab \"{(Name.Length > 0 ? Path.GetFileNameWithoutExtension(Name) : Uuid)}\"";

    internal string Uuid { get; }

    internal static Prefab Known(string name, string uuid) => new(name, uuid);

    internal static Prefab? Of(Entity entity) => Spawned.GetValueOrDefault(entity.Id);

    internal static void ForgetSpawned() => Spawned.Clear();

    internal static Prefab Of(PrefabId id) => new("", id.ToString());

    internal static Prefab? Read(JsonElement json)
    {
        if (json.ValueKind != JsonValueKind.Object || !json.TryGetProperty("prefab", out var id))
            return null;
        var name = id.TryGetProperty("name", out var text) ? text.GetString() ?? "" : "";
        var uuid = id.TryGetProperty("uuid", out text) ? text.GetString() ?? "" : "";
        return name.Length + uuid.Length > 0 ? new Prefab(name, uuid) : null;
    }

    internal void Write(Utf8JsonWriter json)
    {
        json.WriteStartObject();
        json.WriteStartObject("prefab");
        json.WriteString("name", Name);
        if (Uuid.Length > 0)
            json.WriteString("uuid", Uuid);
        json.WriteEndObject();
        json.WriteEndObject();
    }
}

/// <summary>A prefab as plain numbers, so that components can hold it.</summary>
public readonly record struct PrefabId(ulong High, ulong Low)
{
    public bool IsNone => High == 0 && Low == 0;

    public Prefab? Prefab => IsNone ? null : Prefab.Of(this);

    /// <summary>Creates a copy in the scene. Inside Each, put it in Later(() => ...).</summary>
    public Entity Spawn(Vector3? position = null, Quaternion? rotation = null, Entity? parent = null) =>
        (Prefab ?? throw new InvalidOperationException("There is no prefab here")).Spawn(position, rotation, parent);

    public override string ToString() => $"{High:x16}{Low:x16}";

    internal static PrefabId Parse(string uuid) =>
        uuid.Length == 32 ? new(Convert.ToUInt64(uuid[..16], 16), Convert.ToUInt64(uuid[16..], 16)) : default;
}
