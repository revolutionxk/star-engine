namespace Star;

/// <summary>Shows a field or property in the inspector and saves it in the scene.</summary>
[AttributeUsage(AttributeTargets.Field | AttributeTargets.Property)]
public sealed class PropertyAttribute(string? title = null) : Attribute
{
    public string? Title { get; } = title;
}

/// <summary>Starts a group of properties in the inspector.</summary>
[AttributeUsage(AttributeTargets.Field | AttributeTargets.Property)]
public sealed class GroupAttribute(string name) : Attribute
{
    public string Name { get; } = name;
}

/// <summary>Explains a property when the mouse is over its name.</summary>
[AttributeUsage(AttributeTargets.Field | AttributeTargets.Property)]
public sealed class TipAttribute(string text) : Attribute
{
    public string Text { get; } = text;
}

/// <summary>The smallest and largest number the inspector accepts, and how much one step of the mouse changes.</summary>
[AttributeUsage(AttributeTargets.Field | AttributeTargets.Property)]
public sealed class RangeAttribute(float min, float max, float step = 0) : Attribute
{
    public float Min { get; } = min;
    public float Max { get; } = max;
    public float Step { get; } = step;
}
