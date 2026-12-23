public sealed class Bomb : Script
{
    [Property, Range(0, 50, 0.1f), Tip("How far it reaches, in meters")] public float Radius = 5;
    [Property, Range(0, 50, 0.1f), Tip("Meters per second it gives to what is close")] public float Force = 10;
    [Property] public Sound? Blast;
    [Property] public Prefab? Effect;
    [Property, Tip("Left on the ground")] public Prefab? Mark;

    protected override void OnCollisionStart(Collision collision)
    {
        if (collision.Other.Get<RigidBody>() is { Motion: RigidBodyMotion.Dynamic })
            Explode();
    }

    public void Explode()
    {
        var center = Transform.WorldPosition;
        foreach (var other in Physics.OverlapSphere(center, Radius, Entity))
        {
            if (other.Get<RigidBody>() is not { } body)
                continue;
            var way = other.Transform.WorldPosition - center;
            body.Velocity += (way.Normalized + Vector3.Up) * Force * Math.Max(1 - way.Length / Radius, 0);
        }
        Blast?.Play(center);
        Effect?.Spawn(center, Quaternion.Identity);
        if (Mark is not null && Physics.Raycast(center, Vector3.Down, Radius, Entity) is { } ground)
            Decal.Place(Mark, ground);
        Entity.Destroy();
    }
}
