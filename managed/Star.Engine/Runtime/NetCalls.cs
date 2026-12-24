using System.Reflection;

namespace Star.Runtime;

internal static class NetCalls
{
    private static bool _isRunning;

    public static Connection? Caller { get; private set; }

    /// <summary>Tells the others, and answers whether the method also runs here.</summary>
    public static bool Send(object? target, string type, string name, RpcAttribute rpc, object?[] arguments)
    {
        if (_isRunning)
        {
            _isRunning = false;
            return true;
        }
        if (!NetSession.IsActive)
            return rpc.To != To.Others;

        var script = target as Script;
        var place = script != null ? NetWorld.PlaceOf(script) : default;
        if (script != null && place.Number == 0)
        {
            script.Problems.Write($"{type}.{name} is an [Rpc]", new InvalidOperationException($"{script.Entity} is not inside a Networked entity, so nobody else heard it"));
            return true;
        }
        var owner = script?.Entity.Owner ?? NetSession.Me;
        var isHere = rpc.To switch
        {
            To.Everyone => true,
            To.Host => NetSession.Me.IsHost,
            To.Owner => owner.IsMe,
            _ => false,
        };
        if (isHere && rpc.To != To.Everyone)
            return true;
        var method = NetTypes.Find(type, name, arguments) ?? throw new InvalidOperationException($"{type}.{name} cannot be called with these arguments on other machines");

        if (!rpc.IsQuick)
            NetWorld.SendChanges();
        var message = NetSession.Pack(NetMessage.Call, to =>
        {
            to.Write(NetWorld.SceneNumber);
            to.Write(NetSession.Me.Number);
            to.Write((byte)rpc.To);
            to.Write(owner.Number);
            to.Write(place.Number);
            to.Write(place.Part);
            to.Write(method.Number);
            for (var i = 0; i < arguments.Length; ++i)
                NetValue.Write(to, method.Parameters[i], arguments[i]);
        });
        if (NetSession.Me.IsHost && rpc.To == To.Owner)
            Native.SendNetwork(owner.Peer, message, rpc.IsQuick);
        else
            NetSession.PassOn(message, rpc.IsQuick);
        return isHere;
    }

    public static void Read(BinaryReader message, Connection sender, byte[] data)
    {
        var caller = NetSession.Find(message.ReadInt32());
        var to = (To)message.ReadByte();
        var owner = message.ReadInt32();
        var number = message.ReadUInt32();
        var part = message.ReadByte();
        var method = NetTypes.Find(message.ReadUInt16());
        if (caller == null || method == null || method.Rpc.To != to)
            return;
        if (NetSession.Me.IsHost)
        {
            if (caller != sender)
                return;
            if (to is To.Everyone or To.Others)
                NetSession.PassOn(data, method.Rpc.IsQuick, except: sender);
            else if (to == To.Owner && owner != NetSession.Me.Number)
            {
                if (NetSession.Find(owner) is { IsReady: true } receiver)
                    Native.SendNetwork(receiver.Peer, data, method.Rpc.IsQuick);
                return;
            }
        }

        Script? script = null;
        if (!method.Method.IsStatic && (script = NetWorld.ScriptAt(number, part)) == null)
            return;
        var arguments = new object?[method.Parameters.Length];
        for (var i = 0; i < arguments.Length; ++i)
            arguments[i] = NetValue.Read(message, method.Parameters[i]);
        Run(method.Method, script, arguments, caller);
    }

    private static void Run(MethodInfo method, Script? script, object?[] arguments, Connection caller)
    {
        var before = Caller;
        Caller = caller;
        _isRunning = true;
        try
        {
            method.Invoke(script, arguments);
        }
        catch (TargetInvocationException exception)
        {
            var name = $"{method.DeclaringType!.Name}.{method.Name}";
            if (script != null)
                script.Problems.Write($"{name} on {script.Entity}", exception.InnerException!);
            else
                Log.Error(exception.InnerException!);
        }
        finally
        {
            _isRunning = false;
            Caller = before;
        }
    }
}
