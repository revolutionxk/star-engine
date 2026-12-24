public sealed class Driver : Script
{
    [Property, Tip("The camera")] public Entity? Eyes;
    [Property, Range(2, 30, 0.1f), Tip("Meters from the camera to the car")] public float Distance = 7.5f;
    [Property, Range(0, 10, 0.1f), Tip("Meters above the car")] public float Height = 2.4f;
    [Property, Range(0.5f, 10, 0.1f), Tip("How fast the wheels turn to the side")] public float Handling = 3.5f;

    private Vehicle _car = null!;
    private Vector3 _start;
    private Quaternion _facing;
    private Vector3 _behind;

    protected override void OnStart()
    {
        _car = Entity.Get<Vehicle>()!;
        _start = Transform.WorldPosition;
        _facing = Transform.WorldRotation;
        _behind = -Transform.Forward;
    }

    protected override void OnFixedUpdate()
    {
        var most = 1 / (1 + MathF.Abs(_car.Speed) * 0.05f);
        var wanted = Input.Movement.X * most;
        _car.Steer += Math.Clamp(wanted - _car.Steer, -Handling * Time.Delta, Handling * Time.Delta);
        _car.Throttle = Input.Movement.Y;
        _car.HandBrake = Input.IsDown("Jump") ? 1 : 0;
    }

    protected override void OnUpdate()
    {
        if (!Input.Pressed("Reload"))
            return;
        Transform.WorldPosition = _start;
        Transform.WorldRotation = _facing;
        Entity.Get<RigidBody>()!.Velocity = default;
    }

    protected override void OnLateUpdate()
    {
        if (Eyes == null)
            return;
        var back = -Transform.Forward;
        _behind = Vector3.Lerp(_behind, new Vector3(back.X, 0, back.Z), Math.Min(Time.Delta * 3, 1));
        var place = Transform.WorldPosition;
        Eyes.Transform.WorldPosition = place + _behind.Normalized * Distance + Vector3.Up * Height;
        Eyes.Transform.LookAt(place + Vector3.Up * 0.8f);
    }
}
