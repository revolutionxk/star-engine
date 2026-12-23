public sealed class Player : Script
{
    [Property, Range(0, 20, 0.1f), Tip("Meters per second")] public float Speed = 5;
    [Property, Range(0, 5, 0.1f), Tip("How high a jump goes, in meters")] public float JumpHeight = 1.2f;
    [Property, Range(0, 30, 0.5f), Tip("How fast it reaches its speed")] public float Grip = 12;

    [Announced("coins")] public int Coins { get; set; }

    private RigidBody _body = null!;
    private bool _wantsToJump;

    protected override void OnStart() => _body = Entity.Get<RigidBody>()!;

    protected override void OnUpdate() => _wantsToJump |= Input.Pressed(Key.Space);

    protected override void OnFixedUpdate()
    {
        var velocity = _body.Velocity;
        var wanted = new Vector3(Input.Movement.X, 0, -Input.Movement.Y) * Speed;
        var moved = Vector3.Lerp(velocity.WithY(0), wanted, Grip * Time.Delta);
        if (_wantsToJump && IsOnGround())
        {
            velocity.Y = MathF.Sqrt(2 * 9.81f * JumpHeight);
            Entity.PlaySound("Jump");
        }
        _wantsToJump = false;
        _body.Velocity = moved.WithY(velocity.Y);
    }

    private bool IsOnGround() => Physics.Raycast(Transform.WorldPosition, Vector3.Down, 0.9f, Entity) != null;
}
