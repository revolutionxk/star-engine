namespace Star.Runtime;

internal sealed class NetEntity(uint number, Entity entity, int owner, Prefab? prefab)
{
    public uint Number { get; } = number;
    public Entity Entity { get; } = entity;
    public Prefab? Prefab { get; } = prefab;
    public List<(ulong Entity, ulong Type)> Parts { get; } = [];
    public Dictionary<int, byte[]> Sent { get; } = [];
    public NetPlaces Places { get; } = new();
    public int Owner { get; set; } = owner;
    public Vector3 SentPosition { get; set; }
    public Quaternion SentRotation { get; set; }
    public int TimesToRepeat { get; set; }
    public bool WasDynamic { get; set; }

    public bool IsMine => Owner == NetSession.Me.Number;
}

internal static class NetWorld
{
    private const int NumbersOfPlayer = 20;
    private const int TimesAPlaceRepeats = 4;
    private const int MostInOneMessage = 44;
    private const float Still = 0.0005f;

    private static readonly Dictionary<uint, NetEntity> ByNumber = [];
    private static readonly Dictionary<ulong, NetEntity> ByEntity = [];
    private static readonly HashSet<ulong> Alone = [];
    private static readonly Dictionary<int, NetClock> Clocks = [];
    private static uint _spawned;
    private static uint _inScene;
    private static double _nextPlaces;

    public static byte SceneNumber { get; private set; }

    public static void Begin()
    {
        ByNumber.Clear();
        ByEntity.Clear();
        Alone.Clear();
        Clocks.Clear();
        _inScene = 0;
        if (NetSession.Me.IsHost)
            ++SceneNumber;
        else
            SceneNumber = NetSession.SceneToOpen;
    }

    public static void FindSceneEntities()
    {
        foreach (var entity in Scene.All<Networked>().Select(networked => networked.Entity).OrderBy(PathOf, StringComparer.Ordinal))
            Keep(new NetEntity(++_inScene, entity, NetSession.HostNumber, null));
    }

    public static Connection OwnerOf(Entity entity) =>
        Around(entity) is { } net ? NetSession.Find(net.Owner) ?? NetSession.Me : NetSession.Me;

    public static uint NumberOf(Entity? entity)
    {
        if (entity is null)
            return 0;
        if (!ByEntity.ContainsKey(entity.Id))
            FindNew();
        return ByEntity.TryGetValue(entity.Id, out var net) ? net.Number : 0;
    }

    public static Entity? Find(uint number) => ByNumber.GetValueOrDefault(number)?.Entity;

    public static (uint Number, byte Part) PlaceOf(Script script)
    {
        FindNew();
        if (Around(script.Entity) is not { } net)
            return default;
        var part = net.Parts.IndexOf((script.Entity.Id, script.TypeId));
        return part >= 0 ? (net.Number, (byte)part) : default;
    }

    public static Script? ScriptAt(uint number, byte part) =>
        ByNumber.TryGetValue(number, out var net) && part < net.Parts.Count ? ScriptWorld.Find(net.Parts[part].Entity, net.Parts[part].Type) : null;

    public static void Give(Entity entity, Connection player)
    {
        FindNew();
        if (!NetSession.IsActive || Around(entity) is not { } net || net.Owner == player.Number)
            return;
        if (!net.IsMine && !NetSession.Me.IsHost)
        {
            Log.Warning($"{entity} belongs to {OwnerOf(entity)}, so only they and the host can give it away");
            return;
        }
        SendChanges();
        net.Owner = player.Number;
        Settle(net);
        NetSession.SendToOthers(NetMessage.Owner, message => WriteOwner(message, net));
    }

    public static void Release(Connection gone)
    {
        foreach (var net in ByNumber.Values.Where(net => net.Owner == gone.Number).ToArray())
            if (net.Entity.IsValid && net.Entity.Get<Networked>() is { Stays: true })
                Give(net.Entity, NetSession.Me);
            else
                Remove(net, isTold: true);
    }

    public static void KeepAll()
    {
        foreach (var net in ByNumber.Values)
        {
            net.Owner = NetSession.HostNumber;
            if (net.Entity.IsValid)
                Settle(net);
        }
    }

    public static void Show()
    {
        if (!NetSession.IsActive)
            return;
        foreach (var net in ByNumber.Values)
            if (!net.IsMine && net.Entity.IsValid && net.Places.At(NetSession.Now) is { } place)
            {
                net.Entity.Transform.WorldPosition = place.Position;
                net.Entity.Transform.WorldRotation = place.Rotation;
            }
    }

    public static void Send()
    {
        if (!NetSession.IsActive || NetSession.IsEntering || NetSession.Now < _nextPlaces)
            return;
        _nextPlaces = Math.Max(_nextPlaces + 1.0 / Math.Max(Network.Rate, 1), NetSession.Now);
        SendChanges();
        SendPlaces();
    }

    public static void SendChanges()
    {
        if (!NetSession.IsActive || NetSession.IsEntering)
            return;
        FindNew();
        foreach (var net in ByNumber.Values.ToArray())
        {
            if (!net.Entity.IsValid)
            {
                Remove(net, isTold: net.IsMine || NetSession.Me.IsHost);
                continue;
            }
            var changed = ChangesOf(net, onlyNew: true);
            if (changed.Count > 0)
                NetSession.SendToOthers(NetMessage.Values, message =>
                {
                    WriteStart(message, net);
                    WriteValues(message, changed);
                });
        }
    }

    public static void Introduce(Connection player)
    {
        SendChanges();
        for (uint number = 1; number <= _inScene; ++number)
            if (!ByNumber.ContainsKey(number))
                NetSession.SendTo(player, NetMessage.Destroy, message => WriteStart(message, number));
        foreach (var net in ByNumber.Values.OrderBy(net => net.Number))
        {
            NetSession.SendTo(player, NetMessage.Spawn, message => WriteSpawn(message, net));
            net.TimesToRepeat = TimesAPlaceRepeats;
        }
    }

    public static void Read(NetMessage kind, BinaryReader message, Connection sender, byte[] data)
    {
        if (message.ReadByte() != SceneNumber)
            return;
        switch (kind)
        {
            case NetMessage.Call: NetCalls.Read(message, sender, data); return;
            case NetMessage.Places: ReadPlaces(message, sender, data); return;
        }
        var number = message.ReadUInt32();
        var net = ByNumber.GetValueOrDefault(number);
        var isAllowed = sender.IsHost || (net != null ? net.Owner == sender.Number : kind == NetMessage.Spawn && number >> NumbersOfPlayer == sender.Number);
        if (!isAllowed)
            return;
        if (NetSession.Me.IsHost)
            NetSession.PassOn(data, isQuick: false, except: sender);
        switch (kind)
        {
            case NetMessage.Spawn: ReadSpawn(message, number, net); break;
            case NetMessage.Destroy when net != null: Remove(net, isTold: false); break;
            case NetMessage.Values when net != null: ReadValues(message, net); break;
            case NetMessage.Owner when net != null:
                net.Owner = message.ReadInt32();
                Settle(net);
                break;
        }
    }

    private static NetEntity? Around(Entity entity)
    {
        for (Entity? step = entity; step is not null; step = step.Parent)
            if (ByEntity.TryGetValue(step.Id, out var net))
                return net;
        return null;
    }

    private static string PathOf(Entity entity) => (entity.Parent is { } parent ? PathOf(parent) + "/" : "") + entity.Name;

    private static void FindNew()
    {
        if (!NetSession.IsActive || NetSession.IsEntering)
            return;
        foreach (var networked in Scene.All<Networked>())
        {
            var entity = networked.Entity;
            if (ByEntity.ContainsKey(entity.Id) || Alone.Contains(entity.Id))
                continue;
            if (Prefab.Of(entity) is not { } prefab)
            {
                Alone.Add(entity.Id);
                Log.Warning($"{entity} is Networked, but it was not made by Prefab.Spawn. Nobody else sees it");
                continue;
            }
            var net = new NetEntity((uint)NetSession.Me.Number << NumbersOfPlayer | ++_spawned, entity, NetSession.Me.Number, prefab);
            Keep(net);
            foreach (var (key, value) in ChangesOf(net, onlyNew: false))
                net.Sent[key] = value;
            NetSession.SendToOthers(NetMessage.Spawn, message => WriteSpawn(message, net));
        }
    }

    private static void Keep(NetEntity net)
    {
        ByNumber[net.Number] = net;
        ByEntity[net.Entity.Id] = net;
        AddParts(net, net.Entity, isRoot: true);
        Settle(net);
    }

    private static void AddParts(NetEntity net, Entity entity, bool isRoot)
    {
        if (!isRoot && entity.Has<Networked>())
            return;
        net.Parts.AddRange(ScriptWorld.On(entity.Id).Select(script => (entity.Id, script.TypeId)));
        foreach (var child in entity.Children)
            AddParts(net, child, isRoot: false);
    }

    private static void Settle(NetEntity net)
    {
        net.Places.Clear();
        net.TimesToRepeat = TimesAPlaceRepeats;
        if (net.Entity.Get<RigidBody>() is not { } body)
            return;
        if (net.IsMine)
        {
            if (net.WasDynamic)
                body.Motion = RigidBodyMotion.Dynamic;
            net.WasDynamic = false;
        }
        else if (body.Motion == RigidBodyMotion.Dynamic)
        {
            net.WasDynamic = true;
            body.Motion = RigidBodyMotion.Kinematic;
        }
    }

    private static void Remove(NetEntity net, bool isTold)
    {
        ByNumber.Remove(net.Number);
        ByEntity.Remove(net.Entity.Id);
        if (isTold)
            NetSession.SendToOthers(NetMessage.Destroy, message => WriteStart(message, net));
        if (net.Entity.IsValid)
            net.Entity.Destroy();
    }

    private static List<(int Key, byte[] Value)> ChangesOf(NetEntity net, bool onlyNew)
    {
        var changes = new List<(int, byte[])>();
        for (var part = 0; part < net.Parts.Count; ++part)
        {
            if (ScriptWorld.Find(net.Parts[part].Entity, net.Parts[part].Type) is not { } script)
                continue;
            var members = script.Description.Synced;
            for (var i = 0; i < members.Length; ++i)
            {
                if (onlyNew && !(members[i].IsFromHost ? NetSession.Me.IsHost : net.IsMine))
                    continue;
                var key = part << 8 | i;
                var value = members[i].Pack(script);
                if (onlyNew && net.Sent.TryGetValue(key, out var sent) && sent.AsSpan().SequenceEqual(value))
                    continue;
                if (onlyNew)
                    net.Sent[key] = value;
                changes.Add((key, value));
            }
        }
        return changes;
    }

    private static bool AreApart(Quaternion a, Quaternion b) =>
        MathF.Abs(a.X * b.X + a.Y * b.Y + a.Z * b.Z + a.W * b.W) < 1 - Still * Still;

    private static void SendPlaces()
    {
        var moving = new List<NetEntity>();
        foreach (var net in ByNumber.Values)
        {
            if (!net.IsMine || net.Entity.Get<Networked>() is not { SendsItsPlace: true })
                continue;
            var transform = net.Entity.Transform;
            var position = transform.WorldPosition;
            var rotation = transform.WorldRotation;
            if ((position - net.SentPosition).Length > Still || AreApart(rotation, net.SentRotation))
                net.TimesToRepeat = TimesAPlaceRepeats;
            if (net.TimesToRepeat-- <= 0)
                continue;
            net.SentPosition = position;
            net.SentRotation = rotation;
            moving.Add(net);
        }
        foreach (var some in moving.Chunk(MostInOneMessage))
            NetSession.SendToOthers(NetMessage.Places, message =>
            {
                message.Write(SceneNumber);
                message.Write(NetSession.Me.Number);
                message.Write(NetSession.Now);
                message.Write((byte)some.Length);
                foreach (var net in some)
                {
                    message.Write(net.Number);
                    WritePlace(message, net.SentPosition, net.SentRotation);
                }
            }, isQuick: true);
    }

    private static void ReadPlaces(BinaryReader message, Connection sender, byte[] data)
    {
        var owner = message.ReadInt32();
        if (NetSession.Me.IsHost)
        {
            if (owner != sender.Number)
                return;
            NetSession.PassOn(data, isQuick: true, except: sender);
        }
        if (!Clocks.TryGetValue(owner, out var clock))
            Clocks[owner] = clock = new NetClock();
        var time = clock.Here(message.ReadDouble(), NetSession.Now);
        for (var count = message.ReadByte(); count > 0; --count)
        {
            var number = message.ReadUInt32();
            var (position, rotation) = ReadPlace(message);
            if (ByNumber.TryGetValue(number, out var net) && net.Owner == owner)
                net.Places.Add(time, position, rotation);
        }
    }

    private static void WriteStart(BinaryWriter message, NetEntity net) => WriteStart(message, net.Number);

    private static void WriteStart(BinaryWriter message, uint number)
    {
        message.Write(SceneNumber);
        message.Write(number);
    }

    private static void WriteOwner(BinaryWriter message, NetEntity net)
    {
        WriteStart(message, net);
        message.Write(net.Owner);
    }

    private static void WriteSpawn(BinaryWriter message, NetEntity net)
    {
        WriteOwner(message, net);
        message.Write(net.Prefab?.Name ?? "");
        message.Write(net.Prefab?.Uuid ?? "");
        WritePlace(message, net.Entity.Transform.WorldPosition, net.Entity.Transform.WorldRotation);
        WriteValues(message, ChangesOf(net, onlyNew: false));
    }

    private static void ReadSpawn(BinaryReader message, uint number, NetEntity? net)
    {
        var owner = message.ReadInt32();
        var name = message.ReadString();
        var uuid = message.ReadString();
        var (position, rotation) = ReadPlace(message);
        if (net == null)
        {
            if (name.Length + uuid.Length == 0)
                return;
            net = new NetEntity(number, Prefab.Known(name, uuid).Spawn(position, rotation), owner, Prefab.Known(name, uuid));
            Keep(net);
        }
        else
        {
            net.Owner = owner;
            Settle(net);
            net.Entity.Transform.WorldPosition = position;
            net.Entity.Transform.WorldRotation = rotation;
        }
        ReadValues(message, net);
    }

    private static void WriteValues(BinaryWriter message, List<(int Key, byte[] Value)> values)
    {
        message.Write7BitEncodedInt(values.Count);
        foreach (var (key, value) in values)
        {
            message.Write((ushort)key);
            message.Write(value);
        }
    }

    private static void ReadValues(BinaryReader message, NetEntity net)
    {
        for (var count = message.Read7BitEncodedInt(); count > 0; --count)
        {
            var key = message.ReadUInt16();
            if (ScriptAt(net.Number, (byte)(key >> 8)) is not { } script || (key & 255) >= script.Description.Synced.Length)
                return;
            var member = script.Description.Synced[key & 255];
            member.Set(script, NetValue.Read(message, member.Type));
            net.Sent[key] = member.Pack(script);
        }
    }

    private static void WritePlace(BinaryWriter message, Vector3 position, Quaternion rotation)
    {
        NetValue.Write(message, typeof(Vector3), position);
        foreach (var part in (ReadOnlySpan<float>)[rotation.X, rotation.Y, rotation.Z, rotation.W])
            message.Write((short)MathF.Round(Math.Clamp(part, -1, 1) * short.MaxValue));
    }

    private static (Vector3 Position, Quaternion Rotation) ReadPlace(BinaryReader message)
    {
        var position = (Vector3)NetValue.Read(message, typeof(Vector3))!;
        var parts = new float[4];
        for (var i = 0; i < parts.Length; ++i)
            parts[i] = message.ReadInt16() / (float)short.MaxValue;
        return (position, new Quaternion(parts[0], parts[1], parts[2], parts[3]).Normalized);
    }
}
