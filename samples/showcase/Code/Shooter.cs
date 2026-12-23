public sealed class Shooter : Script
{
    [Property] public Prefab? Mark;
    [Property, Range(0, 45, 0.1f), Tip("Degrees it misses by")] public float Spread = 14;
    [Property, Range(0.02f, 5, 0.01f), Tip("Seconds between shots")] public float Pause = 0.25f;

    private float _wait;

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        if (_wait > 0 || Mark is null)
            return;
        _wait = Pause;
        var miss = Quaternion.FromDegrees(Miss(), Miss());
        if (Physics.Raycast(Transform.WorldPosition, (Transform.WorldRotation * miss).Forward, 60, Entity) is { } hit)
            Decal.Place(Mark, hit);
    }

    protected override void OnDrawGizmos() =>
        DebugOverlay.Cone(Transform.WorldPosition, Transform.Forward, 4, Spread * 2, Color.Yellow, fill: 0.1f);

    private float Miss() => (Random.Shared.NextSingle() * 2 - 1) * Spread;
}
