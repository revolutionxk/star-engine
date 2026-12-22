public sealed class Door : Script
{
    [Property] public Entity? LeftLeaf;
    [Property] public Entity? RightLeaf;
    [Property, Range(0, 10, 0.1f), Tip("Meters per second")] public float Speed = 2;
    [Property, Range(0, 5, 0.05f)] public float Opening = 1.4f;

    private Vector3 _left;
    private Vector3 _right;
    private float _open;
    private int _visitors;

    protected override void OnStart()
    {
        _left = LeftLeaf!.Transform.Position;
        _right = RightLeaf!.Transform.Position;
    }

    protected override void OnTriggerEnter(Entity other) => _visitors += other.Has<Player>() ? 1 : 0;

    protected override void OnTriggerExit(Entity other) => _visitors -= other.Has<Player>() ? 1 : 0;

    protected override void OnFixedUpdate()
    {
        var step = Speed * Time.Delta;
        _open = Math.Clamp(_open + (_visitors > 0 ? step : -step), 0, Opening);
        LeftLeaf!.Transform.Position = _left + Vector3.Left * _open;
        RightLeaf!.Transform.Position = _right + Vector3.Right * _open;
    }
}
