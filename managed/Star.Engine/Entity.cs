using Star.Runtime;

namespace Star;

public sealed unsafe class Entity : IEquatable<Entity>
{
    internal Entity(ulong id) => Id = id;

    public ulong Id { get; }

    public bool IsValid => Native.Functions.EntityIsValid(Id) != 0;

    public string Name
    {
        get => Native.TextAt(Native.Functions.EntityName(Id));
        set => Native.WithText(value, (text, size) => Native.Functions.EntityRename(Id, (byte*)text, size));
    }

    /// <summary>The entity this one moves with. Changing it keeps the place in the world.</summary>
    public Entity? Parent
    {
        get => From(Native.Functions.EntityParent(Id));
        set => Native.Functions.EntitySetParent(Id, value?.Id ?? 0);
    }

    public IReadOnlyList<Entity> Children => ChildrenOf(Id);

    public Transform Transform =>
        Get<Transform>() ?? throw new InvalidOperationException($"{this} has no Transform");

    public static Entity Create(string name = "Entity", Entity? parent = null)
    {
        ulong id = 0;
        Native.WithText(name,
                        (text, size) => id = Native.Functions.EntityCreate((byte*)text, size, parent?.Id ?? 0));
        var entity = new Entity(id);
        entity.Add<Transform>();
        return entity;
    }

    /// <summary>Finds an entity by name, or by a path such as "Room/Door".</summary>
    public static Entity? Find(string name)
    {
        ulong id = 0;
        Native.WithText(name, (text, size) => id = Native.Functions.EntityFind((byte*)text, size));
        return From(id);
    }

    public T? Get<T>() where T : Component => ScriptType.IsScript(typeof(T)) ? ScriptWorld.Find<T>(Id)
                                              : Has<T>()                     ? EngineComponent<T>.Of(this)
                                                                             : null;

    public bool Has<T>() where T : Component => ScriptType.IsScript(typeof(T))
                                                    ? ScriptWorld.Find<T>(Id) != null
                                                    : Native.Functions.ComponentHas(Id, EngineComponent<T>.Id) != 0;

    /// <summary>Adds a component, or returns the one that is already there.</summary>
    public T Add<T>() where T : Component
    {
        if (ScriptType.IsScript(typeof(T)))
            return ScriptWorld.Find<T>(Id) ?? (T)(Component)ScriptWorld.Add(this, typeof(T));
        if (Native.Functions.ComponentAdd(Id, EngineComponent<T>.Id) == 0)
            throw new InvalidOperationException($"{this} no longer exists");
        return EngineComponent<T>.Of(this);
    }

    public void Remove<T>() where T : Component
    {
        var id = ScriptType.IsScript(typeof(T)) ? ScriptWorld.Find<T>(Id)?.TypeId ?? 0 : EngineComponent<T>.Id;
        if (id != 0)
            Native.Functions.ComponentRemove(Id, id);
    }

    /// <summary>Copies this entity with its components, scripts and children.</summary>
    public Entity Clone()
    {
        ScriptWorld.StoreValues(this);
        return From(Native.Functions.EntityClone(Id)) ?? throw new InvalidOperationException($"{this} no longer exists");
    }

    /// <summary>Removes this entity and its children when every script has finished this step.</summary>
    public void Destroy() => ScriptWorld.DestroyLater(this);

    public bool Equals(Entity? other) => other is not null && other.Id == Id;

    public override bool Equals(object? other) => Equals(other as Entity);

    public override int GetHashCode() => Id.GetHashCode();

    public override string ToString() => IsValid ? $"\"{Name}\"" : "a destroyed entity";

    public static bool operator ==(Entity? a, Entity? b) => a?.Id == b?.Id;

    public static bool operator !=(Entity? a, Entity? b) => !(a == b);

    internal static Entity? From(ulong id) => id != 0 ? new Entity(id) : null;

    internal static IReadOnlyList<Entity> ChildrenOf(ulong id) =>
        Native.ReadIds((ids, capacity) => Native.Functions.EntityChildren(id, (ulong*)ids, capacity));
}
