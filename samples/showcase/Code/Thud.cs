public sealed class Thud : Script
{
    [Property] public Sound? Hit;
    [Property, Range(0, 30, 0.1f), Tip("Meters per second that sound at full volume")] public float Hard = 7;
    [Property, Range(0, 5, 0.05f), Tip("Slower hits than this are silent, in meters per second")] public float Soft = 0.6f;

    protected override void OnCollisionStart(Collision collision)
    {
        if (collision.Speed > Soft)
            Hit?.Play(collision.Point, Math.Min(collision.Speed / Hard, 1));
    }
}
