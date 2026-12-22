[AttributeUsage(AttributeTargets.Property)]
[CodeGenerator(CodeGeneratorFlags.WrapPropertySet | CodeGeneratorFlags.Instance, "Announcer.OnSet")]
public sealed class AnnouncedAttribute(string what) : Attribute
{
    public string What { get; } = what;
}

public static class Announcer
{
    public static void OnSet<T>(WrappedPropertySet<T> property)
    {
        property.Setter(property.Value);
        Log.Info($"{property.Value} {property.GetAttribute<AnnouncedAttribute>()?.What}");
    }
}
