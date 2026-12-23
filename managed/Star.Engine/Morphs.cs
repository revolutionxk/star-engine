using System.Text;
using Star.Runtime;

namespace Star;

public sealed unsafe partial class Morphs
{
    /// <summary>The shapes that the model can take, such as "Smile".</summary>
    public IEnumerable<string> Names
    {
        get
        {
            for (var i = 0; NameAt(i) is { } name; ++i)
                yield return name;
        }
    }

    /// <summary>How much of a shape is shown, from 0 to 1. Null leaves the shape to the animation.</summary>
    public float? this[string shape]
    {
        get
        {
            float weight;
            fixed (byte* name = Encoding.UTF8.GetBytes(shape + '\0'))
                return Native.Functions.MorphWeight(Entity.Id, name, &weight) != 0 ? weight : null;
        }
        set
        {
            var weight = value ?? 0;
            fixed (byte* name = Encoding.UTF8.GetBytes(shape + '\0'))
                Native.Functions.SetMorphWeight(Entity.Id, name, value.HasValue ? &weight : null);
        }
    }

    private string? NameAt(int index)
    {
        var name = Native.Functions.MorphName(Entity.Id, index);
        return name != null ? Native.TextAt(name) : null;
    }
}
