using System.Runtime.InteropServices;

namespace Star;

[StructLayout(LayoutKind.Sequential)]
public record struct Vector3(float X, float Y, float Z)
{
    public static Vector3 Zero => default;
    public static Vector3 One => new(1, 1, 1);
    public static Vector3 Up => new(0, 1, 0);
    public static Vector3 Down => new(0, -1, 0);
    public static Vector3 Right => new(1, 0, 0);
    public static Vector3 Left => new(-1, 0, 0);
    public static Vector3 Forward => new(0, 0, -1);
    public static Vector3 Back => new(0, 0, 1);

    public readonly float Length => MathF.Sqrt(LengthSquared);
    public readonly float LengthSquared => X * X + Y * Y + Z * Z;
    public readonly Vector3 Normalized => Length > 1e-6f ? this / Length : Zero;

    public readonly Vector3 WithX(float x) => this with { X = x };
    public readonly Vector3 WithY(float y) => this with { Y = y };
    public readonly Vector3 WithZ(float z) => this with { Z = z };
    public readonly Vector3 ClampedTo(float length) => Length > length ? Normalized * length : this;

    public static float Dot(Vector3 a, Vector3 b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;
    public static float Distance(Vector3 a, Vector3 b) => (a - b).Length;
    public static Vector3 Lerp(Vector3 a, Vector3 b, float amount) => a + (b - a) * Math.Clamp(amount, 0, 1);

    public static Vector3 Cross(Vector3 a, Vector3 b) =>
        new(a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X);

    public static Vector3 MoveTowards(Vector3 from, Vector3 to, float step)
    {
        var way = to - from;
        return way.Length <= step ? to : from + way.Normalized * step;
    }

    public static Vector3 operator +(Vector3 a, Vector3 b) => new(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
    public static Vector3 operator -(Vector3 a, Vector3 b) => new(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
    public static Vector3 operator -(Vector3 a) => new(-a.X, -a.Y, -a.Z);
    public static Vector3 operator *(Vector3 a, Vector3 b) => new(a.X * b.X, a.Y * b.Y, a.Z * b.Z);
    public static Vector3 operator *(Vector3 a, float scale) => new(a.X * scale, a.Y * scale, a.Z * scale);
    public static Vector3 operator *(float scale, Vector3 a) => a * scale;
    public static Vector3 operator /(Vector3 a, float scale) => new(a.X / scale, a.Y / scale, a.Z / scale);

    public override readonly string ToString() => $"{X:0.###}, {Y:0.###}, {Z:0.###}";
}
