using System.Text.Json;
using System.Text.Json.Serialization;
using Star.Runtime;

namespace Star;

/// <summary>What stays after the game closes, such as the progress of the player. Each save has a name and is a file.</summary>
public static unsafe class SaveGame
{
    private const string Data = ".json";
    private const string World = ".starscene";

    public static string Folder => Native.TextAt(Native.Functions.SavesFolder());

    /// <summary>The names of the saves, the last one written first.</summary>
    public static IReadOnlyList<string> All =>
        Directory.Exists(Folder)
            ? new DirectoryInfo(Folder).GetFiles()
                                       .Where(file => file.Extension is Data or World)
                                       .OrderByDescending(file => file.LastWriteTimeUtc)
                                       .Select(file => Path.GetFileNameWithoutExtension(file.Name))
                                       .Distinct()
                                       .ToList()
            : [];

    public static bool Exists(string name) => File.Exists(FileOf(name, Data)) || File.Exists(FileOf(name, World));

    /// <summary>When it was written, or null when there is no save with this name.</summary>
    public static DateTime? TimeOf(string name) =>
        Exists(name) ? new[] { FileOf(name, Data), FileOf(name, World) }.Where(File.Exists).Max(File.GetLastWriteTime) : null;

    /// <summary>Saves a value of any type of yours, such as a record with the level and the coins.</summary>
    public static void Write<T>(string name, T value)
    {
        var file = FileOf(name, Data);
        Directory.CreateDirectory(Folder);
        File.WriteAllBytes(file + ".new", JsonSerializer.SerializeToUtf8Bytes(value, Options()));
        File.Move(file + ".new", file, overwrite: true);
    }

    /// <summary>Reads what Write saved, or returns null when there is nothing or the file is damaged.</summary>
    public static T? Read<T>(string name)
    {
        var file = FileOf(name, Data);
        if (!File.Exists(file))
            return default;
        try
        {
            return JsonSerializer.Deserialize<T>(File.ReadAllBytes(file), Options());
        }
        catch (JsonException exception)
        {
            Log.Error($"The save \"{name}\" is damaged. {exception.Message}");
            return default;
        }
    }

    /// <summary>Saves the whole scene when this step ends: every entity, its components and the properties of its scripts.</summary>
    public static void WriteScene(string name)
    {
        Directory.CreateDirectory(Folder);
        ScriptWorld.SaveLater(FileOf(name, World));
    }

    /// <summary>Goes back to a scene saved with WriteScene when this frame ends. False when there is none.</summary>
    public static bool LoadScene(string name)
    {
        var file = FileOf(name, World);
        if (!File.Exists(file))
            return false;
        Native.WithText(file, (text, size) => Native.Functions.SceneRestore((byte*)text, size));
        return true;
    }

    public static void Delete(string name)
    {
        File.Delete(FileOf(name, Data));
        File.Delete(FileOf(name, World));
    }

    private static string FileOf(string name, string extension) =>
        name.Length > 0 && name.IndexOfAny(Path.GetInvalidFileNameChars()) < 0 && name.IndexOfAny(['/', '\\', ':']) < 0
            ? Path.Combine(Folder, name + extension)
            : throw new ArgumentException($"\"{name}\" can't be the name of a save");

    private static JsonSerializerOptions Options() =>
        new() { IncludeFields = true, WriteIndented = true, Converters = { new JsonStringEnumConverter(), new EngineValues() } };

    private sealed class EngineValues : JsonConverterFactory
    {
        public override bool CanConvert(Type type) => Values.IsOfEngine(type);

        public override JsonConverter CreateConverter(Type type, JsonSerializerOptions options) =>
            (JsonConverter)Activator.CreateInstance(typeof(EngineValue<>).MakeGenericType(type))!;
    }

    private sealed class EngineValue<T> : JsonConverter<T>
    {
        public override T? Read(ref Utf8JsonReader reader, Type type, JsonSerializerOptions options)
        {
            using var document = JsonDocument.ParseValue(ref reader);
            return (T?)Values.Read(document.RootElement, typeof(T));
        }

        public override void Write(Utf8JsonWriter writer, T value, JsonSerializerOptions options) => Values.Write(writer, value);
    }
}
