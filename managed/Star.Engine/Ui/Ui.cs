using System.Text;

namespace Star.Runtime;

internal static unsafe class Ui
{
    private static readonly Dictionary<ulong, UiRenderer> Owners = [];

    public static ulong Open(UiRenderer owner)
    {
        var body = Native.Functions.UiOpen();
        Owners[body] = owner;
        return body;
    }

    public static void Close(ulong body)
    {
        Owners.Remove(body);
        Native.Functions.UiClose(body);
    }

    public static void Show(ulong body, bool isVisible) => Native.Functions.UiShow(body, isVisible ? (byte)1 : (byte)0);

    public static void AddStyle(ulong body, string file) => With(file, text => Native.Functions.UiAddStyle(body, (byte*)text));

    public static ulong Element(ulong body, string tag)
    {
        ulong element = 0;
        With(tag, text => element = Native.Functions.UiElement(body, (byte*)text));
        return element;
    }

    public static ulong Text(ulong body, string content)
    {
        ulong element = 0;
        With(content, text => element = Native.Functions.UiText(body, (byte*)text));
        return element;
    }

    public static void SetText(ulong element, string content) => With(content, text => Native.Functions.UiSetText(element, (byte*)text));

    public static ulong[] Markup(ulong body, string markup)
    {
        var elements = new ulong[2 * markup.Count(letter => letter == '<') + 1];
        var count = 0;
        With(markup, text =>
        {
            fixed (ulong* start = elements)
                count = Native.Functions.UiMarkup(body, (byte*)text, start, elements.Length);
        });
        return elements[..Math.Min(count, elements.Length)];
    }

    public static void Insert(ulong parent, ulong element, ulong before) => Native.Functions.UiInsert(parent, element, before);

    public static void Remove(ulong element) => Native.Functions.UiRemove(element);

    public static void SetAttribute(ulong element, string name, string? value) =>
        With(name, key =>
        {
            if (value == null)
                Native.Functions.UiSetAttribute(element, (byte*)key, null);
            else
                With(value, text => Native.Functions.UiSetAttribute(element, (byte*)key, (byte*)text));
        });

    public static void Hear(ulong body, string name) => With(name, text => Native.Functions.UiHear(body, (byte*)text));

    public static void Focus(ulong element) => Native.Functions.UiFocus(element);

    public static void Receive(RawUiEvent* raw)
    {
        if (Owners.TryGetValue(raw->Body, out var owner))
            owner.Receive(raw->Element, Native.TextAt(raw->Name), new UiEvent(raw));
    }

    private static void With(string value, Action<nint> use)
    {
        var length = Encoding.UTF8.GetMaxByteCount(value.Length) + 1;
        Span<byte> bytes = length <= 512 ? stackalloc byte[length] : new byte[length];
        bytes[Encoding.UTF8.GetBytes(value, bytes)] = 0;
        fixed (byte* start = bytes)
            use((nint)start);
    }
}

internal readonly unsafe struct UiEvent(RawUiEvent* raw)
{
    public string Value { get; } = Native.TextAt(raw->Value);
    public string Key { get; } = Native.TextAt(raw->Key);
    public Vector2 Mouse { get; } = raw->Mouse;
    public int Button { get; } = raw->Button;
    public bool Shift { get; } = (raw->Modifiers & 1) != 0;
    public bool Control { get; } = (raw->Modifiers & 2) != 0;
    public bool Alt { get; } = (raw->Modifiers & 4) != 0;
}
