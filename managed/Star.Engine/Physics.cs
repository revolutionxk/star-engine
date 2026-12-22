using Star.Runtime;

namespace Star;

public static unsafe class Physics
{
    /// <summary>Finds the first body along a line. Pass an entity to ignore, such as the one that is looking.</summary>
    public static RayHit? Raycast(Vector3 origin, Vector3 direction, float reach = 1000, Entity? ignored = null)
    {
        RawHit hit;
        return Native.Functions.Raycast(&origin, &direction, reach, ignored?.Id ?? 0, &hit) != 0
                   ? new RayHit(new Entity(hit.Entity), hit.Point, hit.Normal, hit.Distance)
                   : null;
    }
}

public readonly record struct RayHit(Entity Entity, Vector3 Point, Vector3 Normal, float Distance);
