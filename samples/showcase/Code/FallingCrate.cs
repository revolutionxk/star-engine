public sealed class FallingCrate : Script
{
    public Storm? Storm;

    private bool _hasLanded;

    protected override void OnCollisionStart(Collision collision)
    {
        if (!_hasLanded && collision.Other.Has<Player>())
            Storm?.Hurt();
        _hasLanded = true;
    }
}
