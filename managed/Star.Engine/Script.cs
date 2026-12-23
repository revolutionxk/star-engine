using Star.Runtime;

namespace Star;

/// <summary>Code that lives on an entity. Every method is optional.</summary>
public abstract class Script : Component
{
    internal ScriptType Description { get; set; } = null!;
    internal bool HasStarted { get; set; }
    internal LoadingStep? Step { get; set; }
    internal bool IsAlive { get; set; } = true;
    internal ProblemLog Problems { get; } = new();

    internal override ulong TypeId => Description.Id;

    /// <summary>Runs before OnStart, and the game waits for it with the loading screen open. Good for work that takes long,
    /// such as making a level. Write step.Title and step.Progress for the screen, and "await Task.Yield()" now and then
    /// to let it draw.</summary>
    protected internal virtual Task OnLoad(LoadingStep step) => Task.CompletedTask;

    /// <summary>Runs once, before the first update.</summary>
    protected internal virtual void OnStart() { }

    /// <summary>Runs on every frame. Multiply by Time.Delta.</summary>
    protected internal virtual void OnUpdate() { }

    /// <summary>Runs after the OnUpdate of every script. Good for cameras.</summary>
    protected internal virtual void OnLateUpdate() { }

    /// <summary>Runs before every physics step. Good for forces and velocities.</summary>
    protected internal virtual void OnFixedUpdate() { }

    protected internal virtual void OnDestroy() { }

    protected internal virtual void OnCollisionStart(Collision collision) { }

    protected internal virtual void OnCollisionStop(Collision collision) { }

    protected internal virtual void OnTriggerEnter(Entity other) { }

    protected internal virtual void OnTriggerExit(Entity other) { }

    /// <summary>Runs when the Joint of this entity is torn apart by a force above its strength.</summary>
    protected internal virtual void OnJointBreak() { }

    /// <summary>Runs while the entity is selected in the editor, with the game stopped too. Draw with DebugOverlay what the properties mean, such as a reach.</summary>
    protected internal virtual void OnDrawGizmos() { }

    /// <summary>Runs when the animation of this entity, or of one inside it, gets to an event such as a step.</summary>
    protected internal virtual void OnAnimationEvent(string name) { }
}

/// <summary>What was touched, where, which way the surface points, and how fast the two came together in meters per second.</summary>
public readonly record struct Collision(Entity Other, Vector3 Point, Vector3 Normal, float Speed);
