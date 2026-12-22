public sealed class Bullet : Script
{
    [Property, Range(0, 50, 0.1f), Tip("Meters per second")] public float Speed = 7;
    [Property, Range(0, 20, 0.1f), Tip("How hard it throws the player back")] public float Kick = 9;
    [Property, Range(0, 10, 0.1f), Tip("Seconds")] public float Life = 3;

    protected override void OnFixedUpdate()
    {
        Transform.Position += Transform.Forward * Speed * Time.Delta;
        Life -= Time.Delta;
        if (Life <= 0)
            Entity.Destroy();
    }

    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Has<Player>())
            other.Get<RigidBody>()!.Velocity += Transform.Forward * Kick + Vector3.Up * Kick * 0.4f;
        if (other.Get<Collider>() is { Trigger: false })
            Entity.Destroy();
    }
}
