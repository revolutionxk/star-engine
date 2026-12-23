using Star.Runtime;

namespace Star;

/// <summary>What the player sees while a scene loads. Write "@inherits LoadingScreen" in a .razor file of the project and the
/// game shows it in place of the standard one, from the moment it opens. It is not added to any scene. OnStart runs when it
/// opens and OnUpdate on every frame.</summary>
public abstract class LoadingScreen : Screen
{
    private static string? _title;
    private static string? _subtitle;

    /// <summary>The name of the game, unless you write another. It goes back to that when the loading ends.</summary>
    public static string Title
    {
        get => _title ?? Loading.GameTitle;
        set => _title = value;
    }

    /// <summary>The title of the OnLoad that is running, unless you write another.</summary>
    public static string Subtitle
    {
        get => _subtitle ?? Steps.FirstOrDefault(step => !step.IsDone && step.Title.Length > 0)?.Title ?? "";
        set => _subtitle = value;
    }

    /// <summary>A picture that fills the screen, such as "/UI/Forest.png".</summary>
    public static string Background { get; set; } = "";

    /// <summary>How much of the scene is ready, from 0 to 1.</summary>
    public static float Progress => Loading.Progress;

    /// <summary>Every OnLoad that the scene waits for.</summary>
    public static IReadOnlyList<LoadingStep> Steps => Loading.Steps;

    /// <summary>True when the scene can start. The screen leaves then, or when CanLeave lets it.</summary>
    public static bool IsReady => Loading.IsReady;

    /// <summary>True while the screen goes away, with the game already running behind it. Good for a class that fades it.</summary>
    public static bool IsLeaving => Loading.IsLeaving;

    /// <summary>The game waits behind the screen until this is true. Good for "press any key".</summary>
    protected internal virtual bool CanLeave => true;

    /// <summary>How long the screen stays after IsLeaving turns true.</summary>
    protected internal virtual float SecondsToLeave => 0.4f;

    internal static void Forget()
    {
        _title = _subtitle = null;
        Background = "";
    }
}
