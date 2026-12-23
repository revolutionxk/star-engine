public sealed class Runner : Script
{
    [Property, Range(0, 10, 0.01f), Tip("Meters per second that match the steps of the walk")] public float Walk = 1.15f;
    [Property, Range(0, 10, 0.01f), Tip("Meters per second that match the steps of the run")] public float Run = 3.3f;
    [Property, Range(0, 30, 0.5f), Tip("How fast it turns")] public float Turn = 9;
    [Property, Tip("The animated model")] public Entity? Model;

    private RigidBody _body = null!;
    private Animator _animator = null!;

    protected override void OnStart()
    {
        _body = Entity.Get<RigidBody>()!;
        _animator = Model!.Get<Animator>()!;
    }

    protected override void OnFixedUpdate()
    {
        var way = new Vector3(Input.Movement.X, 0, -Input.Movement.Y);
        var wanted = way * (Input.IsDown(Key.LeftShift) ? Run : Walk);
        _body.Velocity = Vector3.Lerp(_body.Velocity, wanted, 8 * Time.Delta).WithY(_body.Velocity.Y);
        if (way.Length > 0.1f)
            Model!.Transform.Rotation = Quaternion.Slerp(Model.Transform.Rotation, Quaternion.LookingAlong(-way), Turn * Time.Delta);
    }

    protected override void OnUpdate()
    {
        var speed = _body.Velocity.WithY(0).Length;
        (_animator.Clip, _animator.Speed) = speed switch
        {
            < 0.15f => ("Survey", 1),
            _ when speed < (Walk + Run) / 2 => ("Walk", speed / Walk),
            _ => ("Run", speed / Run),
        };
    }
}
