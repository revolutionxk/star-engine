using System.Text;
using Star.Runtime;

namespace Star;

/// <summary>Draws shapes over the game to see what the code sees. They last one frame, or the seconds of duration. With overlay they show through walls. Fill is how solid the faces are: 0 draws only the outline, 0.2 a see-through shape.</summary>
public static unsafe class DebugOverlay
{
    public static void Line(Vector3 from, Vector3 to, Color? color = null, float duration = 0, bool overlay = false)
    {
        var tint = color ?? Color.White;
        Native.Functions.OverlayLine(&from, &to, &tint, duration, Byte(overlay));
    }

    /// <summary>A line with a head that shows which way it goes.</summary>
    public static void Arrow(Vector3 from, Vector3 to, Color? color = null, float duration = 0, bool overlay = false)
    {
        var tint = color ?? Color.White;
        Native.Functions.OverlayArrow(&from, &to, &tint, duration, Byte(overlay));
    }

    /// <summary>The size is the whole size, from side to side.</summary>
    public static void Box(Vector3 center, Vector3 size, Quaternion? rotation = null, Color? color = null, float duration = 0, bool overlay = false,
                           float fill = 0)
    {
        var tint = color ?? Color.White;
        var half = size * 0.5f;
        var turn = rotation ?? Quaternion.Identity;
        Native.Functions.OverlayBox(&center, &half, &turn, &tint, duration, Byte(overlay), fill);
    }

    public static void Sphere(Vector3 center, float radius, Color? color = null, float duration = 0, bool overlay = false, float fill = 0)
    {
        var tint = color ?? Color.White;
        Native.Functions.OverlaySphere(&center, radius, &tint, duration, Byte(overlay), fill);
    }

    /// <summary>From the center of one round end to the center of the other.</summary>
    public static void Capsule(Vector3 from, Vector3 to, float radius, Color? color = null, float duration = 0, bool overlay = false,
                               float fill = 0)
    {
        var tint = color ?? Color.White;
        Native.Functions.OverlayCapsule(&from, &to, radius, &tint, duration, Byte(overlay), fill);
    }

    /// <summary>A flat circle. The normal is the way it faces, and up lays it on the ground.</summary>
    public static void Circle(Vector3 center, float radius, Vector3? normal = null, Color? color = null, float duration = 0, bool overlay = false,
                              float fill = 0)
    {
        var tint = color ?? Color.White;
        var way = normal ?? Vector3.Up;
        Native.Functions.OverlayCircle(&center, &way, radius, &tint, duration, Byte(overlay), fill);
    }

    /// <summary>What an eye sees from a place. The angle is the whole opening, in degrees.</summary>
    public static void Cone(Vector3 tip, Vector3 direction, float length, float angle, Color? color = null, float duration = 0, bool overlay = false,
                            float fill = 0)
    {
        var tint = color ?? Color.White;
        var radius = MathF.Tan(float.DegreesToRadians(angle * 0.5f)) * length;
        Native.Functions.OverlayCone(&tip, &direction, length, radius, &tint, duration, Byte(overlay), fill);
    }

    /// <summary>Shows what a raycast found: green up to the hit, with the way the surface points, or red when it found nothing.</summary>
    public static void Trace(Vector3 origin, Vector3 direction, RayHit? hit, float reach = 1000, float duration = 0, bool overlay = false)
    {
        if (hit is not { } found)
        {
            Line(origin, origin + direction.Normalized * reach, Color.Red, duration, overlay);
            return;
        }
        Line(origin, found.Point, Color.Green, duration, overlay);
        Arrow(found.Point, found.Point + found.Normal * 0.3f, Color.Yellow, duration, overlay);
        Sphere(found.Point, 0.04f, Color.Yellow, duration, overlay);
    }

    /// <summary>Writes at a place in the world. Only the editor shows it.</summary>
    public static void Text(Vector3 place, string text, Color? color = null, float duration = 0)
    {
        var tint = color ?? Color.White;
        fixed (byte* start = Encoding.UTF8.GetBytes(text + '\0'))
            Native.Functions.OverlayText(&place, start, &tint, duration);
    }

    private static byte Byte(bool value) => value ? (byte)1 : (byte)0;
}
