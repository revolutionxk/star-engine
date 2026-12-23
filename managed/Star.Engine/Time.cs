namespace Star;

public static class Time
{
    private static readonly List<(float End, TaskCompletionSource Done)> Waits = [];

    /// <summary>Seconds since the last update, or the length of the step inside OnFixedUpdate.</summary>
    public static float Delta { get; internal set; }

    /// <summary>Seconds since the game started.</summary>
    public static float Now { get; internal set; }

    /// <summary>Use it with await. It counts the time of the game, so it stops while the game is paused.</summary>
    public static Task Wait(float seconds)
    {
        var done = new TaskCompletionSource();
        Waits.Add((Now + seconds, done));
        return done.Task;
    }

    internal static void EndWaits()
    {
        if (Waits.Count == 0)
            return;
        foreach (var wait in Waits.Where(wait => wait.End <= Now).OrderBy(wait => wait.End).ToArray())
        {
            Waits.Remove(wait);
            wait.Done.SetResult();
        }
    }

    internal static void StartOver()
    {
        for (var i = 0; i < Waits.Count; ++i)
            Waits[i] = (Waits[i].End - Now, Waits[i].Done);
        Now = 0;
    }

    internal static void ForgetWaits() => Waits.Clear();
}
