public sealed class Glove : Tool
{
    [Property, Range(1, 40, 0.1f), Tip("Meters")] public float Reach = 9;
    [Property, Range(0.5f, 10, 0.05f), Tip("Meters from the eyes to what it holds")] public float Distance = 2;
    [Property, Range(1, 60, 0.1f), Tip("Meters per second")] public float Throw = 15;
    [Property, Range(0, 1000, 1), Tip("For what stands and walks, in newtons for a second")] public float Punch = 230;

    private RigidBody? _held;
    private Ragdoll? _limb;
    private Vector3 _grip;
    private Quaternion _turn;
    private float _wait;

    public bool IsHolding => _held != null || _limb != null;

    public Entity? Held => _held?.Entity;

    public Entity? InReach =>
        !IsHeld || IsHolding || Physics.Raycast(Hero.Aim, Reach, Hero.Entity) is not { } hit ? null :
        hit.Entity.Get<Ragdoll>() != null ? hit.Entity : BodyOf(hit.Entity)?.Entity;

    protected override void LetGo()
    {
        _held = null;
        _limb = null;
    }

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        if (_held is { IsValid: false })
            _held = null;
        if (!IsHeld || Shift.Now?.IsStopped != false)
            return;
        if (Input.Pressed("Aim"))
            Grab();
        if (Input.Pressed("Attack") && _wait <= 0)
            Blast();
    }

    protected override void OnFixedUpdate()
    {
        var goal = Hero.Aim.At(Distance);
        if (_limb != null)
        {
            _grip += Vector3.Lerp(Vector3.Zero, goal - _grip, Math.Min(Time.Delta * 8, 1));
            _limb.Push((goal - _limb.Position) * (260 * Time.Delta) + Vector3.Up * (420 * Time.Delta), _limb.Position);
        }
        if (_held is not { IsValid: true })
            return;
        var way = goal - _held.Transform.WorldPosition;
        if (way.Length > Reach)
        {
            LetGo();
            return;
        }
        var turn = Hero.Eyes!.Transform.WorldRotation * _turn * _held.Transform.WorldRotation.Inverse;
        _held.Velocity = way * 12;
        _held.Spin = new Vector3(turn.X, turn.Y, turn.Z) * (turn.W < 0 ? -20 : 20);
    }

    private void Grab()
    {
        if (IsHolding)
        {
            LetGo();
            return;
        }
        if (Physics.Raycast(Hero.Aim, Reach, Hero.Entity) is not { } hit)
            return;
        if (hit.Entity.Get<Ragdoll>() is { } body)
        {
            if (hit.Entity.Get<Watchman>() is { IsDown: false } man)
                man.Trip(-Hero.Aim.Direction * 120, hit.Point);
            _limb = body;
            _grip = hit.Point;
        }
        else if (BodyOf(hit.Entity) is { } thing)
        {
            _held = thing;
            _turn = Hero.Eyes!.Transform.WorldRotation.Inverse * thing.Transform.WorldRotation;
        }
        if (IsHolding)
            Sound.Play("Hum", 0.4f);
    }

    private void Blast()
    {
        _wait = 0.45f;
        Recoil(0.14f);
        Hero.Kick(1, 0);
        Sound.Play("Blast");
        Watchman.Hear(Hero.Head, 12);
        var way = Hero.Aim.Direction;
        if (_held != null)
            _held.Velocity = way * Throw;
        else if (_limb != null)
            _limb.Push(way * Punch * 2, _limb.Position);
        else
            foreach (var entity in Physics.OverlapSphere(Hero.Aim.At(2.2f), 1.6f, Hero.Entity))
                Shove(entity, way);
        LetGo();
    }

    private void Shove(Entity entity, Vector3 way)
    {
        var place = entity.Transform.WorldPosition;
        if (entity.Get<Watchman>() is { } man)
            man.Shove(way.WithY(0.15f).Normalized * Punch);
        else if (BodyOf(entity) is { } body)
            body.Velocity += (way + (place - Hero.Head).Normalized * 0.4f) * Throw * 0.6f;
    }

    private static RigidBody? BodyOf(Entity? entity)
    {
        for (; entity != null; entity = entity.Parent)
            if (entity.Get<RigidBody>() is { } body)
                return body.Motion == RigidBodyMotion.Dynamic ? body : null;
        return null;
    }
}
