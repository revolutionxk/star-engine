public sealed class SharedBall : Script
{
    [Rpc(To.Owner)]
    public void Fly(Vector3 velocity) => Entity.Get<RigidBody>()!.Velocity = velocity;
}
