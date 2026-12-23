public sealed class Fuse : Script
{
    [Property, Range(0, 20, 0.1f), Tip("Meters it falls below the floor before it comes back")] public float Lost = 4;

    private Vector3 _home;

    protected override void OnStart() => _home = Transform.WorldPosition;

    protected override void OnFixedUpdate()
    {
        if (Transform.WorldPosition.Y > -Lost)
            return;
        Transform.WorldPosition = _home;
        Entity.Get<RigidBody>()!.Velocity = Vector3.Zero;
    }
}

public sealed class FuseBox : Script
{
    [Property, Tip("Where the fuses go")] public Entity? Sockets;

    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Get<Fuse>() is not { } || Sockets!.Children.FirstOrDefault(socket => !socket.Has<Light>()) is not { } free)
            return;
        foreach (var glove in Scene.All<Glove>())
            if (glove.Held == other)
                glove.Hold(true);
        other.Destroy();
        var light = free.Add<Light>();
        light.Type = LightType.Point;
        light.Color = new Color(0.2f, 1, 0.45f);
        light.Intensity = 2.5f;
        light.Range = 3;
        free.Get<MeshRenderer>()!.Visible = true;
        Sound.Play("Plug", free.Transform.WorldPosition);
        Shift.Now?.PlugIn();
    }
}
