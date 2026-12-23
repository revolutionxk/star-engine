public sealed class Stroller : Script
{
    [Property, Range(0, 10, 0.01f), Tip("Meters per second")] public float Speed = 1.15f;
    [Property, Range(0, 30, 0.5f), Tip("How fast it turns")] public float Turn = 6;
    [Property, Tip("Where it goes before it comes back, in meters from where it starts")] public Vector3 Travel = new(6, 0, 0);

    private CharacterController _body = null!;
    private Ragdoll _ragdoll = null!;
    private Vector3 _home;
    private bool _comesBack;

    protected override void OnStart()
    {
        _body = Entity.Get<CharacterController>()!;
        _ragdoll = Entity.Get<Ragdoll>()!;
        _home = Transform.WorldPosition;
    }

    protected override void OnFixedUpdate()
    {
        if (_ragdoll.HasFallen)
        {
            _body.Walk = Vector3.Zero;
            return;
        }
        var way = ((_comesBack ? _home : _home + Travel) - Transform.WorldPosition).WithY(0);
        if (way.Length < 0.2f)
            _comesBack = !_comesBack;
        _body.Walk = way.Normalized * Speed;
        Transform.Rotation = Quaternion.Slerp(Transform.Rotation, Quaternion.LookingAlong(-way), Turn * Time.Delta);
    }
}
