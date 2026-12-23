using Star.Runtime;

namespace Star;

/// <summary>Finds what is in the world by touching it. Triggers are never found.</summary>
public static unsafe class Physics
{
    private enum Shape
    {
        Box,
        Sphere,
        Capsule,
    }

    /// <summary>Finds the first body along a line. Pass an entity to ignore, such as the one that is looking.</summary>
    public static RayHit? Raycast(Vector3 origin, Vector3 direction, float reach = 1000, Entity? ignored = null,
                                  LayerMask? layers = null)
    {
        RawHit hit;
        var way = direction.Normalized * reach;
        return Native.Functions.Raycast(&origin, &way, ignored?.Id ?? 0, Bits(layers), &hit) != 0 ? Hit(hit) : null;
    }

    /// <summary>Finds the first body along a ray, such as Camera.Main.MouseRay.</summary>
    public static RayHit? Raycast(Ray ray, float reach = 1000, Entity? ignored = null, LayerMask? layers = null) =>
        Raycast(ray.Origin, ray.Direction, reach, ignored, layers);

    /// <summary>Moves a ball along a line and finds the first body it touches, like a thick ray.</summary>
    public static RayHit? SphereCast(Vector3 origin, float radius, Vector3 direction, float reach = 1000,
                                     Entity? ignored = null, LayerMask? layers = null) =>
        Sweep(Sphere(origin, radius), direction, reach, ignored, layers);

    /// <summary>Moves a box along a line and finds the first body it touches.</summary>
    public static RayHit? BoxCast(Vector3 center, Vector3 halfSize, Quaternion rotation, Vector3 direction,
                                  float reach = 1000, Entity? ignored = null, LayerMask? layers = null) =>
        Sweep(Box(center, halfSize, rotation), direction, reach, ignored, layers);

    /// <summary>Everything that touches a ball, such as what an explosion reaches.</summary>
    public static Entity[] OverlapSphere(Vector3 center, float radius, Entity? ignored = null,
                                         LayerMask? layers = null) =>
        Overlap(Sphere(center, radius), ignored, layers);

    /// <summary>Everything that touches a box.</summary>
    public static Entity[] OverlapBox(Vector3 center, Vector3 halfSize, Quaternion? rotation = null,
                                      Entity? ignored = null, LayerMask? layers = null) =>
        Overlap(Box(center, halfSize, rotation ?? Quaternion.Identity), ignored, layers);

    /// <summary>Everything that touches a standing capsule, such as the place where a character wants to appear.</summary>
    public static Entity[] OverlapCapsule(Vector3 center, float radius, float height, Entity? ignored = null,
                                          LayerMask? layers = null) =>
        Overlap(new RawVolume
        {
            Shape = (int)Shape.Capsule,
            Center = center,
            Rotation = Quaternion.Identity,
            Radius = radius,
            HalfHeight = MathF.Max(height * 0.5f - radius, 0.01f),
        }, ignored, layers);

    private static uint Bits(LayerMask? layers) => (layers ?? LayerMask.All).Bits;

    private static RayHit Hit(in RawHit hit) => new(new Entity(hit.Entity), hit.Point, hit.Normal, hit.Distance);

    private static RawVolume Sphere(Vector3 center, float radius) => new()
    {
        Shape = (int)Shape.Sphere,
        Center = center,
        Rotation = Quaternion.Identity,
        Radius = radius,
    };

    private static RawVolume Box(Vector3 center, Vector3 halfSize, Quaternion rotation) => new()
    {
        Shape = (int)Shape.Box,
        Center = center,
        Rotation = rotation,
        HalfSize = halfSize,
    };

    private static RayHit? Sweep(RawVolume volume, Vector3 direction, float reach, Entity? ignored, LayerMask? layers)
    {
        RawHit hit;
        var way = direction.Normalized * reach;
        return Native.Functions.Sweep(&volume, &way, ignored?.Id ?? 0, Bits(layers), &hit) != 0 ? Hit(hit) : null;
    }

    private static Entity[] Overlap(RawVolume volume, Entity? ignored, LayerMask? layers)
    {
        var ids = new ulong[32];
        while (true)
        {
            int count;
            fixed (ulong* start = ids)
                count = Native.Functions.Overlap(&volume, ignored?.Id ?? 0, Bits(layers), start, ids.Length);
            if (count <= ids.Length)
                return Array.ConvertAll(ids[..count], id => new Entity(id));
            ids = new ulong[count];
        }
    }
}

public readonly record struct RayHit(Entity Entity, Vector3 Point, Vector3 Normal, float Distance);
