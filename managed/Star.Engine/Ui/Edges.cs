using System.Runtime.InteropServices;

namespace Star;

/// <summary>How far to stay from each side of the screen.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct Edges(float Left, float Top, float Right, float Bottom);
