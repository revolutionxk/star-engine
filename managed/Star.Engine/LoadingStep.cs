using Star.Runtime;

namespace Star;

/// <summary>One OnLoad that the game waits for. The loading screen shows its title and how far it is.</summary>
public sealed class LoadingStep
{
    internal static readonly LoadingStep Nothing = new() { IsDone = true, Progress = 1 };

    /// <summary>What is being done, such as "Growing the forest".</summary>
    public string Title { get; set; } = "";

    /// <summary>How much of it is done, from 0 to 1.</summary>
    public float Progress { get; set; }

    public bool IsDone { get; private set; }

    internal async void Follow(Func<LoadingStep, Task> work, ProblemLog problems, string place)
    {
        try
        {
            await work(this);
        }
        catch (Exception exception)
        {
            problems.Write(place, exception);
        }
        Progress = 1;
        IsDone = true;
    }
}
