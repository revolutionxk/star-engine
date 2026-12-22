using System.Collections.Concurrent;

namespace Star.Runtime;

internal sealed class MainThread : SynchronizationContext
{
    private static readonly ConcurrentQueue<(MainThread Owner, SendOrPostCallback Work, object? State)> Waiting = [];
    private static readonly List<WeakReference<MainThread>> Earlier = [];
    private static MainThread _current = new();
    private static int _thread;

    private StateTransfer? _transfer;

    public static bool IsHere => Environment.CurrentManagedThreadId == _thread;

    public static void Send(Action work) => _current.Post(_ => work(), null);

    public static void Restart()
    {
        foreach (var context in EarlierOnes())
            context._transfer = null;
        Earlier.Clear();
        Waiting.Clear();
        Begin();
    }

    public static void HandOver(StateTransfer transfer)
    {
        foreach (var context in EarlierOnes())
            context._transfer?.Extend(transfer);
        Earlier.RemoveAll(context => !context.TryGetTarget(out _));
        _current._transfer = transfer;
        Earlier.Add(new WeakReference<MainThread>(_current));
        Begin();
    }

    public static void Continue()
    {
        for (var left = Waiting.Count; left > 0 && Waiting.TryDequeue(out var next); --left)
            try
            {
                if (next.Owner == _current)
                    next.Work(next.State);
                else
                    next.Owner._transfer?.Continue(next.Work, next.State);
            }
            catch (Exception exception)
            {
                new ProblemLog().Write("After an await", exception);
            }
    }

    public override void Post(SendOrPostCallback work, object? state) => Waiting.Enqueue((this, work, state));

    public override SynchronizationContext CreateCopy() => this;

    private static void Begin()
    {
        _thread = Environment.CurrentManagedThreadId;
        _current = new MainThread();
        SetSynchronizationContext(_current);
    }

    private static IEnumerable<MainThread> EarlierOnes() =>
        Earlier.Select(context => context.TryGetTarget(out var target) ? target : null).OfType<MainThread>();
}
