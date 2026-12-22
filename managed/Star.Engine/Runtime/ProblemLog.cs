using System.Diagnostics;

namespace Star.Runtime;

internal sealed class ProblemLog
{
    private string _last = "";

    public void Write(string where, Exception exception)
    {
        var place = new StackTrace(exception, true).GetFrames().FirstOrDefault(IsInGame);
        var line = place != null ? $" at {GameCode.NameOf(place.GetFileName()!)}:{place.GetFileLineNumber()}" : "";
        var problem = $"{where}: {exception.GetType().Name}: {exception.Message}{line}";
        if (problem == _last)
            return;
        _last = problem;
        Log.Error(problem);
    }

    private static bool IsInGame(StackFrame frame) =>
        frame.GetFileName() != null && frame.GetMethod()?.Module.Assembly != typeof(ProblemLog).Assembly;
}
