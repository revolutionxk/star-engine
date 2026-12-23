using System.Text.Json;

namespace Star.Runtime;

internal static class Loading
{
    private static readonly ProblemLog Problems = new();
    private static LoadingScreen? _screen;

    public static string GameTitle { get; private set; } = "";
    public static float Progress { get; private set; }
    public static bool IsReady { get; private set; }
    public static bool IsLeaving { get; private set; }
    public static IReadOnlyList<LoadingStep> Steps { get; private set; } = [];

    public static byte[] Continue(ReadOnlySpan<byte> text)
    {
        var reader = new Utf8JsonReader(text);
        var news = JsonElement.ParseValue(ref reader);
        var isOpen = news.GetProperty("is_open").GetBoolean();
        var left = 0;
        if (news.GetProperty("is_settling").GetBoolean())
        {
            Tell(news);
            left = ScriptWorld.Load();
        }
        Steps = ScriptWorld.Steps;
        GameTitle = news.GetProperty("title").GetString()!;
        IsReady = news.GetProperty("is_ready").GetBoolean();
        IsLeaving = news.GetProperty("is_leaving").GetBoolean();
        var share = news.GetProperty("read_share").GetSingle();
        var done = Steps.Count > 0 ? Steps.Average(step => Math.Clamp(step.Progress, 0, 1)) : IsReady ? 1 : 0;
        Progress = Math.Max(Progress, news.GetProperty("read").GetSingle() * share + done * (1 - share));

        if (isOpen && GameCode.LoadingScreen is { } type)
        {
            Tell(news);
            Show(type);
        }
        return Look(left);
    }

    public static void End()
    {
        CloseScreen();
        Steps = [];
        Progress = 0;
        IsReady = IsLeaving = false;
        LoadingScreen.Forget();
    }

    public static void CloseScreen()
    {
        _screen?.Close();
        _screen = null;
    }

    private static void Tell(JsonElement news)
    {
        Time.Delta = news.GetProperty("delta").GetSingle();
        Time.Now = news.GetProperty("seconds").GetSingle();
    }

    private static void Show(Type type)
    {
        try
        {
            if (_screen == null)
            {
                _screen = (LoadingScreen)Activator.CreateInstance(type, nonPublic: true)!;
                GameServices.FillIn(_screen);
                _screen.OnStart();
            }
            _screen.OnUpdate();
            _screen.Refresh();
            _screen.Raise();
        }
        catch (Exception exception)
        {
            Problems.Write(type.Name, exception);
        }
    }

    private static byte[] Look(int left)
    {
        using var text = new MemoryStream();
        using (var json = new Utf8JsonWriter(text))
        {
            json.WriteStartObject();
            json.WriteNumber("steps_left", left);
            json.WriteString("title", LoadingScreen.Title);
            json.WriteString("subtitle", LoadingScreen.Subtitle);
            json.WriteString("background", LoadingScreen.Background);
            json.WriteNumber("progress", Progress);
            json.WriteBoolean("is_own_screen", GameCode.LoadingScreen != null);
            json.WriteBoolean("can_leave", _screen?.CanLeave ?? true);
            json.WriteNumber("seconds_to_leave", _screen?.SecondsToLeave ?? 0);
            json.WriteEndObject();
        }
        return text.ToArray();
    }
}
