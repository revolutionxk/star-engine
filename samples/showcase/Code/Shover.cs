public sealed class Shover : Script
{
    [Property, Tip("Newtons for a second")] public Vector3 Push = new(0, 0, 100);
    [Property, Range(0, 3, 0.01f), Tip("Meters above the feet")] public float Height = 1.2f;
    [Property, Range(0.1f, 60, 0.1f), Tip("Seconds between them")] public float Every = 3;

    protected override async void OnStart()
    {
        var body = Entity.Get<Ragdoll>()!;
        while (Entity.IsValid)
        {
            await Time.Wait(Every);
            if (!body.HasFallen)
                body.Push(Push, Transform.WorldPosition + Vector3.Up * Height);
        }
    }
}
