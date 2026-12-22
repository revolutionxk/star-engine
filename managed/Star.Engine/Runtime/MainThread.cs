using System.Collections.Concurrent;

namespace Star.Runtime;

internal sealed class MainThread : SynchronizationContext
{
    private static MainThread _current = new();
    private static int _thread;
    private readonly ConcurrentQueue<(SendOrPostCallback Work, object? State)> _waiting = [];

    public static bool IsHere => Environment.CurrentManagedThreadId == _thread;

    public static void Send(Action work) => _current.Post(_ => work(), null);

    public static void Restart()
    {
        _thread = Environment.CurrentManagedThreadId;
        _current = new MainThread();
        SetSynchronizationContext(_current);
    }

    public static void Continue()
    {
        for (var left = _current._waiting.Count; left > 0 && _current._waiting.TryDequeue(out var next); --left)
            try
            {
                next.Work(next.State);
            }
            catch (Exception exception)
            {
                new ProblemLog().Write("After an await", exception);
            }
    }

    public override void Post(SendOrPostCallback work, object? state)
    {
        if (this == _current)
            _waiting.Enqueue((work, state));
    }

    public override SynchronizationContext CreateCopy() => this;
}
