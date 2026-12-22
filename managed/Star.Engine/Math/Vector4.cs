using System.Runtime.InteropServices;

namespace Star;

[StructLayout(LayoutKind.Sequential)]
public record struct Vector4(float X, float Y, float Z, float W)
{
    public override readonly string ToString() => $"{X:0.###}, {Y:0.###}, {Z:0.###}, {W:0.###}";
}
