public sealed class Breakable : Script
{
    [Property, Range(0, 50, 0.1f), Tip("How hard it has to be hit, in meters per second")] public float Speed = 9;
    [Property, Range(0, 20, 0.1f), Tip("Meters per second the pieces fly apart")] public float Burst = 1.5f;

    private bool _isBroken;

    protected override void OnCollisionStart(Collision collision)
    {
        if (_isBroken || collision.Speed < Speed)
            return;
        _isBroken = true;
        var velocity = Entity.Get<RigidBody>()!.Velocity;
        for (var i = 0; i < 8; ++i)
        {
            var side = new Vector3((i & 1) * 2 - 1, (i & 2) - 1, (i & 4) / 2 - 1);
            var scale = Transform.Scale;
            var offset = new Vector3(side.X * scale.X, side.Y * scale.Y, side.Z * scale.Z) * 0.5f;
            var piece = Entity.Clone();
            piece.Remove<Breakable>();
            piece.Transform.Scale = scale * 0.48f;
            piece.Transform.WorldPosition = Transform.WorldPosition + Transform.WorldRotation * offset;
            piece.Get<RigidBody>()!.Mass /= 8;
            piece.Get<RigidBody>()!.Velocity = velocity * 0.6f + Transform.WorldRotation * side * Burst;
        }
        Entity.Destroy();
    }
}
