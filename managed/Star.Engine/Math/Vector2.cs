using System.Runtime.InteropServices;

namespace Star;

[StructLayout(LayoutKind.Sequential)]
public record struct Vector2(float X, float Y)
{
    public static Vector2 Zero => default;
    public static Vector2 One => new(1, 1);

    public readonly float Length => MathF.Sqrt(LengthSquared);
    public readonly float LengthSquared => X * X + Y * Y;
    public readonly Vector2 Normalized => Length > 1e-6f ? this / Length : Zero;

    public static float Dot(Vector2 a, Vector2 b) => a.X * b.X + a.Y * b.Y;
    public static float Distance(Vector2 a, Vector2 b) => (a - b).Length;
    public static Vector2 Lerp(Vector2 a, Vector2 b, float amount) => a + (b - a) * Math.Clamp(amount, 0, 1);

    public static Vector2 operator +(Vector2 a, Vector2 b) => new(a.X + b.X, a.Y + b.Y);
    public static Vector2 operator -(Vector2 a, Vector2 b) => new(a.X - b.X, a.Y - b.Y);
    public static Vector2 operator -(Vector2 a) => new(-a.X, -a.Y);
    public static Vector2 operator *(Vector2 a, float scale) => new(a.X * scale, a.Y * scale);
    public static Vector2 operator *(float scale, Vector2 a) => a * scale;
    public static Vector2 operator /(Vector2 a, float scale) => new(a.X / scale, a.Y / scale);

    public override readonly string ToString() => $"{X:0.###}, {Y:0.###}";
}
