using Star.Runtime;

namespace Star;

public sealed unsafe partial class Camera
{
    private const float DegreesToRadians = MathF.PI / 180;

    /// <summary>The camera the game is seen through.</summary>
    public static Camera? Main => Entity.From(Native.Functions.PrimaryCamera())?.Get<Camera>();

    /// <summary>What the player points at. It goes through the middle of the screen while the mouse is locked.</summary>
    public Ray MouseRay => RayThrough(Input.MouseIsLocked ? Screen.Size / 2 : Input.MousePosition);

    /// <summary>From the camera into the world, through a place on the screen such as Input.MousePosition.</summary>
    public Ray RayThrough(Vector2 place)
    {
        var screen = Screen.Size;
        var (width, height) = Reach(screen);
        var way = new Vector3((place.X / MathF.Max(screen.X, 1) * 2 - 1) * width,
                              (1 - place.Y / MathF.Max(screen.Y, 1) * 2) * height, -1);
        return new(Transform.WorldPosition, (Transform.WorldRotation * way).Normalized);
    }

    /// <summary>Where something of the world is on the screen, or null when it is behind the camera.</summary>
    public Vector2? ToScreen(Vector3 place)
    {
        var seen = Transform.WorldRotation.Inverse * (place - Transform.WorldPosition);
        if (seen.Z >= -NearPlane)
            return null;
        var screen = Screen.Size;
        var (width, height) = Reach(screen);
        return new Vector2((seen.X / (-seen.Z * width) + 1) * 0.5f * screen.X, (1 - seen.Y / (-seen.Z * height)) * 0.5f * screen.Y);
    }

    private (float Width, float Height) Reach(Vector2 screen)
    {
        var height = MathF.Tan(FieldOfView * DegreesToRadians / 2);
        return (height * screen.X / MathF.Max(screen.Y, 1), height);
    }
}
