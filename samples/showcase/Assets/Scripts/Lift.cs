public sealed class Lift : Script
{
    [Property, Range(0, 20, 0.1f)] public float Height = 2.05f;
    [Property, Range(0, 10, 0.1f), Tip("Meters per second")] public float Speed = 1;

    private Vector3 _home;
    private int _riders;

    protected override void OnStart() => _home = Transform.Position;

    protected override void OnCollisionStart(Collision collision) => _riders += collision.Other.Has<Player>() ? 1 : 0;

    protected override void OnCollisionStop(Collision collision) => _riders -= collision.Other.Has<Player>() ? 1 : 0;

    protected override void OnFixedUpdate()
    {
        var goal = _riders > 0 ? _home + Vector3.Up * Height : _home;
        Transform.Position = Vector3.MoveTowards(Transform.Position, goal, Speed * Time.Delta);
    }
}
