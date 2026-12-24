using Star.Runtime;

namespace Star;

/// <summary>Somebody in the game, on this machine or on another.</summary>
public sealed class Connection
{
    internal Connection(int number, string name)
    {
        Number = number;
        Name = name.Length > 0 ? name : $"Player {number}";
    }

    /// <summary>1 is the host. The number of who leaves is not used again.</summary>
    public int Number { get; }

    public string Name { get; }
    public bool IsHost => Number == NetSession.HostNumber;
    public bool IsMe => ReferenceEquals(this, Network.Me);

    /// <summary>Milliseconds to the other side and back. The host knows it for everyone, and the others only for the host.</summary>
    public int Ping => Peer != 0 ? Native.RoundTripOf(Peer) : 0;

    public override string ToString() => Name;

    internal uint Peer { get; set; }
    internal bool IsReady { get; set; }
}

/// <summary>Goes on a script or a system that wants to know who comes and goes.</summary>
public interface INetworkListener
{
    /// <summary>The scene of the player is open. It runs on every machine, and the host gives them something to play with here.</summary>
    void OnPlayerJoined(Connection player) { }

    void OnPlayerLeft(Connection player) { }

    /// <summary>The game with the host is over. The scene stays open, and everything in it belongs to this machine.</summary>
    void OnDisconnected() { }
}
