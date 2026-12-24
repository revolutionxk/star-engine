public sealed class Friend : Script
{
    [Property, Range(0, 20, 0.1f), Tip("Meters per second")] public float Speed = 6;
    [Property, Range(0, 30, 0.5f), Tip("Meters per second that a ball leaves with")] public float Kick = 9;
    [Property] public Vector3 CameraOffset = new(0, 7, 9);

    [Sync(FromHost = true)] public Color Color { get; set; } = Color.White;
    [Sync] public int Kicks { get; set; }

    private CharacterController _body = null!;
    private float _glow;

    protected override void OnStart() => _body = Entity.Get<CharacterController>()!;

    protected override void OnFixedUpdate()
    {
        if (IsProxy)
            return;
        _body.Walk = new Vector3(Input.Movement.X, 0, -Input.Movement.Y) * Speed;
        if (Input.IsDown("Jump") && _body.OnGround)
            _body.Jump(1.2f);
    }

    protected override void OnUpdate()
    {
        _glow = MathF.Max(_glow - Time.Delta * 3, 0);
        var lamp = Entity.Near("Lamp")!.Get<Light>()!;
        lamp.Color = Color;
        lamp.Intensity = 9 + _glow * 60;
        if (IsProxy)
            return;
        if (Input.Pressed("Attack") && Nearest() is { } ball)
        {
            ++Kicks;
            var way = ball.Transform.WorldPosition - Transform.WorldPosition;
            ball.Fly(new Vector3(way.X, 1.5f, way.Z).Normalized * Kick);
            Shine();
        }
    }

    protected override void OnLateUpdate()
    {
        if (IsProxy || Entity.Find("Main Camera") is not { } eyes)
            return;
        var place = Transform.WorldPosition;
        eyes.Transform.Position = Vector3.Lerp(eyes.Transform.Position, place + CameraOffset, Math.Min(Time.Delta * 6, 1));
        eyes.Transform.LookAt(place + Vector3.Up);
    }

    [Rpc]
    private void Shine() => _glow = 1;

    private SharedBall? Nearest() =>
        Scene.All<SharedBall>().Where(ball => (ball.Transform.WorldPosition - Transform.WorldPosition).Length < 3)
             .MinBy(ball => (ball.Transform.WorldPosition - Transform.WorldPosition).Length);
}
