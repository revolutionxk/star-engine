public sealed class Runner : Script
{
    [Property, Range(0, 10, 0.01f), Tip("Meters per second that match the steps of the walk")] public float Walk = 1.15f;
    [Property, Range(0, 10, 0.01f), Tip("Meters per second that match the steps of the run")] public float Run = 3.3f;
    [Property, Range(0, 30, 0.5f), Tip("How fast it turns")] public float Turn = 9;
    [Property, Range(0, 5, 0.05f), Tip("In meters")] public float JumpHeight = 0.9f;
    [Property, Tip("The animated model")] public Entity? Model;
    [Property, Tip("What it looks at when it is close")] public Entity? Toy;
    [Property, Range(0, 30, 0.1f), Tip("In meters")] public float SeesUpTo = 5;

    private CharacterController _body = null!;
    private Animator _animator = null!;
    private bool _wantsToJump;

    protected override void OnStart()
    {
        _body = Entity.Get<CharacterController>()!;
        _animator = Model!.Get<Animator>()!;
    }

    protected override void OnUpdate()
    {
        _wantsToJump |= Input.Pressed(Key.Space);
        _animator.Set("speed", _body.Velocity.WithY(0).Length);
        _animator.Set("grounded", _body.OnGround);

        if (Toy is not { IsValid: true })
            return;
        var toy = Toy.Transform.WorldPosition;
        _animator.Set("curious", (toy - Transform.WorldPosition).Length < SeesUpTo ? 1f : 0f);
        _animator.Set("look", toy);
    }

    protected override void OnFixedUpdate()
    {
        var way = new Vector3(Input.Movement.X, 0, -Input.Movement.Y);
        _body.Walk = way * (Input.IsDown(Key.LeftShift) ? Run : Walk);
        if (_wantsToJump && _body.OnGround)
            _body.Jump(JumpHeight);
        _wantsToJump = false;
        if (way.Length > 0.1f)
            Model!.Transform.Rotation = Quaternion.Slerp(Model.Transform.Rotation, Quaternion.LookingAlong(-way), Turn * Time.Delta);
    }
}
