namespace Star;

public sealed partial class Decal
{
    /// <summary>Puts a prefab that has a Decal on what a raycast hit, such as the mark of a bullet. It faces out of the surface, turned by chance when no degrees are given, and goes along with what it is on.</summary>
    public static Decal Place(Prefab prefab, RayHit hit, float? degrees = null)
    {
        var turn = Quaternion.Around(Vector3.Forward, degrees ?? Random.Shared.NextSingle() * 360);
        return prefab.Spawn<Decal>(hit.Point, Quaternion.LookingAlong(-hit.Normal) * turn, hit.Entity);
    }
}
