using Star.Runtime;

namespace Star;

public sealed unsafe partial class Joint
{
    /// <summary>The other entity it holds, or null when it holds to the world.</summary>
    public Entity? Target
    {
        get => JoinedTo.Length > 0 ? JoinedTo.StartsWith('.') ? Entity.Near(JoinedTo) : Star.Entity.Find(JoinedTo) : null;
        set => JoinedTo = value is null ? "" : Native.TextAt(Native.Functions.EntityPath(Entity.Id, value.Id));
    }

    /// <summary>Lets go of the two bodies.</summary>
    public void Break() => IsBroken = true;

    /// <summary>Joins them again, in the places they have now.</summary>
    public void Repair() => IsBroken = false;
}
