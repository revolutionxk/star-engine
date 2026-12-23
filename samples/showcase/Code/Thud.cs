public sealed class Thud : Script
{
    [Property] public Sound? Hit;
    [Property, Range(0, 30, 0.1f), Tip("Meters per second that sound at full volume")] public float Hard = 7;
    [Property, Range(0, 5, 0.05f), Tip("Slower hits than this are silent, in meters per second")] public float Soft = 0.6f;

    private RigidBody _body = null!;
    private float _speed;

    protected override void OnStart() => _body = Entity.Get<RigidBody>()!;

    protected override void OnFixedUpdate() => _speed = _body.Velocity.Length;

    protected override void OnCollisionStart(Collision collision)
    {
        if (_speed > Soft)
            Hit?.Play(collision.Point, Math.Min(_speed / Hard, 1));
    }
}
