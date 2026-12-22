public sealed class Turret : Script
{
    [Property, Range(0, 50, 0.1f)] public float Reach = 9;
    [Property, Range(0, 20, 0.1f)] public float TurnSpeed = 4;

    protected override void OnUpdate()
    {
        var target = Scene.All<Player>().FirstOrDefault();
        if (target == null)
            return;
        var way = target.Transform.WorldPosition - Transform.WorldPosition;
        if (way.Length < Reach)
            Transform.Rotation = Quaternion.Slerp(Transform.Rotation, Quaternion.LookingAlong(-way.WithY(0)), TurnSpeed * Time.Delta);
    }
}
