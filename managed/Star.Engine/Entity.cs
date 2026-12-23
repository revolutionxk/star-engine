using Star.Runtime;

namespace Star;

public sealed unsafe partial class Entity : IEquatable<Entity>
{
    internal Entity(ulong id) => Id = id;

    public ulong Id { get; }

    public bool IsValid => Native.Functions.EntityIsValid(Id) != 0;

    public string Name
    {
        get => Native.TextAt(Native.Functions.EntityName(Id));
        set
        {
            Structure.Change();
            Native.WithText(value, (text, size) => Native.Functions.EntityRename(Id, (byte*)text, size));
        }
    }

    /// <summary>The entity this one moves with. Changing it keeps the place in the world.</summary>
    public Entity? Parent
    {
        get => From(Native.Functions.EntityParent(Id));
        set
        {
            Structure.Change();
            Native.Functions.EntitySetParent(Id, value?.Id ?? 0);
        }
    }

    public IReadOnlyList<Entity> Children => ChildrenOf(Id);

    public Transform Transform =>
        Get<Transform>() ?? throw new InvalidOperationException($"{this} has no Transform");

    public static Entity Create(string name = "Entity", Entity? parent = null)
    {
        Structure.Change();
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
        Native.WithText(name, (text, size) => id = Native.Functions.EntityFind(0, (byte*)text, size));
        return From(id);
    }

    /// <summary>Finds an entity from this one, such as "./Body/Head" or "../Door".</summary>
    public Entity? Near(string path)
    {
        ulong id = 0;
        Native.WithText(path.StartsWith('.') ? path : "./" + path, (text, size) => id = Native.Functions.EntityFind(Id, (byte*)text, size));
        return From(id);
    }

    public T? Get<T>() where T : Component => ScriptType.IsScript(typeof(T)) ? ScriptWorld.Find<T>(Id)
                                              : Has<T>()                     ? EngineComponent<T>.Of(this)
                                                                             : null;

    /// <summary>Works for scripts, for components of the engine and for your own.</summary>
    public bool Has<T>() => ScriptType.IsScript(typeof(T))
                                ? ScriptWorld.Find(Id, typeof(T)) != null
                                : Native.Functions.ComponentHas(Id, ComponentId<T>.Value) != 0;

    /// <summary>Adds a component, or returns the one that is already there.</summary>
    public T Add<T>() where T : Component
    {
        if (ScriptType.IsScript(typeof(T)))
            return ScriptWorld.Find<T>(Id) ?? (T)(Component)ScriptWorld.Add(this, typeof(T));
        Structure.Change();
        if (Native.Functions.ComponentAdd(Id, EngineComponent<T>.Id) == 0)
            throw new InvalidOperationException($"{this} no longer exists");
        return EngineComponent<T>.Of(this);
    }

    /// <summary>The values of a component, in the scene itself. Use it at once: it moves when components are added.</summary>
    public ref T Data<T>() where T : unmanaged, IComponent
    {
        var data = (T*)Native.Functions.ComponentData(Id, ComponentId<T>.Value);
        if (data == null)
            throw new InvalidOperationException($"{this} has no {typeof(T).Name}");
        return ref *data;
    }

    /// <summary>Adds a component with its first values, or finds the one that is already there.</summary>
    public ref T AddData<T>() where T : unmanaged, IComponent
    {
        Structure.Change();
        if (Native.Functions.ComponentAdd(Id, ComponentId<T>.Value) == 0)
            throw new InvalidOperationException($"{typeof(T).Name} was not added to {this}");
        return ref Data<T>();
    }

    public Entity Set<T>(T value) where T : unmanaged, IComponent
    {
        AddData<T>() = value;
        return this;
    }

    public void Remove<T>()
    {
        Structure.Change();
        var id = ScriptType.IsScript(typeof(T)) ? ScriptWorld.Find(Id, typeof(T))?.TypeId ?? 0 : ComponentId<T>.Value;
        if (id != 0)
            Native.Functions.ComponentRemove(Id, id);
    }

    /// <summary>Copies this entity with its components, scripts and children.</summary>
    public Entity Clone()
    {
        Structure.Change();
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
