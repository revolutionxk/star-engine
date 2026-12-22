public struct Wave : IComponent
{
    [Property, Range(0, 5, 0.01f)] public float Height = 0.5f;
    [Property, Range(0, 10, 0.1f)] public float Speed = 2;
    [Property, Range(0.1f, 50, 0.1f), Tip("Meters from one crest to the next")] public float Length = 9;

    public float Rise;

    public Wave() { }
}

public sealed class WaveSystem : GameSystem
{
    protected override void OnUpdate()
    {
        var now = Time.Now;
        Query<Wave, TransformData>().EachParallel((ref wave, ref transform) =>
        {
            var distance = new Vector2(transform.Position.X, transform.Position.Z).Length;
            var rise = MathF.Sin(distance / wave.Length * MathF.Tau - now * wave.Speed) * wave.Height;
            transform.Position.Y += rise - wave.Rise;
            wave.Rise = rise;
        });
    }
}
