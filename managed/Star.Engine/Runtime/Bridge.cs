using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;

namespace Star.Runtime;

internal static unsafe class Bridge
{
    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    public static int Connect(NativeFunctions* native, int nativeSize, ManagedFunctions* managed, int managedSize)
    {
        if (nativeSize != sizeof(NativeFunctions) || managedSize != sizeof(ManagedFunctions))
            return 1;
        Native.Functions = *native;
        *managed = new ManagedFunctions
        {
            LoadCode = &LoadCode,
            Begin = &Begin,
            End = &End,
            Create = &Create,
            Destroy = &Destroy,
            ContinueLoading = &ContinueLoading,
            EndLoading = &EndLoading,
            Update = &Update,
            FixedUpdate = &FixedUpdate,
            Touch = &Touch,
            HearAnimation = &HearAnimation,
            BreakJoint = &BreakJoint,
            TellScreen = &TellScreen,
            DrawGizmos = &DrawGizmos,
            Values = &GetValues,
            SetValues = &SetValues,
        };
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static int LoadCode(byte* code, int codeSize, byte* symbols, int symbolsSize, void* context,
                                delegate* unmanaged[Cdecl]<void*, byte*, int, void> receive)
    {
        try
        {
            Send(GameCode.Load(new Span<byte>(code, codeSize).ToArray(), new Span<byte>(symbols, symbolsSize).ToArray()),
                 context, receive);
            return 0;
        }
        catch (Exception exception)
        {
            Send(Encoding.UTF8.GetBytes(exception.GetBaseException().Message), context, receive);
            return 1;
        }
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Begin() => Safely(ScriptWorld.Begin);

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void End() => Safely(ScriptWorld.End);

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Create(ulong entity, ulong type, byte* values, int size) =>
        Safely(() => ScriptWorld.Create(entity, type, new ReadOnlySpan<byte>(values, size)));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Destroy(ulong entity, ulong type) => Safely(() => ScriptWorld.Remove(entity, type));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void ContinueLoading(byte* news, int size, void* context,
                                        delegate* unmanaged[Cdecl]<void*, byte*, int, void> receive) =>
        Safely(() => Send(Loading.Continue(new ReadOnlySpan<byte>(news, size)), context, receive));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void EndLoading() => Safely(Loading.End);

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Update(float delta, float time)
    {
        Time.Delta = delta;
        Time.Now = time;
        Safely(ScriptWorld.Update);
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void FixedUpdate(float delta, float time)
    {
        Time.Delta = delta;
        Time.Now = time;
        Safely(ScriptWorld.FixedUpdate);
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Touch(RawContact* contacts, int count) =>
        Safely(() => ScriptWorld.Touch(new ReadOnlySpan<RawContact>(contacts, count)));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void HearAnimation(ulong entity, byte* name, int size) =>
        Safely(() => ScriptWorld.HearAnimation(new Entity(entity), Encoding.UTF8.GetString(name, size)));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void BreakJoint(ulong entity) => Safely(() => ScriptWorld.BreakJoint(entity));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void TellScreen(RawUiEvent* happened) => Safely(() => Ui.Receive(happened));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void DrawGizmos(ulong entity, ulong type, byte* values, int size) =>
        Safely(() => ScriptWorld.DrawGizmos(entity, type, new ReadOnlySpan<byte>(values, size)));

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void GetValues(ulong entity, ulong type, void* context,
                                  delegate* unmanaged[Cdecl]<void*, byte*, int, void> receive) => Safely(() =>
    {
        if (ScriptWorld.Find(entity, type) is { } script)
            Send(script.Description.ValuesOf(script), context, receive);
    });

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void SetValues(ulong entity, ulong type, byte* values, int size) => Safely(() =>
    {
        if (ScriptWorld.Find(entity, type) is not { } script)
            return;
        var reader = new Utf8JsonReader(new ReadOnlySpan<byte>(values, size));
        script.Description.ReadValues(JsonElement.ParseValue(ref reader), script);
    });

    private static void Send(byte[] bytes, void* context, delegate* unmanaged[Cdecl]<void*, byte*, int, void> receive)
    {
        fixed (byte* start = bytes)
            receive(context, start, bytes.Length);
    }

    private static void Safely(Action work)
    {
        try
        {
            work();
        }
        catch (Exception exception)
        {
            Log.Error(exception);
        }
    }
}
