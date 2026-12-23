using System.Text;
using System.Text.Json;
using Star.Runtime;

namespace Star;

/// <summary>A sound of the project: a file such as Jump.ogg, or a .starsound that has several files and says how they play. Make it a [Property] and drop the file on it.</summary>
public sealed unsafe class Sound : IEquatable<Sound>
{
    private readonly byte[] _uuid;
    private readonly byte[] _name;

    private Sound(string name, string uuid)
    {
        Name = name;
        Uuid = uuid;
        _uuid = Encoding.UTF8.GetBytes(uuid + '\0');
        _name = Encoding.UTF8.GetBytes(name + '\0');
    }

    /// <summary>The file, such as "Assets/Sounds/Jump.ogg".</summary>
    public string Name { get; }

    /// <summary>Seconds that it takes at normal speed. Asking for it also loads the sound, so the first play has no wait.</summary>
    public float Length
    {
        get
        {
            fixed (byte* uuid = _uuid, name = _name)
                return Native.Functions.SoundLength(uuid, name);
        }
    }

    /// <summary>Finds a sound in Assets/Sounds by the name of its file, such as "Jump" or "Steps/Grass".</summary>
    public static Sound Find(string name) => new(name, "");

    /// <summary>Plays the same in both ears, for music and menus.</summary>
    public static SoundHandle Play(string name, float volume = 1, float pitch = 1, float fadeIn = 0) =>
        Find(name).Play(volume, pitch, fadeIn);

    /// <summary>Plays at a place in the world.</summary>
    public static SoundHandle Play(string name, Vector3 position, float volume = 1, float pitch = 1, float fadeIn = 0) =>
        Find(name).Play(position, volume, pitch, fadeIn);

    /// <summary>Plays the same in both ears, for music and menus.</summary>
    public SoundHandle Play(float volume = 1, float pitch = 1, float fadeIn = 0) => Start(volume, pitch, fadeIn, null, 0);

    /// <summary>Plays at a place in the world.</summary>
    public SoundHandle Play(Vector3 position, float volume = 1, float pitch = 1, float fadeIn = 0) =>
        Start(volume, pitch, fadeIn, &position, 0);

    /// <summary>Stops every sound, even the ones that KeepsPlaying protects from a change of scene.</summary>
    public static void StopAll(float fadeOut = 0) => Native.Functions.SoundsStop(fadeOut);

    public bool Equals(Sound? other) => other is not null && (Uuid.Length > 0 && other.Uuid.Length > 0 ? Uuid == other.Uuid : Name == other.Name);

    public override bool Equals(object? other) => Equals(other as Sound);

    public override int GetHashCode() => Name.GetHashCode();

    public static bool operator ==(Sound? a, Sound? b) => a?.Equals(b) ?? b is null;

    public static bool operator !=(Sound? a, Sound? b) => !(a == b);

    public override string ToString() => $"the sound \"{(Name.Length > 0 ? Path.GetFileNameWithoutExtension(Name) : Uuid)}\"";

    internal string Uuid { get; }

    internal SoundHandle Start(float volume, float pitch, float fadeIn, Vector3* position, ulong followed)
    {
        fixed (byte* uuid = _uuid, name = _name)
            return new SoundHandle(Native.Functions.SoundPlay(uuid, name, volume, pitch, fadeIn, position, followed));
    }

    internal void GiveTo(ulong entity)
    {
        fixed (byte* uuid = _uuid, name = _name)
            Native.Functions.SetSourceSound(entity, uuid, name);
    }

    internal static Sound? Read(JsonElement json)
    {
        if (json.ValueKind != JsonValueKind.Object || !json.TryGetProperty("sound", out var id))
            return null;
        var name = id.TryGetProperty("name", out var text) ? text.GetString() ?? "" : "";
        var uuid = id.TryGetProperty("uuid", out text) ? text.GetString() ?? "" : "";
        return name.Length + uuid.Length > 0 ? new Sound(name, uuid) : null;
    }

    internal void Write(Utf8JsonWriter json)
    {
        json.WriteStartObject();
        json.WriteStartObject("sound");
        json.WriteString("name", Name);
        if (Uuid.Length > 0)
            json.WriteString("uuid", Uuid);
        json.WriteEndObject();
        json.WriteEndObject();
    }
}

public sealed unsafe partial class Entity
{
    /// <summary>Plays a sound that moves with this entity.</summary>
    public SoundHandle PlaySound(Sound sound, float volume = 1, float pitch = 1, float fadeIn = 0) =>
        sound.Start(volume, pitch, fadeIn, null, Id);

    /// <summary>Plays a sound of Assets/Sounds that moves with this entity.</summary>
    public SoundHandle PlaySound(string name, float volume = 1, float pitch = 1, float fadeIn = 0) =>
        PlaySound(Sound.Find(name), volume, pitch, fadeIn);
}
