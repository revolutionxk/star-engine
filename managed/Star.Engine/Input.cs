using System.Text;
using Star.Runtime;

namespace Star;

public static unsafe class Input
{
    /// <summary>From the top left corner of the game.</summary>
    public static Vector2 MousePosition => Mouse().Position;
    public static Vector2 MouseDelta => Mouse().Moved;

    /// <summary>The fingers on the screen now, and the ones that left it in this frame.</summary>
    public static Touch[] Touches
    {
        get
        {
            var found = stackalloc RawTouch[MostTouches];
            var count = Native.Functions.Touches(found, MostTouches);
            if (count == 0)
                return [];
            var touches = new Touch[count];
            for (var i = 0; i < count; ++i)
                touches[i] = new Touch(found[i].Finger, found[i].Position, found[i].Moved, found[i].Pressure,
                                       (found[i].Moment & 1) != 0, (found[i].Moment & 2) != 0);
            return touches;
        }
    }

    /// <summary>Hides the mouse and keeps it inside the game, for looking around with MouseDelta.</summary>
    public static bool MouseIsLocked
    {
        get => Native.Functions.MouseIsLocked() != 0;
        set => Native.Functions.LockMouse(value ? (byte)1 : (byte)0);
    }

    /// <summary>The actions of the project, such as "Jump". Their names are in the settings.</summary>
    public static IEnumerable<string> Actions
    {
        get
        {
            for (var i = 0; ActionAt(i) is { } action; ++i)
                yield return action;
        }
    }

    /// <summary>True when the player used the gamepad last, to show its buttons instead of the keys.</summary>
    public static bool UsesGamepad => Native.Functions.GamepadIsUsed() != 0;
    public static bool HasGamepad => Native.Functions.GamepadIsConnected() != 0;

    /// <summary>True when the player used a finger last, to show buttons on the screen. A phone starts with it.</summary>
    public static bool UsesTouch => Native.Functions.TouchIsUsed() != 0;

    /// <summary>What went down in this frame, on any device.</summary>
    public static InputBinding? JustPressed =>
        Native.Functions.PressedBinding() is >= 0 and var code ? new InputBinding(code) : null;

    public static bool IsDown(string action) => State(action, 0);

    /// <summary>True only on the frame the action starts.</summary>
    public static bool Pressed(string action) => State(action, 1);

    /// <summary>True only on the frame the action ends.</summary>
    public static bool Released(string action) => State(action, 2);

    /// <summary>Keeps an action down until the next frame, from 0 to 1. Call it while a finger is on a button of the screen.</summary>
    public static void Hold(string action, float value = 1)
    {
        fixed (byte* name = Text(action))
            Native.Functions.HoldAction(name, value);
    }

    /// <summary>From 0 to 1. A key is all or nothing, and a trigger or a stick is anything between.</summary>
    public static float Value(string action)
    {
        fixed (byte* name = Text(action))
            return Native.Functions.ActionValue(name);
    }

    /// <summary>From -1 to 1, such as Axis("Left", "Right").</summary>
    public static float Axis(string negative, string positive) => Value(positive) - Value(negative);

    /// <summary>A key, a button of the mouse or a button of the gamepad.</summary>
    public static bool IsDown(InputBinding binding) => Native.Functions.BindingState(binding.Code, 0) != 0;

    /// <summary>True only on the frame it goes down.</summary>
    public static bool Pressed(InputBinding binding) => Native.Functions.BindingState(binding.Code, 1) != 0;

    /// <summary>True only on the frame it comes up.</summary>
    public static bool Released(InputBinding binding) => Native.Functions.BindingState(binding.Code, 2) != 0;

    /// <summary>From 0 to 1. A key is all or nothing, and a trigger or a stick is anything between.</summary>
    public static float Value(InputBinding binding) => Native.Functions.BindingValue(binding.Code);

    /// <summary>From -1 to 1, such as Axis(Key.A, Key.D).</summary>
    public static float Axis(InputBinding negative, InputBinding positive) => Value(positive) - Value(negative);

    /// <summary>The actions Left, Right, Forward and Back. X is right and Y is forward, never longer than 1.</summary>
    public static Vector2 Movement => Short(new Vector2(Axis("Left", "Right"), Axis("Back", "Forward")));

    public static Vector2 LeftStick =>
        Short(new Vector2(Axis(PadButton.LeftStickLeft, PadButton.LeftStickRight), Axis(PadButton.LeftStickDown, PadButton.LeftStickUp)));

    /// <summary>X is right and Y is up. Add it to MouseDelta to look around.</summary>
    public static Vector2 RightStick =>
        Short(new Vector2(Axis(PadButton.RightStickLeft, PadButton.RightStickRight), Axis(PadButton.RightStickDown, PadButton.RightStickUp)));

    /// <summary>Shakes the gamepad. The low side is a heavy shake and the high side is a fine one, from 0 to 1.</summary>
    public static void Rumble(float low, float high, float seconds) => Native.Functions.GamepadRumble(low, high, seconds);

    /// <summary>What starts an action now, with the changes of the player.</summary>
    public static InputBinding[] BindingsOf(string action)
    {
        var codes = stackalloc int[32];
        fixed (byte* name = Text(action))
        {
            var count = Math.Min(Native.Functions.ActionBindings(name, codes, 32), 32);
            var bindings = new InputBinding[count];
            for (var i = 0; i < count; ++i)
                bindings[i] = new InputBinding(codes[i]);
            return bindings;
        }
    }

    /// <summary>What to press for an action on the device in use, such as "Press Space to jump".</summary>
    public static string NameOf(string action)
    {
        var bindings = BindingsOf(action);
        var usesGamepad = UsesGamepad;
        foreach (var binding in bindings)
            if (binding.IsGamepad == usesGamepad)
                return binding.ToString();
        return bindings.Length > 0 ? bindings[0].ToString() : "";
    }

    /// <summary>Changes what starts an action. It is kept for the next time the game opens.</summary>
    public static void Bind(string action, params InputBinding[] bindings)
    {
        var codes = Array.ConvertAll(bindings, binding => binding.Code);
        fixed (byte* name = Text(action))
        fixed (int* start = codes)
            Native.Functions.RebindAction(name, start, codes.Length);
    }

    /// <summary>Puts one binding in the place of another, and leaves the others of the action as they are.</summary>
    public static void Rebind(string action, InputBinding old, InputBinding wanted) =>
        Bind(action, [.. BindingsOf(action).Select(binding => binding == old ? wanted : binding).Distinct()]);

    /// <summary>Goes back to the bindings of the project.</summary>
    public static void ResetBindings() => Native.Functions.ResetActions();

    /// <summary>Use it with await, to let the player choose a key or a button.</summary>
    public static Task<InputBinding> NextPress()
    {
        var press = new TaskCompletionSource<InputBinding>();
        Presses.Add(press);
        return press.Task;
    }

    internal static void EndWaits()
    {
        if (Presses.Count == 0 || JustPressed is not { } pressed)
            return;
        var waiting = Presses.ToArray();
        Presses.Clear();
        foreach (var press in waiting)
            press.SetResult(pressed);
    }

    private const int MostTouches = 16;

    internal static void ForgetWaits() => Presses.Clear();

    private static readonly List<TaskCompletionSource<InputBinding>> Presses = [];
    private static readonly Dictionary<string, byte[]> Texts = [];

    private static byte[] Text(string action)
    {
        if (!Texts.TryGetValue(action, out var text))
            Texts[action] = text = Encoding.UTF8.GetBytes(action + '\0');
        return text;
    }

    private static string? ActionAt(int index)
    {
        var name = Native.Functions.ActionName(index);
        return name != null ? Native.TextAt(name) : null;
    }

    private static bool State(string action, int moment)
    {
        fixed (byte* name = Text(action))
            return Native.Functions.ActionState(name, moment) != 0;
    }

    private static Vector2 Short(Vector2 way) => way.Length > 1 ? way.Normalized : way;

    private static (Vector2 Position, Vector2 Moved) Mouse()
    {
        Vector2 position, moved;
        Native.Functions.Mouse(&position, &moved);
        return (position, moved);
    }
}
