public sealed class Shift : Script
{
    [Property, Range(1, 6, 1)] public int FusesNeeded = 3;
    [Property] public Entity? Gate;
    [Property, Range(0, 10, 0.1f), Tip("Meters")] public float GateHeight = 3.4f;

    private Vector3 _closed;
    private float _open;

    public static Shift? Now { get; private set; }

    public int Fuses { get; private set; }
    public bool HasPower => Fuses >= FusesNeeded;
    public bool HasWon { get; private set; }
    public bool HasLost { get; private set; }
    public bool IsPaused { get; private set; }
    public bool IsStopped => IsPaused || HasWon || HasLost;
    public float Seconds { get; private set; }
    public string Note { get; private set; } = "";
    public float NoteLeft { get; private set; }

    public void Say(string note, float seconds = 5)
    {
        Note = note;
        NoteLeft = seconds;
    }

    public void PlugIn()
    {
        ++Fuses;
        if (!HasPower)
        {
            Say(FusesNeeded - Fuses == 1 ? "One more fuse" : $"{FusesNeeded - Fuses} more fuses");
            return;
        }
        Say("The power is back. The gate is opening. They all heard it", 7);
        TurnOn();
    }

    public void Win()
    {
        if (HasLost)
            return;
        HasWon = true;
        Input.MouseIsLocked = false;
    }

    public void Lose()
    {
        HasLost = true;
        Input.MouseIsLocked = false;
    }

    public void Pause(bool isPaused)
    {
        IsPaused = isPaused;
        Input.MouseIsLocked = !isPaused;
    }

    public static void Again() => Scene.Load("Warehouse");

    protected override void OnStart()
    {
        Now = this;
        _closed = Gate!.Transform.Position;
        Input.MouseIsLocked = true;
        Say("The power is out and the gate is shut. Find three fuses", 8);
    }

    protected override void OnDestroy() => Now = null;

    protected override void OnUpdate()
    {
        NoteLeft -= Time.Delta;
        if (!IsStopped)
            Seconds += Time.Delta;
        if (Input.Pressed("Pause") && !HasWon && !HasLost)
            Pause(!IsPaused);
        if (!HasPower)
            return;
        _open = Math.Min(_open + Time.Delta / 6, 1);
        Gate!.Transform.Position = _closed + Vector3.Up * (GateHeight * _open);
    }

    private async void TurnOn()
    {
        Sound.Play("Power");
        foreach (var lamp in Scene.All<Lamp>().OrderBy(lamp => lamp.Transform.WorldPosition.Z).ToArray())
        {
            lamp.TurnOn();
            await Time.Wait(0.22f);
        }
        Sound.Play("Alarm", Gate!.Transform.WorldPosition);
        foreach (var man in Scene.All<Watchman>())
            man.Alert(Scene.All<Hero>().First().Transform.WorldPosition);
    }
}
