public sealed class Maze : Script
{
    [Property, Tip("A piece of wall as long as a room")] public Prefab? Wall;
    [Property, Range(4, 40, 1), Tip("Rooms on each side")] public int Size = 20;
    [Property, Range(1, 5, 0.1f), Tip("Meters")] public float Room = 2;
    [Property, Tip("0 makes another maze every time")] public int Seed;
    [Property, Tip("Goes to the last room")] public Entity? End;
    [Property, Tip("Goes to the first room")] public Entity? Walker;

    private readonly HashSet<(int, int, int, int)> _ways = [];

    protected override async Task OnLoad(LoadingStep step)
    {
        step.Title = "Digging the maze";
        Dig(Seed == 0 ? Random.Shared : new Random(Seed));
        Put(Walker, 0, Size - 1);
        Put(End, Size - 1, 0);

        step.Title = "Raising the walls";
        for (var row = 0; row <= Size; ++row)
        {
            for (var column = 0; column <= Size; ++column)
            {
                if (column < Size && !_ways.Contains((column, row - 1, column, row)))
                    Raise(column, row - 0.5f, 0);
                if (row < Size && !_ways.Contains((column - 1, row, column, row)))
                    Raise(column - 0.5f, row, 90);
            }
            step.Progress = (row + 1f) / (Size + 1);
            await Task.Yield();
        }
    }

    private void Raise(float column, float row, float degrees) =>
        Wall?.Spawn(PlaceOf(column, row).WithY(0.9f), Quaternion.Around(Vector3.Up, degrees), Entity);

    private void Dig(Random dice)
    {
        var seen = new HashSet<(int X, int Y)> { (0, 0) };
        var path = new Stack<(int X, int Y)>([(0, 0)]);
        while (path.TryPeek(out var here))
        {
            (int X, int Y)[] around = [(here.X + 1, here.Y), (here.X - 1, here.Y), (here.X, here.Y + 1), (here.X, here.Y - 1)];
            var next = around.Where(room => room.X >= 0 && room.Y >= 0 && room.X < Size && room.Y < Size && !seen.Contains(room)).ToArray();
            if (next.Length == 0)
            {
                path.Pop();
                continue;
            }
            var chosen = next[dice.Next(next.Length)];
            seen.Add(chosen);
            path.Push(chosen);
            _ways.Add((Math.Min(here.X, chosen.X), Math.Min(here.Y, chosen.Y), Math.Max(here.X, chosen.X), Math.Max(here.Y, chosen.Y)));
        }
    }

    private Vector3 PlaceOf(float column, float row) => new Vector3(column - (Size - 1) / 2f, 0, row - (Size - 1) / 2f) * Room;

    private void Put(Entity? entity, int column, int row)
    {
        if (entity != null)
            entity.Transform.Position = PlaceOf(column, row).WithY(entity.Transform.Position.Y);
    }
}
