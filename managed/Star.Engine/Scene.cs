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

    /// <summary>Opens another scene, such as "Gameplay/Level 2". It is read in the background, and the loading screen covers
    /// the wait if there is one. Without the screen, the scene that is open keeps running until the next one is ready.</summary>
    public static void Load(string name, bool showScreen = true)
    {
        if (Network.IsHost)
            Open(name, showScreen);
        else
            Log.Warning("The host chooses the scene, and everybody goes along");
    }

    internal static void Open(string name, bool showScreen = true) =>
        Native.WithText(name, (text, size) => Native.Functions.SceneLoad((byte*)text, size, showScreen ? (byte)1 : (byte)0));

    /// <summary>True from Load until the new scene starts, so also inside OnLoad.</summary>
    public static bool IsLoading => Native.Functions.SceneIsLoading() != 0;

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

    private static bool IsPrepared(string name)
    {
        var text = Encoding.UTF8.GetBytes(name);
        fixed (byte* start = text)
            return Native.Functions.ScenePrepare(start, text.Length) != 0;
    }
}

public static partial class Scene
{
    private static readonly List<(string Name, TaskCompletionSource Done)> Waits = [];

    /// <summary>Reads what a scene uses in the background, to make Load and Add quick later. Use it with await.</summary>
    public static Task Prepare(string name)
    {
        if (IsPrepared(name))
            return Task.CompletedTask;
        var done = new TaskCompletionSource();
        Waits.Add((name, done));
        return done.Task;
    }

    /// <summary>The same as Add, without stopping the game while the scene is read. Use it with await.</summary>
    public static async Task<Entity> AddAsync(string name, Vector3 position = default, Quaternion? rotation = null)
    {
        await Prepare(name);
        return Add(name, position, rotation);
    }

    internal static void EndWaits()
    {
        if (Waits.Count == 0)
            return;
        foreach (var wait in Waits.Where(wait => IsPrepared(wait.Name)).ToArray())
        {
            Waits.Remove(wait);
            wait.Done.SetResult();
        }
    }

    internal static void ForgetWaits() => Waits.Clear();
}

public static unsafe class App
{
    /// <summary>Closes the game. In the editor it goes back to editing.</summary>
    public static void Quit() => Native.Functions.Quit();
}
