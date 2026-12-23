using Star.Runtime;

namespace Star;

/// <summary>A key, a button of the mouse, or a button, a trigger or a side of a stick of the gamepad.</summary>
public readonly unsafe record struct InputBinding
{
    private const int Mouse = 1;
    private const int Gamepad = 2;

    internal InputBinding(int code) => Code = code;

    internal int Code { get; }

    public bool IsMouse => Code >> 16 == Mouse;
    public bool IsGamepad => Code >> 16 == Gamepad;

    public static implicit operator InputBinding(Key key) => new((int)key);
    public static implicit operator InputBinding(MouseButton button) => new(Mouse << 16 | (int)button);
    public static implicit operator InputBinding(PadButton button) => new(Gamepad << 16 | (int)button);

    /// <summary>What is written on it, such as "Space" or "A". A gamepad shows the names of its own maker.</summary>
    public override string ToString() => Native.TextAt(Native.Functions.BindingName(Code));
}

public enum MouseButton
{
    Left,
    Middle,
    Right,
    X1,
    X2,
}

public enum Key
{
    A = 'A', B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Key0 = '0', Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9,
    F1 = 0x0100, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Up = 0x0200, Down, Left, Right,
    Space = ' ',
    Comma = ',',
    Enter = '\n',
    Tab = '\t',
    Escape = 0x001B,
    Backspace = '\b',
    Delete = 0x007F,
    LeftShift = 0x0300, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,
    CapsLock = 0x0400, NumLock, ScrollLock, Insert, Home, End, PageUp, PageDown,
}

/// <summary>The buttons of a gamepad by their place. South is A on an Xbox and Cross on a PlayStation.</summary>
public enum PadButton
{
    South,
    East,
    West,
    North,
    LeftShoulder,
    RightShoulder,
    LeftTrigger,
    RightTrigger,
    LeftStick,
    RightStick,
    Start,
    Back,
    Up,
    Down,
    Left,
    Right,
    LeftStickUp,
    LeftStickDown,
    LeftStickLeft,
    LeftStickRight,
    RightStickUp,
    RightStickDown,
    RightStickLeft,
    RightStickRight,
}
