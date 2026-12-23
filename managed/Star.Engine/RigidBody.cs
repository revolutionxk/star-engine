using Star.Runtime;

namespace Star;

public sealed unsafe partial class RigidBody
{
    /// <summary>Meters per second.</summary>
    public Vector3 Velocity
    {
        get
        {
            Vector3 velocity;
            Native.Functions.BodyVelocity(Entity.Id, &velocity);
            return velocity;
        }
        set => Native.Functions.SetBodyVelocity(Entity.Id, &value);
    }

    /// <summary>Turning speed, in radians per second around each axis.</summary>
    public Vector3 Spin
    {
        get
        {
            Vector3 spin;
            Native.Functions.BodySpin(Entity.Id, &spin);
            return spin;
        }
        set => Native.Functions.SetBodySpin(Entity.Id, &value);
    }

    /// <summary>Changes the velocity at once, like a hit or a jump.</summary>
    public void Push(Vector3 impulse) => Native.Functions.BodyPush(Entity.Id, &impulse);

    /// <summary>Hits it at a place in the world, which also makes it turn.</summary>
    public void Push(Vector3 impulse, Vector3 point) => Native.Functions.BodyPushAt(Entity.Id, &impulse, &point);

    /// <summary>Pushes during this step. Call it in every OnFixedUpdate, like wind or an engine.</summary>
    public void AddForce(Vector3 force) => Native.Functions.BodyForce(Entity.Id, &force);
}
