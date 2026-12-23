using Star.Runtime;

namespace Star;

/// <summary>Finds ways over the ground of the navigation areas.</summary>
public static unsafe class Navigation
{
    /// <summary>The corners of the shortest way, or null when there is none.</summary>
    public static Vector3[]? FindPath(Vector3 from, Vector3 to)
    {
        var corners = new Vector3[64];
        while (true)
        {
            int count;
            fixed (Vector3* start = corners)
                count = Native.Functions.NavigationPath(&from, &to, start, corners.Length);
            if (count <= corners.Length)
                return count > 0 ? corners[..count] : null;
            corners = new Vector3[count];
        }
    }

    /// <summary>The closest place where an agent can stand.</summary>
    public static Vector3? Closest(Vector3 place, float reach = 2)
    {
        Vector3 found;
        return Native.Functions.NavigationClosest(&place, reach, &found) != 0 ? found : null;
    }

    /// <summary>A place by chance that can be reached from the center, such as where a guard walks next.</summary>
    public static Vector3? RandomPlace(Vector3 center, float radius)
    {
        Vector3 found;
        return Native.Functions.NavigationRandom(&center, radius, &found) != 0 ? found : null;
    }
}
