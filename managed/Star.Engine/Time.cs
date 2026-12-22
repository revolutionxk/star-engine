namespace Star;

public static class Time
{
    /// <summary>Seconds since the last update, or the length of the step inside OnFixedUpdate.</summary>
    public static float Delta { get; internal set; }

    /// <summary>Seconds since the game started.</summary>
    public static float Now { get; internal set; }
}
