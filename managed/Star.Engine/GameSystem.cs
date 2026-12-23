using Star.Runtime;

namespace Star;

/// <summary>Marks a struct as a component. It lives in the scene, holds plain values, and shows its [Property] fields in the inspector.</summary>
public interface IComponent;

/// <summary>Code that works on many entities at once. One of each runs in every scene, before the scripts.</summary>
public abstract partial class GameSystem
{
    internal bool HasStarted { get; set; }
    internal LoadingStep? Step { get; set; }
    internal ProblemLog Problems { get; } = new();

    /// <summary>Runs before OnStart, and the game waits for it with the loading screen open.</summary>
    protected internal virtual Task OnLoad(LoadingStep step) => Task.CompletedTask;

    protected internal virtual void OnStart() { }

    protected internal virtual void OnUpdate() { }

    protected internal virtual void OnLateUpdate() { }

    protected internal virtual void OnFixedUpdate() { }

    protected internal virtual void OnDestroy() { }

    /// <summary>Runs the work when the current Each ends. Entities gain, lose and change components there.</summary>
    protected static void Later(Action work) => Scene.Later(work);
}

/// <summary>Systems with a lower number run first. The others are 0.</summary>
[AttributeUsage(AttributeTargets.Class)]
public sealed class OrderAttribute(int number) : Attribute
{
    public int Number { get; } = number;
}

/// <summary>An entity as a plain number, so that components can hold it.</summary>
public readonly record struct EntityId(ulong Value)
{
    public Entity Entity => new(Value);

    public static implicit operator EntityId(Entity? entity) => new(entity?.Id ?? 0);

    public static implicit operator Entity(EntityId id) => id.Entity;
}
