using System.Reflection;
using Microsoft.AspNetCore.Components;

namespace Star.Runtime;

internal sealed class GameServices : IServiceProvider
{
    public static GameServices Provider { get; } = new();

    public object? GetService(Type type)
    {
        if (ScriptWorld.Systems.FirstOrDefault(type.IsInstanceOfType) is { } system)
            return system;
        if (GameCode.Owns(type))
            throw new InvalidOperationException($"{type.Name} can't be injected, only a GameSystem can");
        return null;
    }

    public static void FillIn(Screen screen)
    {
        for (var type = screen.GetType(); type != typeof(Screen); type = type.BaseType!)
            foreach (var property in type.GetProperties(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly))
                if (property.IsDefined(typeof(InjectAttribute)))
                    property.SetValue(screen, Provider.GetService(property.PropertyType));
    }
}
