using System.Text;
using Star.Runtime;

namespace Star;

/// <summary>A choice of collision layers. Their names are in the settings of the project.</summary>
public readonly unsafe record struct LayerMask(uint Bits)
{
    public static readonly LayerMask All = new(uint.MaxValue);
    public static readonly LayerMask None = new(0);

    /// <summary>Only these layers, such as LayerMask.Of("Enemy", "Prop").</summary>
    public static LayerMask Of(params string[] names)
    {
        var bits = 0u;
        foreach (var name in names)
            bits |= 1u << Find(name);
        return new LayerMask(bits);
    }

    /// <summary>Everything but these layers.</summary>
    public static LayerMask Except(params string[] names) => new(~Of(names).Bits);

    public bool Contains(string name) => (Bits >> Find(name) & 1) != 0;

    internal static byte Find(string name)
    {
        int index;
        fixed (byte* text = Encoding.UTF8.GetBytes(name + "\0"))
            index = Native.Functions.LayerIndex(text);
        return index >= 0
                   ? (byte)index
                   : throw new ArgumentException($"The project has no collision layer '{name}'. Add it in the settings.");
    }

    internal static string NameOf(byte layer) => Native.TextAt(Native.Functions.LayerName(layer));
}
