public sealed class FirstPerson : Script
{
    [Property, Tip("The camera")] public Entity? Eyes;
    [Property, Range(0, 20, 0.1f), Tip("Meters per second")] public float Speed = 4.5f;
    [Property, Range(0, 5, 0.05f), Tip("In meters")] public float JumpHeight = 1;
    [Property, Range(0.01f, 1, 0.01f), Tip("Degrees for each step of the mouse")] public float Sensitivity = 0.12f;

    private CharacterController _body = null!;
    private float _yaw;
    private float _pitch;
    private bool _wantsToJump;

    protected override void OnStart()
    {
        _body = Entity.Get<CharacterController>()!;
        var ahead = Eyes!.Transform.Forward;
        _yaw = MathF.Atan2(-ahead.X, -ahead.Z) * 180 / MathF.PI;
        _pitch = MathF.Asin(Math.Clamp(ahead.Y, -1, 1)) * 180 / MathF.PI;
        Input.MouseIsLocked = true;
    }

    protected override void OnUpdate()
    {
        var turn = Input.MouseDelta * Sensitivity + new Vector2(Input.RightStick.X, -Input.RightStick.Y) * (150 * Time.Delta);
        _yaw -= turn.X;
        _pitch = Math.Clamp(_pitch - turn.Y, -85, 85);
        Eyes!.Transform.WorldRotation = Quaternion.FromDegrees(_pitch, _yaw);
        _wantsToJump |= Input.Pressed("Jump");
    }

    protected override void OnFixedUpdate()
    {
        var pitch = _body.Submerged > 0.6f && MathF.Abs(_pitch) > 15 ? _pitch : 0;
        _body.Walk = Quaternion.FromDegrees(pitch, _yaw) * new Vector3(Input.Movement.X, 0, -Input.Movement.Y) * Speed;
        if (_wantsToJump && (_body.OnGround || _body.Submerged > 0.3f))
            _body.Jump(JumpHeight);
        _wantsToJump = false;
    }
}
