using Star.Runtime;

namespace Star;

/// <summary>Goes on a field or a property of a script inside a Networked entity. Its owner changes it, and everybody gets the new value.</summary>
[AttributeUsage(AttributeTargets.Field | AttributeTargets.Property)]
public sealed class SyncAttribute : Attribute
{
    /// <summary>The host changes it, whoever the owner is. Good for health and points.</summary>
    public bool FromHost { get; init; }
}

public enum To
{
    /// <summary>Every player, this one too.</summary>
    Everyone,

    /// <summary>Every player but this one.</summary>
    Others,
    Host,
    Owner,
}

/// <summary>Goes on a method that returns nothing. Calling it runs the method on other machines, with the same arguments.</summary>
[AttributeUsage(AttributeTargets.Method)]
[CodeGenerator(CodeGeneratorFlags.WrapMethod | CodeGeneratorFlags.Instance | CodeGeneratorFlags.Static, "Star.Network.OnCall")]
public sealed class RpcAttribute(To to = To.Everyone) : Attribute
{
    public To To { get; } = to;

    /// <summary>Gets there sooner, or never. Good for what happens many times a second.</summary>
    public bool IsQuick { get; init; }
}

public static class Rpc
{
    /// <summary>Who called the [Rpc] that runs now.</summary>
    public static Connection Caller => NetCalls.Caller ?? Network.Me;
}
