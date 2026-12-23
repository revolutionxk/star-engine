using Star.Runtime;

namespace Star;

public sealed unsafe partial class Ragdoll
{
    /// <summary>Lets the body fall, keeping the speed the animation had.</summary>
    public void Fall() => State = RagdollState.Limp;

    /// <summary>Lets the body fall and hits the bone closest to a place, such as where a bullet went in.</summary>
    public void Fall(Vector3 impulse, Vector3 point)
    {
        State = RagdollState.Limp;
        Push(impulse, point);
    }

    /// <summary>Gives the skeleton back to the animation.</summary>
    public void StandUp() => State = RagdollState.Animated;

    /// <summary>Hits the bone closest to a place in the world. Nothing happens while it is only animated.</summary>
    public void Push(Vector3 impulse, Vector3 point) => Native.Functions.RagdollPush(Entity.Id, &impulse, &point);
}
