public sealed class Pitcher : Script
{
    [Property] public Entity? Target;
    [Property, Range(1, 60, 0.1f), Tip("Meters per second")] public float Speed = 11;
    [Property, Range(0.1f, 60, 0.1f), Tip("Seconds between them")] public float Every = 2.5f;

    private float _wait = 1.5f;
    private int _next;

    protected override void OnFixedUpdate()
    {
        _wait -= Time.Delta;
        if (_wait > 0 || Target?.Get<Ragdoll>() is not { HasFallen: false } body)
            return;
        _wait = Every;

        var balls = Entity.Children.ToList();
        var ball = balls[_next++ % balls.Count];
        var way = body.Position + Vector3.Up * 0.45f - Transform.WorldPosition;
        var seconds = way.Length / Speed;
        way += (Target.Get<CharacterController>()?.Velocity ?? Vector3.Zero) * seconds;
        ball.Transform.WorldPosition = Transform.WorldPosition;
        ball.Get<RigidBody>()!.Velocity = way / seconds + Vector3.Up * (4.9f * seconds);
    }
}
