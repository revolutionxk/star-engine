public sealed class FollowCamera : Script
{
    [Property] public Entity? Target;
    [Property] public Vector3 Offset = new(0, 6, 7);
    [Property, Range(-5, 5, 0.05f), Tip("Where it looks, in meters above the target")] public float Aim = 1;
    [Property, Range(0, 20, 0.1f), Tip("Higher follows closer")] public float Closeness = 5;

    protected override void OnLateUpdate()
    {
        if (Target == null)
            return;
        var place = Target.Transform.WorldPosition;
        Transform.Position = Vector3.Lerp(Transform.Position, place + Offset, Closeness * Time.Delta);
        Transform.LookAt(place + Vector3.Up * Aim);
    }
}
