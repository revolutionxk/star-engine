using System.ComponentModel;
using System.Reflection;

namespace Star;

/// <summary>What a code generator wraps, and whether it accepts static members, instance members or both.</summary>
[Flags]
public enum CodeGeneratorFlags
{
    WrapMethod = 1,
    WrapPropertyGet = 2,
    WrapPropertySet = 4,
    Static = 8,
    Instance = 16,
}

/// <summary>
/// Goes on an attribute of yours. Every method or property with that attribute then runs through a callback.
/// A name with a dot, such as "Network.OnCall", is a static method. Any other is a method of the same class.
/// </summary>
[AttributeUsage(AttributeTargets.Class, AllowMultiple = true)]
public sealed class CodeGeneratorAttribute(CodeGeneratorFlags flags, string callbackName) : Attribute
{
    public CodeGeneratorFlags Flags { get; } = flags;
    public string CallbackName { get; } = callbackName;
}

/// <summary>The member that was called, for a callback of [CodeGenerator].</summary>
public readonly struct WrappedMember(object? target, string typeName, string name, Attribute[] attributes)
{
    public object? Object { get; } = target;
    public string TypeName { get; } = typeName;
    public string Name { get; } = name;
    public Attribute[] Attributes { get; } = attributes;
    public bool IsStatic => Object == null;

    public T? GetAttribute<T>() where T : Attribute => Attributes.OfType<T>().FirstOrDefault();

    [EditorBrowsable(EditorBrowsableState.Never)]
    public static Attribute[] AttributesOf(Type type, string name) =>
        type.GetMember(name, BindingFlags.Static | BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly)
            .SelectMany(member => member.GetCustomAttributes())
            .ToArray();
}

public readonly struct WrappedMethod(WrappedMember member, Action resume)
{
    public Action Resume { get; } = resume;
    public object? Object => member.Object;
    public bool IsStatic => member.IsStatic;
    public string TypeName => member.TypeName;
    public string MethodName => member.Name;
    public Attribute[] Attributes => member.Attributes;

    public T? GetAttribute<T>() where T : Attribute => member.GetAttribute<T>();
}

public readonly struct WrappedMethod<T>(WrappedMember member, Func<T> resume)
{
    public Func<T> Resume { get; } = resume;
    public object? Object => member.Object;
    public bool IsStatic => member.IsStatic;
    public string TypeName => member.TypeName;
    public string MethodName => member.Name;
    public Attribute[] Attributes => member.Attributes;

    public TAttribute? GetAttribute<TAttribute>() where TAttribute : Attribute => member.GetAttribute<TAttribute>();
}

public readonly struct WrappedPropertySet<T>(WrappedMember member, T value, Action<T> setter)
{
    /// <summary>What the property is about to become.</summary>
    public T Value { get; } = value;

    public Action<T> Setter { get; } = setter;
    public object? Object => member.Object;
    public bool IsStatic => member.IsStatic;
    public string TypeName => member.TypeName;
    public string PropertyName => member.Name;
    public Attribute[] Attributes => member.Attributes;

    public TAttribute? GetAttribute<TAttribute>() where TAttribute : Attribute => member.GetAttribute<TAttribute>();
}

public readonly struct WrappedPropertyGet<T>(WrappedMember member, T value)
{
    /// <summary>What the property would return.</summary>
    public T Value { get; } = value;

    public object? Object => member.Object;
    public bool IsStatic => member.IsStatic;
    public string TypeName => member.TypeName;
    public string PropertyName => member.Name;
    public Attribute[] Attributes => member.Attributes;

    public TAttribute? GetAttribute<TAttribute>() where TAttribute : Attribute => member.GetAttribute<TAttribute>();
}
