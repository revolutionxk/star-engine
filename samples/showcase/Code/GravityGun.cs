public sealed class GravityGun : Script
{
    [Property, Range(1, 100, 0.1f), Tip("Meters")] public float Reach = 14;
    [Property, Range(0.5f, 10, 0.05f), Tip("Meters from the eyes to what it holds")] public float Distance = 2.4f;
    [Property, Range(1, 60, 0.1f), Tip("Meters per second")] public float Throw = 17;
    [Property, Range(0, 1000, 1), Tip("For what stands and walks, in newtons for a second")] public float Punch = 260;

    private RigidBody? _held;
    private Quaternion _turn;

    private static Ray Aim => Camera.Main!.MouseRay;

    protected override void OnUpdate()
    {
        if (_held is { IsValid: false })
            _held = null;
        if (Input.Pressed(MouseButton.Right))
            _held = _held == null ? Take() : null;
        if (Input.Pressed(MouseButton.Left))
            Shoot();
    }

    protected override void OnFixedUpdate()
    {
        if (_held is not { IsValid: true })
            return;
        var way = Aim.At(Distance) - _held.Transform.WorldPosition;
        var turn = Camera.Main!.Transform.WorldRotation * _turn * _held.Transform.WorldRotation.Inverse;
        _held.Velocity = way * 12;
        _held.Spin = new Vector3(turn.X, turn.Y, turn.Z) * (turn.W < 0 ? -24 : 24);
    }

    private RigidBody? Take()
    {
        if (Physics.Raycast(Aim, Reach, Entity) is not { } hit || BodyOf(hit.Entity) is not { } body)
            return null;
        _turn = Camera.Main!.Transform.WorldRotation.Inverse * body.Transform.WorldRotation;
        return body;
    }

    private void Shoot()
    {
        var aim = Aim;
        if (_held != null)
            _held.Velocity = aim.Direction * Throw;
        else if (Physics.Raycast(aim, Reach, Entity) is { } hit)
        {
            hit.Entity.Get<Ragdoll>()?.Push(aim.Direction * Punch, hit.Point);
            if (BodyOf(hit.Entity) is { } body)
                body.Velocity += aim.Direction * Throw * 0.7f;
        }
        _held = null;
    }

    private static RigidBody? BodyOf(Entity? entity)
    {
        for (; entity != null; entity = entity.Parent)
            if (entity.Get<RigidBody>() is { } body)
                return body.Motion == RigidBodyMotion.Dynamic ? body : null;
        return null;
    }
}
