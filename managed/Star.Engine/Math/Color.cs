using System.Runtime.InteropServices;

namespace Star;

[StructLayout(LayoutKind.Sequential)]
public record struct Color(float R, float G, float B, float A = 1)
{
    public static Color White => new(1, 1, 1);
    public static Color Black => new(0, 0, 0);
    public static Color Red => new(1, 0, 0);
    public static Color Green => new(0, 1, 0);
    public static Color Blue => new(0, 0, 1);
    public static Color Yellow => new(1, 0.9f, 0.1f);

    public static Color Lerp(Color a, Color b, float amount)
    {
        amount = Math.Clamp(amount, 0, 1);
        return new(a.R + (b.R - a.R) * amount, a.G + (b.G - a.G) * amount, a.B + (b.B - a.B) * amount,
                   a.A + (b.A - a.A) * amount);
    }

    public override readonly string ToString() => $"{R:0.###}, {G:0.###}, {B:0.###}, {A:0.###}";
}
