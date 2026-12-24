using System.Runtime.InteropServices;
using System.Text;

namespace Star.Runtime;

[StructLayout(LayoutKind.Sequential)]
internal struct RawHit
{
    public ulong Entity;
    public Vector3 Point;
    public Vector3 Normal;
    public float Distance;
}

[StructLayout(LayoutKind.Sequential)]
internal struct RawVolume
{
    public int Shape;
    public Vector3 Center;
    public Quaternion Rotation;
    public Vector3 HalfSize;
    public float Radius;
    public float HalfHeight;
}

[StructLayout(LayoutKind.Sequential)]
internal struct RawContact
{
    public ulong Entity;
    public ulong Other;
    public Vector3 Point;
    public Vector3 Normal;
    public float Speed;
    public byte HasBegun;
    public byte IsTrigger;
}

[StructLayout(LayoutKind.Sequential)]
internal struct RawVoice
{
    public Vector3 Position;
    public float Volume;
    public float Pitch;
    public float Radius;
    public float Distance;
    public float Doppler;
    public float Walls;
    public float Reverb;
    public byte Mixer;
    public byte IsPlaced;
    public byte Loops;
    public byte IsPaused;
    public byte OutlivesScene;
    public float BehindWalls;
    public ulong Emitter;
}

[StructLayout(LayoutKind.Sequential)]
internal struct RawMixer
{
    public float Volume;
    public byte IsMuted;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct RawUiEvent
{
    public ulong Body;
    public ulong Element;
    public byte* Name;
    public byte* Value;
    public byte* Key;
    public Vector2 Mouse;
    public int Button;
    public int Modifiers;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct RawChunk
{
    public ulong* Entities;
    public int Count;
    public fixed ulong Columns[6];
}

internal static unsafe class Native
{
    public static NativeFunctions Functions;

    public static string TextAt(byte* text) => Marshal.PtrToStringUTF8((nint)text) ?? "";

    public static void WithText(string value, Action<nint, int> use)
    {
        var text = Encoding.UTF8.GetBytes(value);
        fixed (byte* start = text)
            use((nint)start, text.Length);
    }

    public static string SceneFile() => TextAt(Functions.SceneFile());

    public static bool HostNetwork(int port, int mostPlayers) => Functions.NetworkHost(port, mostPlayers) != 0;

    public static bool JoinNetwork(string address, int port)
    {
        fixed (byte* text = Encoding.UTF8.GetBytes(address + '\0'))
            return Functions.NetworkJoin(text, port) != 0;
    }

    public static void LeaveNetwork() => Functions.NetworkLeave();

    public static NetPart NetworkPart() => (NetPart)Functions.NetworkPart();

    public static bool NetworkIsOpen() => Functions.NetworkIsOpen() != 0;

    public static void SendNetwork(uint peer, byte[] message, bool isQuick)
    {
        fixed (byte* start = message)
            Functions.NetworkSend(peer, start, message.Length, isQuick ? (byte)0 : (byte)1);
    }

    public static byte[]? NextNetworkEvent(out uint peer, out int kind)
    {
        uint from = 0;
        int what = 0, size = 0;
        var data = Functions.NetworkNext(&from, &what, &size);
        (peer, kind) = (from, what);
        return what == 0 ? null : new ReadOnlySpan<byte>(data, size).ToArray();
    }

    public static int RoundTripOf(uint peer) => Functions.NetworkRoundTrip(peer);

    public static IReadOnlyList<Entity> ReadIds(Func<nint, int, int> fill)
    {
        var ids = new ulong[16];
        while (true)
        {
            int count;
            fixed (ulong* start = ids)
                count = fill((nint)start, ids.Length);
            if (count <= ids.Length)
                return Array.ConvertAll(ids[..count], id => new Entity(id));
            ids = new ulong[count];
        }
    }
}

internal static class EngineComponent<T> where T : Component
{
    public static readonly ulong Id = Activator.CreateInstance<T>().TypeId;

    public static T Of(Entity entity)
    {
        var component = Activator.CreateInstance<T>();
        component.Entity = entity;
        return component;
    }
}
