namespace Star;

/// <summary>A line that starts at a place and goes one way.</summary>
public readonly record struct Ray(Vector3 Origin, Vector3 Direction)
{
    /// <summary>The place at a distance along the line.</summary>
    public Vector3 At(float distance) => Origin + Direction * distance;

    /// <summary>Where it crosses a flat surface, such as the ground, or null when it never does.</summary>
    public Vector3? Cross(Vector3 point, Vector3 normal)
    {
        var slope = Vector3.Dot(Direction, normal);
        if (MathF.Abs(slope) < 1e-6f)
            return null;
        var distance = Vector3.Dot(point - Origin, normal) / slope;
        return distance >= 0 ? At(distance) : null;
    }
}
