public abstract class Tool : Script
{
    [Property, Tip("Who carries it")] public Entity? Holder;
    [Property, Tip("Goes away while it is not in the hands")] public Entity? Shape;

    protected Hero Hero { get; private set; } = null!;
    protected bool IsHeld { get; private set; }

    private Vector3 _place;
    private float _raised;
    private float _back;

    public void Hold(bool isHeld)
    {
        IsHeld = isHeld;
        if (!isHeld)
            LetGo();
    }

    protected virtual void LetGo() { }

    protected void Recoil(float distance) => _back += distance;

    protected override void OnStart()
    {
        Hero = Holder!.Get<Hero>()!;
        _place = Shape!.Transform.Position;
    }

    protected override void OnLateUpdate()
    {
        _raised += ((IsHeld ? 1 : 0) - _raised) * Math.Min(Time.Delta * 14, 1);
        _back += -_back * Math.Min(Time.Delta * 12, 1);
        Shape!.Transform.Position = _place + new Vector3(0, (_raised - 1) * 0.4f, _back);
        Shape.Transform.Rotation = Quaternion.FromDegrees(_back * 160 + (_raised - 1) * 40, 0);
        Shape.Get<MeshRenderer>()!.Visible = _raised > 0.05f;
    }
}

public sealed class Hands : Script
{
    [Property] public Entity? Glove;
    [Property] public Entity? Pistol;

    public bool HasPistol { get; private set; }
    public Pistol Gun => Pistol!.Get<Pistol>()!;
    public bool IsArmed { get; private set; }

    public void GivePistol()
    {
        HasPistol = true;
        Take(true);
    }

    protected override void OnStart() => Take(false);

    protected override void OnUpdate()
    {
        if (Shift.Now?.IsStopped != false || !HasPistol)
            return;
        if (Input.Pressed(Key.Key1))
            Take(false);
        else if (Input.Pressed(Key.Key2))
            Take(true);
        else if (Input.Pressed("Swap"))
            Take(!IsArmed);
    }

    private void Take(bool isArmed)
    {
        IsArmed = isArmed;
        Glove!.Get<Glove>()!.Hold(!isArmed);
        Gun.Hold(isArmed);
    }
}
