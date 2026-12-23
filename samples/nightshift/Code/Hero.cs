public sealed class Hero : Script
{
    [Property, Tip("The camera")] public Entity? Eyes;
    [Property] public Entity? Torch;
    [Property, Group("Walking"), Range(0, 20, 0.1f), Tip("Meters per second")] public float Speed = 3.2f;
    [Property, Group("Walking"), Range(0, 20, 0.1f), Tip("Meters per second")] public float RunSpeed = 5.6f;
    [Property, Group("Walking"), Range(0, 5, 0.05f), Tip("In meters")] public float JumpHeight = 0.8f;
    [Property, Group("Looking"), Range(0.01f, 1, 0.01f), Tip("Degrees for each step of the mouse")] public float Sensitivity = 0.1f;
    [Property, Group("Looking"), Range(0, 0.2f, 0.005f), Tip("Meters the head goes up and down")] public float Bob = 0.035f;
    [Property, Group("Sounds")] public Sound? Step;
    [Property, Group("Sounds")] public Sound? Pain;

    private CharacterController _body = null!;
    private float _eyeHeight;
    private float _yaw;
    private float _pitch;
    private float _walked;
    private float _roll;
    private Vector2 _kick;
    private bool _wantsToJump;

    public float Health { get; private set; } = 100;
    public float Hurting { get; private set; }
    public bool IsDead => Health <= 0;
    public bool IsLit => Torch?.Get<Light>()?.Intensity > 0;
    public Vector3 Head => Eyes!.Transform.WorldPosition;
    public Ray Aim => new(Head, Eyes!.Transform.Forward);

    public void Kick(float up, float aside) => _kick += new Vector2(aside, up);

    public void Hurt(float amount, Vector3 push)
    {
        if (IsDead || Shift.Now?.HasWon == true)
            return;
        Health = Math.Max(Health - amount, 0);
        Hurting = 1;
        _body.Punch(push);
        Kick(3, Random.Shared.NextSingle() * 8 - 4);
        Pain?.Play();
        if (IsDead)
            Shift.Now?.Lose();
    }

    protected override void OnStart()
    {
        _body = Entity.Get<CharacterController>()!;
        _eyeHeight = Eyes!.Transform.Position.Y;
        var ahead = Eyes.Transform.Forward;
        _yaw = MathF.Atan2(-ahead.X, -ahead.Z) * 180 / MathF.PI;
    }

    protected override void OnUpdate()
    {
        Hurting = Math.Max(Hurting - Time.Delta * 1.2f, 0);
        if (Shift.Now?.IsStopped != false)
            return;
        var turn = Input.MouseDelta * Sensitivity + new Vector2(Input.RightStick.X, -Input.RightStick.Y) * (150 * Time.Delta);
        _yaw -= turn.X;
        _pitch = Math.Clamp(_pitch - turn.Y, -85, 85);
        _kick = Vector2.Lerp(_kick, Vector2.Zero, Math.Min(Time.Delta * 9, 1));
        _wantsToJump |= Input.Pressed("Jump");
        if (Input.Pressed("Torch"))
            SwitchTorch();
        Look();
    }

    protected override void OnFixedUpdate()
    {
        var isStopped = Shift.Now?.IsStopped != false;
        var pace = Input.IsDown("Run") && Input.Movement.Y > 0 ? RunSpeed : Speed;
        _body.Walk = isStopped ? Vector3.Zero : Quaternion.FromDegrees(0, _yaw) * new Vector3(Input.Movement.X, 0, -Input.Movement.Y) * pace;
        if (_wantsToJump && _body.OnGround && !isStopped)
            _body.Jump(JumpHeight);
        _wantsToJump = false;
        Walk(_body.OnGround ? _body.Velocity.WithY(0).Length * Time.Delta : 0);
    }

    private void Look()
    {
        var sway = MathF.Sin(_walked * MathF.PI);
        Eyes!.Transform.Position = new Vector3(sway * Bob * 0.6f, _eyeHeight - MathF.Abs(sway) * Bob, 0);
        _roll += (-Input.Movement.X * 1.2f - _roll) * Math.Min(Time.Delta * 6, 1);
        Eyes.Transform.WorldRotation = Quaternion.FromDegrees(_pitch + _kick.Y, _yaw + _kick.X, _roll);
    }

    private void Walk(float distance)
    {
        var before = (int)(_walked + 0.5f);
        _walked += distance / 0.85f;
        if ((int)(_walked + 0.5f) == before)
            return;
        var isLoud = _body.Velocity.WithY(0).Length > Speed + 0.5f;
        Step?.Play(Transform.WorldPosition, isLoud ? 1 : 0.5f);
        Watchman.Hear(Transform.WorldPosition, isLoud ? 9 : 2.5f);
    }

    private void SwitchTorch()
    {
        if (Torch?.Get<Light>() is { } light)
            light.Intensity = light.Intensity > 0 ? 0 : 24;
        Sound.Play("Click", 0.5f);
    }
}
