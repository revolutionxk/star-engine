using Star.Runtime;

namespace Star;

public sealed unsafe partial class Transform
{
    public Vector3 WorldPosition
    {
        get
        {
            Vector3 position;
            Native.Functions.WorldPosition(Entity.Id, &position);
            return position;
        }
        set => Native.Functions.SetWorldPosition(Entity.Id, &value);
    }

    public Quaternion WorldRotation
    {
        get
        {
            Quaternion rotation;
            Native.Functions.WorldRotation(Entity.Id, &rotation);
            return rotation;
        }
        set => Native.Functions.SetWorldRotation(Entity.Id, &value);
    }

    public Vector3 Forward => WorldRotation.Forward;
    public Vector3 Right => WorldRotation.Right;
    public Vector3 Up => WorldRotation.Up;

    public void LookAt(Vector3 point) => WorldRotation = Quaternion.LookingAlong(point - WorldPosition);
}
