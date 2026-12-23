public sealed class Breakable : Script
{
    [Property, Range(0, 50, 0.1f), Tip("How hard it has to be hit, in meters per second")] public float Speed = 8;
    [Property, Tip("How many pieces on each side")] public Vector3 Pieces = new(2, 2, 2);
    [Property] public Sound? Crack;
    [Property, Tip("Comes out of it")] public Prefab? Inside;

    private bool _isBroken;

    public void Break(Vector3 velocity, Vector3 point)
    {
        if (_isBroken)
            return;
        _isBroken = true;
        Crack?.Play(point);
        Watchman.Hear(point, 11);
        Inside?.Spawn(Transform.WorldPosition);
        var scale = Transform.Scale;
        var share = new Vector3(1 / Pieces.X, 1 / Pieces.Y, 1 / Pieces.Z);
        for (var x = 0; x < Pieces.X; ++x)
            for (var y = 0; y < Pieces.Y; ++y)
                for (var z = 0; z < Pieces.Z; ++z)
                    Split(velocity, point, scale, share, new Vector3(x, y, z));
        Entity.Destroy();
    }

    protected override void OnCollisionStart(Collision collision)
    {
        if (collision.Speed > Speed)
            Break(Entity.Get<RigidBody>() is { Motion: RigidBodyMotion.Dynamic } body ? body.Velocity * 0.6f : -collision.Normal * collision.Speed * 0.4f, collision.Point);
    }

    private void Split(Vector3 velocity, Vector3 point, Vector3 scale, Vector3 share, Vector3 place)
    {
        var side = new Vector3((place.X * 2 + 1) * share.X - 1, (place.Y * 2 + 1) * share.Y - 1, (place.Z * 2 + 1) * share.Z - 1);
        var piece = Entity.Clone();
        piece.Remove<Breakable>();
        piece.Transform.Scale = new Vector3(scale.X * share.X, scale.Y * share.Y, scale.Z * share.Z) * 0.96f;
        piece.Transform.WorldPosition = Transform.WorldPosition + Transform.WorldRotation * new Vector3(side.X * scale.X, side.Y * scale.Y, side.Z * scale.Z);
        var body = piece.Get<RigidBody>()!;
        body.Motion = RigidBodyMotion.Dynamic;
        body.Mass = Math.Max(body.Mass / (Pieces.X * Pieces.Y * Pieces.Z), 0.1f);
        var away = piece.Transform.WorldPosition - point;
        body.Velocity = velocity / (1 + away.Length * 2.5f) + away.Normalized * 1.2f;
        body.Spin = away.Normalized * 6;
        piece.Add<Fades>();
    }
}

public sealed class Fades : Script
{
    [Property, Range(0, 60, 0.5f), Tip("Seconds")] public float After = 14;

    private float _age;

    protected override void OnUpdate()
    {
        _age += Time.Delta;
        if (_age < After)
            return;
        Transform.Scale *= 1 - Math.Min(Time.Delta * 3, 1);
        if (_age > After + 1.5f)
            Entity.Destroy();
    }
}

public sealed class Thud : Script
{
    [Property] public Sound? Hit;
    [Property, Range(0, 30, 0.1f), Tip("Meters per second that sound at full volume")] public float Hard = 7;
    [Property, Range(0, 5, 0.05f), Tip("Slower hits than this are silent, in meters per second")] public float Soft = 0.9f;

    protected override void OnCollisionStart(Collision collision)
    {
        if (collision.Speed < Soft)
            return;
        Hit?.Play(collision.Point, Math.Min(collision.Speed / Hard, 1));
        if (collision.Speed > 3)
            Watchman.Hear(collision.Point, collision.Speed * 1.6f);
    }
}

public sealed class Pickup : Script
{
    [Property, Tip("Leave empty for rounds")] public bool IsPistol;
    [Property, Range(1, 50, 1)] public int Rounds = 6;

    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Get<Hands>() is not { } hands)
            return;
        if (IsPistol)
        {
            hands.GivePistol();
            Shift.Now?.Say("1 and 2 change what is in your hands", 6);
        }
        else
            hands.Gun.Give(Rounds);
        Sound.Play("Reload");
        Entity.Destroy();
    }
}

public sealed class Exit : Script
{
    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Get<Hero>() != null && Shift.Now?.HasPower == true)
            Shift.Now.Win();
    }
}
