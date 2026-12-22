using System.Runtime.InteropServices;

namespace Star;

[StructLayout(LayoutKind.Sequential)]
public record struct Quaternion(float X, float Y, float Z, float W)
{
    private const float DegreesToRadians = MathF.PI / 180;

    public static Quaternion Identity => new(0, 0, 0, 1);

    public readonly Vector3 Forward => this * Vector3.Forward;
    public readonly Vector3 Right => this * Vector3.Right;
    public readonly Vector3 Up => this * Vector3.Up;
    public readonly Quaternion Inverse => new Quaternion(-X, -Y, -Z, W) * (1 / Math.Max(LengthSquared, 1e-12f));

    public readonly Quaternion Normalized =>
        LengthSquared > 1e-12f ? this * (1 / MathF.Sqrt(LengthSquared)) : Identity;

    private readonly float LengthSquared => X * X + Y * Y + Z * Z + W * W;

    public static Quaternion FromDegrees(float pitch, float yaw, float roll = 0)
    {
        var (sp, cp) = MathF.SinCos(pitch * DegreesToRadians / 2);
        var (sy, cy) = MathF.SinCos(yaw * DegreesToRadians / 2);
        var (sr, cr) = MathF.SinCos(roll * DegreesToRadians / 2);
        return new(cy * sp * cr + sy * cp * sr, sy * cp * cr - cy * sp * sr, cy * cp * sr - sy * sp * cr,
                   cy * cp * cr + sy * sp * sr);
    }

    public static Quaternion Around(Vector3 axis, float degrees)
    {
        var (sin, cos) = MathF.SinCos(degrees * DegreesToRadians / 2);
        var unit = axis.Normalized * sin;
        return new(unit.X, unit.Y, unit.Z, cos);
    }

    public static Quaternion LookingAlong(Vector3 direction)
    {
        var way = direction.Normalized;
        return FromDegrees(MathF.Asin(Math.Clamp(way.Y, -1, 1)) / DegreesToRadians,
                           MathF.Atan2(-way.X, -way.Z) / DegreesToRadians);
    }

    public static Quaternion Slerp(Quaternion a, Quaternion b, float amount)
    {
        amount = Math.Clamp(amount, 0, 1);
        var cos = a.X * b.X + a.Y * b.Y + a.Z * b.Z + a.W * b.W;
        if (cos < 0)
            (b, cos) = (b * -1, -cos);
        if (cos > 0.9995f)
            return (a * (1 - amount) + b * amount).Normalized;
        var angle = MathF.Acos(cos);
        var sin = MathF.Sin(angle);
        return a * (MathF.Sin((1 - amount) * angle) / sin) + b * (MathF.Sin(amount * angle) / sin);
    }

    public static Quaternion operator *(Quaternion a, Quaternion b) =>
        new(a.W * b.X + a.X * b.W + a.Y * b.Z - a.Z * b.Y, a.W * b.Y + a.Y * b.W + a.Z * b.X - a.X * b.Z,
            a.W * b.Z + a.Z * b.W + a.X * b.Y - a.Y * b.X, a.W * b.W - a.X * b.X - a.Y * b.Y - a.Z * b.Z);

    public static Vector3 operator *(Quaternion rotation, Vector3 vector)
    {
        var axis = new Vector3(rotation.X, rotation.Y, rotation.Z);
        var w = rotation.W;
        return axis * (2 * Vector3.Dot(axis, vector)) + vector * (w * w - axis.LengthSquared) +
               Vector3.Cross(axis, vector) * (2 * w);
    }

    public static Quaternion operator *(Quaternion a, float scale) =>
        new(a.X * scale, a.Y * scale, a.Z * scale, a.W * scale);

    public static Quaternion operator +(Quaternion a, Quaternion b) =>
        new(a.X + b.X, a.Y + b.Y, a.Z + b.Z, a.W + b.W);

    public override readonly string ToString() => $"{X:0.###}, {Y:0.###}, {Z:0.###}, {W:0.###}";
}
