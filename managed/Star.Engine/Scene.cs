using System.Text;
using Star.Runtime;

namespace Star;

public static unsafe partial class Scene
{
    public static IReadOnlyList<Entity> Roots => Entity.ChildrenOf(0);

    /// <summary>Every component of a type in the scene.</summary>
    public static IEnumerable<T> All<T>() where T : Component =>
        ScriptType.IsScript(typeof(T))
            ? ScriptWorld.All<T>()
            : Native.ReadIds((ids, capacity) =>
                                 Native.Functions.EntitiesWith(EngineComponent<T>.Id, (ulong*)ids, capacity))
                    .Select(EngineComponent<T>.Of);

    /// <summary>Runs the work now, or when the current Each ends.</summary>
    public static void Later(Action work) => Structure.Later(work);

    /// <summary>Reads another scene in the background, such as "Assets/Scenes/Level 2.starscene", and opens it when it is
    /// ready. The scene that is open keeps running until then.</summary>
    public static void Load(string name) =>
        Native.WithText(name, (text, size) => Native.Functions.SceneLoad((byte*)text, size));

    /// <summary>Reads what a scene uses in the background and tells if it is all there. Ask again until it is, and then
    /// Add and Load don't stop the game.</summary>
    public static bool Prepare(string name)
    {
        var text = Encoding.UTF8.GetBytes(name);
        fixed (byte* start = text)
            return Native.Functions.ScenePrepare(start, text.Length) != 0;
    }

    /// <summary>True while the scene asked for with Load is being read.</summary>
    public static bool IsLoading => LoadingProgress < 1;

    /// <summary>How much of the scene asked for with Load was read, from 0 to 1.</summary>
    public static float LoadingProgress => Native.Functions.SceneProgress();

    /// <summary>Puts another scene inside this one and returns the entity that holds it. Destroy it to take the scene out.
    /// The camera, the sky and the sun of the scene that is open are kept.</summary>
    public static Entity Add(string name, Vector3 position = default, Quaternion? rotation = null)
    {
        Structure.Change();
        var turn = rotation ?? Quaternion.Identity;
        var text = Encoding.UTF8.GetBytes(name);
        fixed (byte* start = text)
            return Entity.From(Native.Functions.SceneAdd(start, text.Length, &position, &turn)) ??
                   throw new InvalidOperationException($"The scene \"{name}\" was not added");
    }
}

public static unsafe class App
{
    /// <summary>Closes the game. In the editor it goes back to editing.</summary>
    public static void Quit() => Native.Functions.Quit();
}
