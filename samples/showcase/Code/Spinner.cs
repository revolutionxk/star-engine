public sealed class Spinner : Script
{
    [Property, Tip("Degrees per second around each axis")] public Vector3 Turn = new(0, 360, 0);

    protected override void OnUpdate()
    {
        var step = Turn * Time.Delta;
        Transform.WorldRotation *= Quaternion.FromDegrees(step.X, step.Y, step.Z);
    }
}
