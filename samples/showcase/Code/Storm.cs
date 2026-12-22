public sealed class Storm : Script
{
    [Property, Tip("What falls")] public Prefab? Crate;
    [Property, Range(1, 10, 1)] public int Waves = 5;
    [Property, Range(1, 10, 1)] public int Lives = 3;
    [Property, Range(1, 20, 0.1f), Tip("How far from the middle the crates fall, in meters")] public float Reach = 4;
    [Property, Range(1, 30, 0.1f), Tip("Meters")] public float Height = 8;

    private readonly List<Entity> _fallen = [];
    private TaskCompletionSource? _again;

    public int Wave { get; private set; }
    public int Left { get; private set; }
    public int Countdown { get; private set; }
    public bool IsOver => _again != null;

    public void PlayAgain() => _again?.TrySetResult();

    public void Hurt() => Left = Math.Max(Left - 1, 0);

    protected override async void OnStart()
    {
        while (true)
        {
            await Play();
            _again = new TaskCompletionSource();
            await _again.Task;
            _again = null;
        }
    }

    private async Task Play()
    {
        Left = Lives;
        Wave = 0;
        while (Wave < Waves && Left > 0)
        {
            ++Wave;
            for (Countdown = 3; Countdown > 0; --Countdown)
                await Time.Wait(0.7f);
            for (var i = 0; i < 4 + Wave * 4 && Left > 0; ++i)
            {
                Drop();
                await Time.Wait(1.1f / Wave);
            }
            await Time.Wait(2);
            Clear();
        }
    }

    private void Drop()
    {
        var place = new Vector3(Random.Shared.NextSingle() * 2 - 1, 0, Random.Shared.NextSingle() * 2 - 1) * Reach;
        if (Crate?.Spawn(place + Vector3.Up * Height) is not { } crate)
            return;
        crate.Add<FallingCrate>().Storm = this;
        _fallen.Add(crate);
    }

    private void Clear()
    {
        foreach (var crate in _fallen)
            crate.Destroy();
        _fallen.Clear();
    }
}
