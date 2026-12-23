public sealed class Patrol : Script
{
    [Property, Tip("How far it goes from where it starts, in meters")] public Vector3 Travel = new(2, 0, 0);
    [Property, Range(0.1f, 60, 0.1f), Tip("To go and come back")] public float Seconds = 6;

    private Vector3 _home;

    protected override void OnStart() => _home = Transform.Position;

    protected override void OnFixedUpdate() =>
        Transform.Position = _home + Travel * (0.5f - 0.5f * MathF.Cos(Time.Now / Seconds * MathF.Tau));
}
