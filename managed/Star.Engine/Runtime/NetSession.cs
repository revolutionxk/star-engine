using System.Diagnostics;

namespace Star.Runtime;

internal enum NetMessage : byte
{
    Hello,
    Welcome,
    Refused,
    Scene,
    Ready,
    PlayerJoined,
    PlayerLeft,
    Entered,
    Spawn,
    Destroy,
    Owner,
    Places,
    Values,
    Call,
}

internal enum NetPart : byte
{
    Own,
    Host,
    Guest,
    Server,
}

internal static class NetSession
{
    public const int HostNumber = 1;
    private const int Protocol = 2;
    private const int MostPlayers = 8;
    private const double SecondsToAnswer = 8;
    private const double SecondsBetweenTries = 0.5;

    private static readonly List<Connection> All = [];
    private static readonly Stopwatch Clock = Stopwatch.StartNew();
    private static TaskCompletionSource<bool>? _joining;
    private static double _joinedAt;
    private static int _lastNumber = HostNumber;
    private static uint _host;
    private static bool _hostPlays = true;
    private static bool _isGathering = true;
    private static double _triedAt;

    static NetSession() => Forget();

    public static Connection Me { get; private set; } = null!;
    public static bool IsDedicated => Native.NetworkPart() == NetPart.Server;
    public static IReadOnlyList<Connection> Players => _hostPlays ? All : All.FindAll(player => !player.IsHost);
    public static bool IsActive { get; private set; }
    public static bool IsEntering { get; private set; }
    public static byte SceneToOpen { get; private set; }
    public static double Now => Clock.Elapsed.TotalSeconds;

    public static Connection? Find(int number) => All.Find(player => player.Number == number);

    public static bool Host(int mostPlayers, int port)
    {
        if (Native.NetworkPart() == NetPart.Guest)
            return false;
        Leave();
        if (!Native.HostNetwork(port, mostPlayers))
            return false;
        Forget();
        IsActive = true;
        Log.Info($"Others can join on port {port}");
        return true;
    }

    public static Task<bool> Join(string address, int port)
    {
        Leave();
        Forget();
        if (!Native.JoinNetwork(address, port))
            return Task.FromResult(false);
        _joining = new TaskCompletionSource<bool>();
        _joinedAt = Now;
        return _joining.Task;
    }

    public static void Leave()
    {
        if (!IsActive && _joining == null)
            return;
        Native.LeaveNetwork();
        Close(tells: false);
    }

    public static void StopGathering() => _isGathering = false;

    public static void End() => _isGathering = true;

    private static void Gather()
    {
        var part = Native.NetworkPart();
        if (!_isGathering || part == NetPart.Own || IsActive || _joining != null || Now - _triedAt < SecondsBetweenTries)
            return;
        _triedAt = Now;
        if (part == NetPart.Guest)
        {
            _ = Join("127.0.0.1", Network.DefaultPort);
            return;
        }
        StopGathering();
        Host(MostPlayers, Network.DefaultPort);
    }

    public static void BeginScene()
    {
        if (!Native.NetworkIsOpen() && (IsActive || _joining != null))
            Forget();
        NetWorld.Begin();
        if (!IsActive)
            return;
        if (!Me.IsHost)
            return;
        foreach (var player in All)
            player.IsReady = player.IsMe;
        SendToOthers(NetMessage.Scene, WriteScene, always: true);
    }

    public static void EnterScene()
    {
        NetWorld.FindSceneEntities();
        if (IsActive && !Me.IsHost)
            SendToHost(NetMessage.Ready, message => message.Write(Native.SceneFile()));
    }

    public static void Receive()
    {
        Gather();
        while (Native.NextNetworkEvent(out var peer, out var kind) is { } data)
            switch (kind)
            {
                case 1: Meet(peer); break;
                case 2: Lose(peer); break;
                case 3: Read(peer, data); break;
            }
        if (_joining != null && !IsActive && Now - _joinedAt > SecondsToAnswer)
        {
            Native.LeaveNetwork();
            Close(tells: false);
        }
    }

    public static byte[] Pack(NetMessage kind, Action<BinaryWriter> write)
    {
        using var bytes = new MemoryStream();
        using var message = new BinaryWriter(bytes);
        message.Write((byte)kind);
        write(message);
        message.Flush();
        return bytes.ToArray();
    }

    public static void SendToHost(NetMessage kind, Action<BinaryWriter> write, bool isQuick = false) =>
        Native.SendNetwork(_host, Pack(kind, write), isQuick);

    public static void SendToOthers(NetMessage kind, Action<BinaryWriter> write, bool isQuick = false, Connection? except = null, bool always = false) =>
        PassOn(Pack(kind, write), isQuick, except, always);

    public static void PassOn(byte[] message, bool isQuick, Connection? except = null, bool always = false)
    {
        if (!Me.IsHost)
        {
            Native.SendNetwork(_host, message, isQuick);
            return;
        }
        foreach (var player in All)
            if (!player.IsMe && player != except && (player.IsReady || always))
                Native.SendNetwork(player.Peer, message, isQuick);
    }

    public static void SendTo(Connection player, NetMessage kind, Action<BinaryWriter> write) =>
        Native.SendNetwork(Me.IsHost ? player.Peer : _host, Pack(kind, write), isQuick: false);

    private static void Meet(uint peer)
    {
        if (IsActive && Me.IsHost)
            return;
        _host = peer;
        SendToHost(NetMessage.Hello, message =>
        {
            message.Write(Protocol);
            message.Write(NetTypes.Layout);
            message.Write(Network.PlayerName);
        });
    }

    private static void Lose(uint peer)
    {
        if (!IsActive || !Me.IsHost)
        {
            Native.LeaveNetwork();
            Close(tells: IsActive);
            return;
        }
        if (All.Find(player => player.Peer == peer) is not { } gone)
            return;
        All.Remove(gone);
        if (!gone.IsReady)
            return;
        SendToOthers(NetMessage.PlayerLeft, message => message.Write(gone.Number));
        NetWorld.Release(gone);
        Tell(listener => listener.OnPlayerLeft(gone));
    }

    private static void Read(uint peer, byte[] data)
    {
        using var message = new BinaryReader(new MemoryStream(data));
        try
        {
            var kind = (NetMessage)message.ReadByte();
            if (kind == NetMessage.Hello && IsActive && Me.IsHost)
            {
                Welcome(peer, message);
                return;
            }
            var sender = Me.IsHost && IsActive ? All.Find(player => player.Peer == peer) : Find(HostNumber);
            switch (kind)
            {
                case NetMessage.Welcome when !IsActive: Settle(message); break;
                case NetMessage.Refused when !IsActive: Log.Warning($"The host did not let you in: {message.ReadString()}"); Lose(peer); break;
                case NetMessage.Scene when IsActive && !Me.IsHost: Follow(message); break;
                case NetMessage.Ready when IsActive && Me.IsHost && sender != null: LetIn(sender, message.ReadString()); break;
                case NetMessage.Entered when IsEntering: Enter(); break;
                case NetMessage.PlayerJoined when IsActive && !Me.IsHost: MeetPlayer(new Connection(message.ReadInt32(), message.ReadString())); break;
                case NetMessage.PlayerLeft when IsActive && !Me.IsHost: LosePlayer(message.ReadInt32()); break;
                case >= NetMessage.Spawn when IsActive && sender != null: NetWorld.Read(kind, message, sender, data); break;
            }
        }
        catch (Exception exception) when (exception is IOException or InvalidDataException or ArgumentException or FormatException)
        {
            Log.Warning($"A message from the network was not understood: {exception.Message}");
        }
    }

    private static void Welcome(uint peer, BinaryReader hello)
    {
        var protocol = hello.ReadInt32();
        var layout = hello.ReadUInt32();
        var name = hello.ReadString();
        if (protocol != Protocol || layout != NetTypes.Layout)
        {
            Native.SendNetwork(peer, Pack(NetMessage.Refused, message => message.Write("the two games are not the same version")), isQuick: false);
            return;
        }
        var player = new Connection(++_lastNumber, name) { Peer = peer };
        All.Add(player);
        SendTo(player, NetMessage.Welcome, message =>
        {
            message.Write(player.Number);
            message.Write(_hostPlays);
            var others = All.Where(other => other.IsReady).ToArray();
            message.Write(others.Length);
            foreach (var other in others)
                WritePlayer(message, other);
            WriteScene(message);
        });
    }

    private static void WritePlayer(BinaryWriter message, Connection player)
    {
        message.Write(player.Number);
        message.Write(player.Name);
    }

    private static void WriteScene(BinaryWriter message)
    {
        message.Write(NetWorld.SceneNumber);
        message.Write(Native.SceneFile());
    }

    private static void Settle(BinaryReader message)
    {
        All.Clear();
        Me = new Connection(message.ReadInt32(), Network.PlayerName) { IsReady = true };
        _hostPlays = message.ReadBoolean();
        for (var count = message.ReadInt32(); count > 0; --count)
            All.Add(new Connection(message.ReadInt32(), message.ReadString()) { IsReady = true });
        All[0].Peer = _host;
        All.Add(Me);
        IsActive = true;
        Follow(message);
    }

    private static void Follow(BinaryReader message)
    {
        IsEntering = true;
        SceneToOpen = message.ReadByte();
        Scene.Open(message.ReadString());
    }

    private static void LetIn(Connection player, string scene)
    {
        if (scene != Native.SceneFile() || player.IsReady)
            return;
        NetWorld.Introduce(player);
        SendTo(player, NetMessage.Entered, _ => { });
        foreach (var other in All)
            if (other.IsReady && !other.IsMe)
                SendTo(player, NetMessage.PlayerJoined, message => WritePlayer(message, other));
        SendToOthers(NetMessage.PlayerJoined, message => WritePlayer(message, player));
        player.IsReady = true;
        Tell(listener => listener.OnPlayerJoined(player));
    }

    private static void Enter()
    {
        IsEntering = false;
        if (_joining == null)
            return;
        var joining = _joining;
        _joining = null;
        joining.SetResult(true);
        Tell(listener => listener.OnPlayerJoined(Me));
    }

    private static void MeetPlayer(Connection player)
    {
        if (Find(player.Number) != null)
            return;
        player.IsReady = true;
        All.Add(player);
        Tell(listener => listener.OnPlayerJoined(player));
    }

    private static void LosePlayer(int number)
    {
        if (Find(number) is not { } gone)
            return;
        All.Remove(gone);
        Tell(listener => listener.OnPlayerLeft(gone));
    }

    private static void Close(bool tells)
    {
        var joining = _joining;
        Forget();
        NetWorld.KeepAll();
        joining?.SetResult(false);
        if (tells)
            Tell(listener => listener.OnDisconnected());
    }

    private static void Forget()
    {
        _joining = null;
        _host = 0;
        _lastNumber = HostNumber;
        IsActive = IsEntering = false;
        _hostPlays = !IsDedicated;
        Me = new Connection(HostNumber, _hostPlays ? Network.PlayerName : "Server") { IsReady = true };
        All.Clear();
        All.Add(Me);
    }

    private static void Tell(Action<INetworkListener> news) => ScriptWorld.Tell(news, nameof(INetworkListener));
}
