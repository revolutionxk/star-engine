using Star.Runtime;

namespace Star;

public sealed unsafe partial class Terrain
{
    /// <summary>The ground above or below a place, or null outside of the terrain.</summary>
    public Vector3? SurfaceAt(Vector3 place) => Find(place)?.Surface;

    /// <summary>Which way the ground points there, or up outside of the terrain.</summary>
    public Vector3 NormalAt(Vector3 place) => Find(place)?.Normal ?? Vector3.Up;

    private (Vector3 Surface, Vector3 Normal)? Find(Vector3 place)
    {
        Vector3 surface, normal;
        return Native.Functions.TerrainSurface(Entity.Id, &place, &surface, &normal) != 0 ? (surface, normal) : null;
    }
}
