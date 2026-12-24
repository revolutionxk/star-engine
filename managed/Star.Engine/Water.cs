using Star.Runtime;

namespace Star;

public sealed unsafe partial class Water
{
    /// <summary>The water that covers this place, or null.</summary>
    public static Water? At(Vector3 place) => Scene.All<Water>().FirstOrDefault(water => water.DepthAt(place) > 0);

    /// <summary>The surface above or below a place, waves included, or null outside of the water.</summary>
    public Vector3? SurfaceAt(Vector3 place) => Find(place)?.Surface;

    /// <summary>Which way the surface points there, or up outside of the water.</summary>
    public Vector3 NormalAt(Vector3 place) => Find(place)?.Normal ?? Vector3.Up;

    /// <summary>Meters below the surface, or 0 above it and outside of the water.</summary>
    public float DepthAt(Vector3 place) =>
        Find(place) is var (surface, _) && place.Y < surface.Y && place.Y > surface.Y - Depth ? surface.Y - place.Y : 0;

    private (Vector3 Surface, Vector3 Normal)? Find(Vector3 place)
    {
        Vector3 surface, normal;
        return Native.Functions.WaterSurface(Entity.Id, &place, &surface, &normal) != 0 ? (surface, normal) : null;
    }
}
