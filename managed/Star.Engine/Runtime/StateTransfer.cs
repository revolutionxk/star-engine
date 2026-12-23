using System.Collections;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text.RegularExpressions;
using Microsoft.AspNetCore.Components;

namespace Star.Runtime;

internal sealed partial class StateTransfer(GameVersion from, GameVersion to, IReadOnlyDictionary<ulong, ScriptType> types)
{
    private const BindingFlags Declared = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic |
                                          BindingFlags.DeclaredOnly;

    private const BindingFlags Shared = BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic |
                                        BindingFlags.DeclaredOnly;

    private GameVersion _to = to;
    private readonly Dictionary<object, object?> _moved = new(ReferenceEqualityComparer.Instance);
    private readonly List<(object Old, object Fresh)> _parts = [];

    public (IReadOnlyDictionary<Script, Script> Scripts, IReadOnlyList<GameSystem> Systems)
        Move(IReadOnlyList<Script> scripts, IReadOnlyList<GameSystem> systems, IReadOnlyList<Type> systemTypes)
    {
        var replaced = new Dictionary<Script, Script>(ReferenceEqualityComparer.Instance);
        foreach (var script in scripts)
            if (script.IsAlive && types.TryGetValue(script.TypeId, out var type))
            {
                var fresh = type.Create();
                fresh.Entity = script.Entity;
                fresh.HasStarted = script.HasStarted;
                fresh.Step = script.Step;
                replaced[script] = fresh;
                _moved[script] = fresh;
            }

        var freshSystems = systemTypes.Select(ScriptWorld.Create).ToArray();
        var kept = new List<(GameSystem Old, GameSystem Fresh)>();
        foreach (var fresh in freshSystems)
            if (systems.FirstOrDefault(system => system.GetType().FullName == fresh.GetType().FullName) is { } old)
            {
                fresh.HasStarted = old.HasStarted;
                fresh.Step = old.Step;
                _moved[old] = fresh;
                kept.Add((old, fresh));
            }

        foreach (var (old, fresh) in replaced)
            if (old is Screen screen && fresh is Screen next)
                next.Continue(screen, screen.Parts.Select(Renew).OfType<object>());

        foreach (var (old, fresh) in replaced)
            CopyChanges(old, fresh, old.Description.Create(), typeof(Script));
        foreach (var (old, fresh) in _parts)
            CopyChanges(old, fresh, Activator.CreateInstance(old.GetType())!, typeof(object));
        foreach (var (old, fresh) in kept)
            CopyChanges(old, fresh, ScriptWorld.Create(old.GetType()), typeof(GameSystem));
        foreach (var type in from.Code.GetTypes())
            if (!IsGenerated(type) && !type.ContainsGenericParameters && _to.Code.GetType(type.FullName!) is { } same)
                CopyShared(type, same);
        return (replaced, freshSystems);
    }

    private object? Renew(object part)
    {
        if (part.GetType().Assembly != from.Code || NewVersionOf(part.GetType()) is not { IsAbstract: false } type)
            return null;
        var fresh = Activator.CreateInstance(type)!;
        _moved[part] = fresh;
        _parts.Add((part, fresh));
        return fresh;
    }

    private void CopyChanges(object old, object fresh, object initial, Type root)
    {
        for (var type = old.GetType(); type != null && type != root && type.Assembly == from.Code; type = type.BaseType)
            foreach (var field in type.GetFields(Declared).Where(field => !IsGivenByParent(field)))
            {
                var value = field.GetValue(old);
                if (!Equals(value, field.GetValue(initial)))
                    Put(FieldLike(field, fresh.GetType()), fresh, value);
            }
    }

    private static bool IsGivenByParent(FieldInfo field) =>
        field.Name.EndsWith("k__BackingField", StringComparison.Ordinal) &&
        field.DeclaringType!.GetProperty(field.Name[1..field.Name.IndexOf('>')], Declared) is { } property &&
        property.GetCustomAttributes().Any(attribute => attribute is ParameterAttribute or CascadingParameterAttributeBase);

    private void CopyShared(Type old, Type fresh)
    {
        foreach (var field in old.GetFields(Shared))
        {
            if (field.IsLiteral || IsGenerated(field) || fresh.GetField(field.Name, Shared) is not { IsLiteral: false } target)
                continue;
            if (!field.IsInitOnly && !target.IsInitOnly)
                Put(target, null, field.GetValue(null));
            else if (field.GetValue(null) is { } value && IsCollection(value.GetType()) && Move(value) is { } moved &&
                     target.GetValue(null) is { } place && place.GetType() == moved.GetType())
                Refill(place, moved);
        }
    }

    private static bool IsCollection(Type type) =>
        type.Namespace is "System.Collections.Generic" or "System.Collections.Concurrent";

    private static void Refill(object place, object source)
    {
        for (var type = source.GetType(); type != null && type != typeof(object); type = type.BaseType)
            foreach (var field in type.GetFields(Declared))
                field.SetValue(place, field.GetValue(source));
    }

    private void Put(FieldInfo? field, object? owner, object? value)
    {
        if (field == null)
            return;
        var moved = value != null && IsGenerated(value.GetType()) ? MoveClosure(value, field.FieldType) : Move(value);
        if (moved == null ? !field.FieldType.IsValueType : field.FieldType.IsInstanceOfType(moved))
            field.SetValue(owner, moved);
        else if (moved is IConvertible && field.FieldType.IsPrimitive && moved.GetType().IsPrimitive &&
                 moved is not (bool or char) && field.FieldType != typeof(bool) && field.FieldType != typeof(char))
            field.SetValue(owner, Convert.ChangeType(moved, field.FieldType));
    }

    private object? Move(object? value)
    {
        if (value is null or ElementReference)
            return null;
        if (!Holds(value.GetType()))
            return value;
        if (_moved.TryGetValue(value, out var known))
            return known;
        if (value is Task task)
            return MoveTask(task);

        var type = value.GetType();
        if (value is Delegate action)
            return Rebind(action);
        if (NewVersionOf(type) is not { } newType || IsGenerated(type))
            return null;
        if (type.IsEnum)
            return Enum.TryParse(newType, value.ToString(), out var option) ? option : Activator.CreateInstance(newType);
        if (value is Array array)
            return MoveArray(array, newType);
        if (value is IDictionary dictionary && Activator.CreateInstance(newType) is IDictionary target)
        {
            _moved[value] = target;
            foreach (DictionaryEntry entry in dictionary)
                if (Move(entry.Key) is { } key)
                    target[key] = Move(entry.Value);
            return target;
        }

        var fresh = RuntimeHelpers.GetUninitializedObject(newType);
        if (!type.IsValueType)
            _moved[value] = fresh;
        for (var part = type; part != null && part != typeof(object); part = part.BaseType)
            foreach (var field in part.GetFields(Declared))
                Put(FieldLike(field, newType), fresh, field.GetValue(value));
        return fresh;
    }

    private Array MoveArray(Array array, Type newType)
    {
        var lengths = Enumerable.Range(0, array.Rank).Select(array.GetLength).ToArray();
        var fresh = Array.CreateInstance(newType.GetElementType()!, lengths);
        _moved[array] = fresh;
        if (array.Rank == 1)
            for (var i = 0; i < array.Length; ++i)
                if (Move(array.GetValue(i)) is { } item)
                    fresh.SetValue(item, i);
        return fresh;
    }

    private Delegate? Rebind(Delegate action)
    {
        if (action.GetInvocationList() is { Length: > 1 } several)
            return Delegate.Combine(several.Select(Rebind).ToArray());
        if (NewVersionOf(action.GetType()) is not { } type || NewVersionOf(action.Method) is not { } method)
            return null;
        if (action.Target == null)
            return Delegate.CreateDelegate(type, null, method, throwOnBindFailure: false);
        var home = method.DeclaringType!;
        var target = IsGenerated(home) ? MoveClosure(action.Target, home) : Move(action.Target);
        return home.IsInstanceOfType(target) ? Delegate.CreateDelegate(type, target, method, throwOnBindFailure: false) : null;
    }

    private object MoveClosure(object closure, Type newType)
    {
        if (_moved.TryGetValue(closure, out var known) && known != null)
            return known;
        var fresh = RuntimeHelpers.GetUninitializedObject(newType);
        _moved[closure] = fresh;
        foreach (var field in closure.GetType().GetFields(Declared))
            Put(newType.GetField(field.Name, Declared), fresh, field.GetValue(closure));
        return fresh;
    }

    private MethodInfo? NewVersionOf(MethodInfo old)
    {
        var owner = old.DeclaringType!;
        while (IsGenerated(owner) && owner.DeclaringType is { } outer)
            owner = outer;
        if (owner.Assembly != from.Code)
            return old;
        if (NewVersionOf(owner) is not { } fresh)
            return null;

        var name = NameInSource(old);
        var parameters = old.GetParameters().Select(parameter => NewVersionOf(parameter.ParameterType)).ToArray();
        var places = fresh.GetNestedTypes(BindingFlags.NonPublic).Where(IsGenerated).Prepend(fresh);
        return places.SelectMany(place => place.GetMethods(Declared | BindingFlags.Static))
                     .FirstOrDefault(method => NameInSource(method) == name && method.ReturnType == NewVersionOf(old.ReturnType) &&
                                               method.GetParameters().Select(parameter => parameter.ParameterType).SequenceEqual(parameters));
    }

    private static string NameInSource(MethodInfo method) => LambdaNumber().Replace(method.Name, "$1$2");

    [GeneratedRegex(@"^(<.*>(?:b__|g__\w+\|))\d+(_\d+)$")]
    private static partial Regex LambdaNumber();

    private bool Holds(Type type)
    {
        if (type.IsPrimitive || type == typeof(string) || type.Assembly == typeof(Script).Assembly)
            return false;
        if (type.Assembly == from.Code || type.IsSubclassOf(typeof(Delegate)))
            return true;
        if (type.IsArray)
            return type.GetElementType() is { } element && (element == typeof(object) || Holds(element));
        return type.IsGenericType && type.GetGenericArguments().Any(argument => argument == typeof(object) || Holds(argument));
    }

    private Type? NewVersionOf(Type type)
    {
        if (type.IsGenericParameter)
            return null;
        if (type.IsArray)
            return NewVersionOf(type.GetElementType()!) is { } element
                       ? type.IsSZArray ? element.MakeArrayType() : element.MakeArrayType(type.GetArrayRank())
                       : null;
        if (type.IsConstructedGenericType)
        {
            var arguments = type.GetGenericArguments().Select(NewVersionOf).ToArray();
            var definition = NewVersionOf(type.GetGenericTypeDefinition());
            return definition != null && arguments.All(argument => argument != null) ? definition.MakeGenericType(arguments!) : null;
        }
        return type.Assembly == from.Code ? _to.Code.GetType(type.FullName!) : type;
    }

    private static FieldInfo? FieldLike(FieldInfo old, Type fresh)
    {
        for (var type = fresh; type != null && type != typeof(object); type = type.BaseType)
            if (type.Name == old.DeclaringType!.Name && type.GetField(old.Name, Declared) is { } field)
                return field;
        return null;
    }

    private static bool IsGenerated(MemberInfo member) =>
        member.Name.Contains("<>") || member.IsDefined(typeof(CompilerGeneratedAttribute)) && member is Type;
}
