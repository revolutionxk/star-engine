namespace Star;

public sealed partial class CharacterController
{
    private const float Gravity9 = 9.81f;

    /// <summary>The name of its collision layer, from the settings of the project.</summary>
    public string LayerName
    {
        get => LayerMask.NameOf(Layer);
        set => Layer = LayerMask.Find(value);
    }

    /// <summary>Leaves the ground, high enough to raise the feet by this many meters.</summary>
    public void Jump(float height)
    {
        Velocity.Y = MathF.Sqrt(2 * Gravity9 * MathF.Max(Gravity, 0.01f) * height);
        OnGround = false;
    }

    /// <summary>Adds to the velocity at once and lets go of the ground, like a hit or a jump pad.</summary>
    public void Punch(Vector3 velocity)
    {
        Velocity += velocity;
        OnGround = false;
    }
}
