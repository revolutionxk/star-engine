using System.Buffers;
using System.Runtime.ExceptionServices;

namespace Star.Runtime;

internal static class ComponentId<T>
{
    public static readonly ulong Value = ComponentIds.Of(typeof(T));
}

internal static class ComponentIds
{
    public static ulong Of(Type type) =>
        Hash(type.IsDefined(typeof(EngineDataAttribute), false)     ? NameInEngine(type)
             : type.Assembly == typeof(IComponent).Assembly         ? type.Name
                                                                    : type.FullName!);

    public static ulong Hash(string name)
    {
        var hash = 0xcbf29ce484222325;
        foreach (var letter in System.Text.Encoding.UTF8.GetBytes(name))
            hash = (hash ^ letter) * 0x100000001b3;
        return hash;
    }

    private static string NameInEngine(Type type) =>
        ((EngineDataAttribute)type.GetCustomAttributes(typeof(EngineDataAttribute), false)[0]).Name;
}

[AttributeUsage(AttributeTargets.Struct)]
internal sealed class EngineDataAttribute(string name) : Attribute
{
    public string Name { get; } = name;
}

internal sealed unsafe class QueryShape(ulong[] with, ulong[] without, int columns)
{
    private readonly Dictionary<(ulong Id, bool IsWanted), QueryShape> _narrower = [];
    private ulong _query;
    private int _revision = -1;

    public static int Revision { get; set; }

    public QueryShape Also(ulong id, bool isWanted)
    {
        if (!_narrower.TryGetValue((id, isWanted), out var shape))
            _narrower[(id, isWanted)] = shape = isWanted ? new([.. with, id], without, columns) : new(with, [.. without, id], columns);
        return shape;
    }

    public int Count()
    {
        using var walk = Walk();
        var count = 0;
        foreach (ref readonly var chunk in walk.Chunks)
            count += chunk.Count;
        return count;
    }

    public QueryWalk Walk()
    {
        if (_revision != Revision)
        {
            fixed (ulong* wanted = with, unwanted = without)
                _query = Native.Functions.QueryFind(wanted, with.Length, unwanted, without.Length);
            _revision = Revision;
        }
        if (_query == 0)
            throw new InvalidOperationException("This query asks for something that is not a component. Is the struct an IComponent with plain values only?");

        var chunks = ArrayPool<RawChunk>.Shared.Rent(16);
        while (true)
        {
            int count;
            fixed (RawChunk* start = chunks)
                count = Native.Functions.QueryChunks(_query, columns, start, chunks.Length);
            if (count <= chunks.Length)
                return new QueryWalk(chunks, count);
            ArrayPool<RawChunk>.Shared.Return(chunks);
            chunks = ArrayPool<RawChunk>.Shared.Rent(count);
        }
    }
}

internal readonly struct QueryWalk : IDisposable
{
    private const int RowsPerPart = 2048;

    private readonly RawChunk[] _chunks;
    private readonly int _count;

    public QueryWalk(RawChunk[] chunks, int count)
    {
        _chunks = chunks;
        _count = count;
        Structure.Lock();
    }

    public ReadOnlySpan<RawChunk> Chunks => _chunks.AsSpan(0, _count);

    public void Split(Action<RawChunk, int, int> work)
    {
        var parts = new List<(int Chunk, int From, int To)>();
        for (var i = 0; i < _count; ++i)
            for (var from = 0; from < _chunks[i].Count; from += RowsPerPart)
                parts.Add((i, from, Math.Min(from + RowsPerPart, _chunks[i].Count)));

        var chunks = _chunks;
        if (parts.Count < 2)
        {
            foreach (var (chunk, from, to) in parts)
                work(chunks[chunk], from, to);
            return;
        }
        try
        {
            Parallel.ForEach(parts, part => work(chunks[part.Chunk], part.From, part.To));
        }
        catch (AggregateException several)
        {
            ExceptionDispatchInfo.Throw(several.InnerExceptions[0]);
        }
    }

    public void Dispose()
    {
        ArrayPool<RawChunk>.Shared.Return(_chunks);
        Structure.Unlock();
    }
}

internal static class Structure
{
    private static readonly Queue<Action> Waiting = [];
    private static int _locks;

    public static void Lock() => ++_locks;

    public static void Unlock()
    {
        if (--_locks > 0)
            return;
        while (Waiting.TryDequeue(out var work))
            work();
    }

    public static void Change()
    {
        if (_locks > 0)
            throw new InvalidOperationException("Entities can't be created, moved, or gain and lose components inside Each. Put it in Later(() => ...)");
    }

    public static void Later(Action work)
    {
        if (_locks > 0)
            Waiting.Enqueue(work);
        else
            work();
    }
}
