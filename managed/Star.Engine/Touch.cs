using System.Runtime.InteropServices;

namespace Star;

/// <summary>A finger on the screen. Its number stays the same until it leaves.</summary>
public readonly record struct Touch(ulong Finger, Vector2 Position, Vector2 Moved, float Pressure, bool HasBegun, bool HasEnded);

[StructLayout(LayoutKind.Sequential)]
internal struct RawTouch
{
    public ulong Finger;
    public Vector2 Position;
    public Vector2 Moved;
    public float Pressure;
    public uint Moment;
}
