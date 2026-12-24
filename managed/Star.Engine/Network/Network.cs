using System.ComponentModel;
using Star.Runtime;

namespace Star;

/// <summary>Playing together. One of the players is the host, and the others join them.</summary>
public static class Network
{
    public const int DefaultPort = 27050;

    /// <summary>How others see this player. Choose it before Host or Join.</summary>
    public static string PlayerName { get; set; } = "";

    /// <summary>How many times a second places and [Sync] values go out.</summary>
    public static int Rate { get; set; } = 30;

    /// <summary>True from Host, or from the end of Join, until somebody leaves.</summary>
    public static bool IsActive => NetSession.IsActive;

    /// <summary>True for the host, and for who plays alone.</summary>
    public static bool IsHost => NetSession.Me.IsHost;

    /// <summary>True in a server that only runs the game. Nobody looks at it or plays on it, and it is not one of the Players.</summary>
    public static bool IsDedicated => NetSession.IsDedicated;

    public static Connection Me => NetSession.Me;
    public static IReadOnlyList<Connection> Players => NetSession.Players;

    /// <summary>Opens the game that is running to other players.</summary>
    public static bool Host(int mostPlayers = 8, int port = DefaultPort) => NetSession.Host(mostPlayers, port);

    /// <summary>Goes into the game of somebody else, in the scene they are in. It is false when nobody answers.</summary>
    public static Task<bool> Join(string address, int port = DefaultPort) => NetSession.Join(address, port);

    public static void Leave()
    {
        NetSession.StopGathering();
        NetSession.Leave();
    }

    [EditorBrowsable(EditorBrowsableState.Never)]
    public static void OnCall(WrappedMethod method, params object?[] arguments)
    {
        if (NetCalls.Send(method.Object, method.TypeName, method.MethodName, method.GetAttribute<RpcAttribute>()!, arguments))
            method.Resume();
    }

    [EditorBrowsable(EditorBrowsableState.Never)]
    public static T OnCall<T>(WrappedMethod<T> method, params object?[] arguments)
    {
        if (typeof(T) != typeof(Task))
            throw new InvalidOperationException($"{method.TypeName}.{method.MethodName} is an [Rpc], so it cannot return a value");
        return NetCalls.Send(method.Object, method.TypeName, method.MethodName, method.GetAttribute<RpcAttribute>()!, arguments)
                   ? method.Resume()
                   : (T)(object)Task.CompletedTask;
    }
}

public sealed partial class Entity
{
    /// <summary>Who decides what this entity does. It is the owner of the Networked entity it is in.</summary>
    public Connection Owner => NetWorld.OwnerOf(this);

    /// <summary>True when another player is the owner, so this machine only shows it.</summary>
    public bool IsProxy => !Owner.IsMe;

    /// <summary>Changes the owner. The owner of now and the host can do it.</summary>
    public void GiveTo(Connection player) => NetWorld.Give(this, player);
}
