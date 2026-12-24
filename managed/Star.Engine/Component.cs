using System.Text;
using Star.Runtime;

namespace Star;

public abstract unsafe class Component
{
    private Transform? _transform;

    public Entity Entity { get; internal set; } = null!;

    /// <summary>True when another player decides what this does, and this machine only shows it.</summary>
    public bool IsProxy => Entity.IsProxy;

    public Transform Transform => _transform ??= Entity.Transform;

    public bool IsValid => Entity.IsValid && Native.Functions.ComponentHas(Entity.Id, TypeId) != 0;

    internal abstract ulong TypeId { get; }

    internal byte* Field(int offset)
    {
        var data = (byte*)Native.Functions.ComponentData(Entity.Id, TypeId);
        return data != null
                   ? data + offset
                   : throw new InvalidOperationException($"{Entity} no longer has a {GetType().Name}");
    }

    internal string Text(string key)
    {
        fixed (byte* name = Encoding.UTF8.GetBytes(key + '\0'))
            return Native.TextAt(Native.Functions.ComponentText(Entity.Id, TypeId, name));
    }

    internal void SetText(string key, string value)
    {
        var text = Encoding.UTF8.GetBytes(value);
        fixed (byte* name = Encoding.UTF8.GetBytes(key + '\0'), start = text)
            Native.Functions.SetComponentText(Entity.Id, TypeId, name, start, text.Length);
    }

    public override string ToString() => $"{GetType().Name} of {Entity}";
}
