using Star.Runtime;

namespace Star;

public static unsafe class Input
{
    /// <summary>From the top left corner of the game.</summary>
    public static Vector2 MousePosition => Mouse().Position;
    public static Vector2 MouseDelta => Mouse().Moved;

    /// <summary>Hides the mouse and keeps it inside the game, for looking around with MouseDelta.</summary>
    public static bool MouseIsLocked
    {
        get => Native.Functions.MouseIsLocked() != 0;
        set => Native.Functions.LockMouse(value ? (byte)1 : (byte)0);
    }

    public static bool IsDown(Key key) => Native.Functions.KeyState((int)key, 0) != 0;

    /// <summary>True only on the frame the key goes down.</summary>
    public static bool Pressed(Key key) => Native.Functions.KeyState((int)key, 1) != 0;

    /// <summary>True only on the frame the key comes up.</summary>
    public static bool Released(Key key) => Native.Functions.KeyState((int)key, 2) != 0;

    public static bool IsDown(MouseButton button) => Native.Functions.ButtonState((int)button, 0) != 0;

    public static bool Pressed(MouseButton button) => Native.Functions.ButtonState((int)button, 1) != 0;

    public static bool Released(MouseButton button) => Native.Functions.ButtonState((int)button, 2) != 0;

    /// <summary>From -1 to 1, such as Axis(Key.A, Key.D).</summary>
    public static float Axis(Key negative, Key positive) => (IsDown(positive) ? 1 : 0) - (IsDown(negative) ? 1 : 0);

    /// <summary>W, A, S, D and the arrows. X is right and Y is forward, never longer than 1.</summary>
    public static Vector2 Movement
    {
        get
        {
            var x = Axis(Key.A, Key.D) + Axis(Key.Left, Key.Right);
            var y = Axis(Key.S, Key.W) + Axis(Key.Down, Key.Up);
            var way = new Vector2(Math.Clamp(x, -1, 1), Math.Clamp(y, -1, 1));
            return way.Length > 1 ? way.Normalized : way;
        }
    }

    private static (Vector2 Position, Vector2 Moved) Mouse()
    {
        Vector2 position, moved;
        Native.Functions.Mouse(&position, &moved);
        return (position, moved);
    }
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
