public sealed class Turret : Script
{
    [Property, Range(0, 50, 0.1f)] public float Reach = 9;
    [Property, Range(0, 20, 0.1f)] public float TurnSpeed = 4;
    [Property] public Prefab? Bullet;
    [Property, Tip("Where the bullets come out")] public Entity? Muzzle;
    [Property, Range(0.1f, 10, 0.1f), Tip("Seconds between two shots")] public float Pause = 1.2f;

    private float _wait;

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        var target = Scene.All<Player>().FirstOrDefault();
        if (target == null)
            return;
        var way = target.Transform.WorldPosition - Transform.WorldPosition;
        if (way.Length > Reach)
            return;
        Transform.Rotation = Quaternion.Slerp(Transform.Rotation, Quaternion.LookingAlong(-way.WithY(0)), TurnSpeed * Time.Delta);
        if (_wait <= 0)
            Shoot();
    }

    private void Shoot()
    {
        _wait = Pause;
        if (Bullet != null && Muzzle != null)
            Bullet.Spawn(Muzzle.Transform.WorldPosition, Quaternion.LookingAlong(-Transform.Forward));
    }
}
