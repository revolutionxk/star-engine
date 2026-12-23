public sealed class Coin : Script
{
    [Property, Range(0, 720, 1), Tip("Degrees per second")] public float Turn = 180;
    [Property, Range(0, 1, 0.01f)] public float Bounce = 0.08f;

    private Vector3 _home;

    protected override void OnStart() => _home = Transform.Position;

    protected override void OnFixedUpdate()
    {
        Transform.Position = _home + Vector3.Up * MathF.Sin(Time.Now * 3 + _home.X) * Bounce;
        Transform.Rotation = Quaternion.FromDegrees(0, Time.Now * Turn);
    }

    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Get<Player>() is not { } player)
            return;
        ++player.Coins;
        Sound.Play("Coin", Transform.WorldPosition);
        Entity.Destroy();
    }
}
