using System.Text;
using Star.Runtime;

namespace Star;

public static unsafe class Log
{
    public static void Info(object? message) => Write(2, message);

    public static void Warning(object? message) => Write(3, message);

    public static void Error(object? message) => Write(4, message);

    private static void Write(int level, object? message)
    {
        var text = Encoding.UTF8.GetBytes(message?.ToString() ?? "null");
        fixed (byte* start = text)
            Native.Functions.Log(level, start, text.Length);
    }
}
