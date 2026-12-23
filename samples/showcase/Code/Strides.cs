public sealed class Strides : Script
{
    [Property] public Sound? Step;
    [Property, Range(0.2f, 5, 0.05f), Tip("Meters from one step to the next")] public float Length = 1.7f;

    private CharacterController _body = null!;
    private float _walked;

    protected override void OnStart() => _body = Entity.Get<CharacterController>()!;

    protected override void OnFixedUpdate()
    {
        _walked += _body.OnGround ? _body.Velocity.WithY(0).Length * Time.Delta : 0;
        if (_walked < Length)
            return;
        _walked = 0;
        Step?.Play(Transform.WorldPosition);
    }
}
