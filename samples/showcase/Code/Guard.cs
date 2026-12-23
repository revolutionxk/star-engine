public sealed class Guard : Script
{
    [Property, Range(0, 50, 0.1f), Tip("Meters")] public float Sight = 7;
    [Property, Range(0, 50, 0.1f), Tip("How far it wanders from where it starts")] public float Round = 9;
    [Property, Range(0, 20, 0.1f)] public float Walk = 1.6f;
    [Property, Range(0, 20, 0.1f)] public float Chase = 4.2f;
    [Property, Range(0, 20, 0.1f), Tip("Seconds it stands before the next round")] public float Pause = 1;

    private NavigationAgent _agent = null!;
    private Vector3 _home;
    private float _wait;

    protected override void OnStart()
    {
        _agent = Entity.Get<NavigationAgent>()!;
        _home = Transform.WorldPosition;
    }

    protected override void OnUpdate()
    {
        if (Scene.All<Walker>().FirstOrDefault() is { } prey && Sees(prey.Entity))
        {
            _agent.Speed = Chase;
            _agent.MoveTo(prey.Transform.WorldPosition);
            return;
        }
        if (_agent.HasTarget && !_agent.IsLost)
            return;
        _agent.Speed = Walk;
        _wait -= Time.Delta;
        if (_wait > 0 || Navigation.RandomPlace(_home, Round) is not { } place)
            return;
        _wait = Pause;
        _agent.MoveTo(place);
    }

    protected override void OnDrawGizmos()
    {
        DebugOverlay.Sphere(Transform.WorldPosition + Vector3.Up * 1.4f, Sight, Color.Yellow, fill: 0.08f);
        DebugOverlay.Circle(_agent == null ? Transform.WorldPosition : _home, Round, color: Color.Green, fill: 0.12f);
    }

    private bool Sees(Entity prey)
    {
        var eyes = Transform.WorldPosition + Vector3.Up * 1.4f;
        var way = prey.Transform.WorldPosition + Vector3.Up - eyes;
        return way.Length < Sight && Physics.Raycast(eyes, way, way.Length, Entity) is { } hit && hit.Entity == prey;
    }
}
