public sealed class Walker : Script
{
    [Property, Range(0, 20, 0.1f), Tip("Meters per second")] public float Speed = 4;
    [Property, Range(0, 5, 0.05f), Tip("In meters")] public float JumpHeight = 1;

    private CharacterController _body = null!;
    private bool _wantsToJump;

    protected override void OnStart() => _body = Entity.Get<CharacterController>()!;

    protected override void OnUpdate() => _wantsToJump |= Input.Pressed("Jump");

    protected override void OnFixedUpdate()
    {
        _body.Walk = new Vector3(Input.Movement.X, 0, -Input.Movement.Y) * Speed;
        if (_wantsToJump && _body.OnGround)
            _body.Jump(JumpHeight);
        _wantsToJump = false;
    }
}
