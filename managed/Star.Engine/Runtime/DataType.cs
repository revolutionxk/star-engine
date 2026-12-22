using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text.Json;

namespace Star.Runtime;

internal sealed class DataType(Type type)
{
    public string Name { get; } = type.FullName!;

    public static bool IsData(Type type) => type is { IsValueType: true, IsGenericTypeDefinition: false } && type.IsAssignableTo(typeof(IComponent));

    public void Describe(Utf8JsonWriter json)
    {
        var memory = (IDataMemory)Activator.CreateInstance(typeof(DataMemory<>).MakeGenericType(type))!;
        if (memory.HoldsReferences)
        {
            Log.Error($"{type.Name} can't be a component. Its values must be plain, such as float, bool or Vector3. A Script can hold text and lists");
            return;
        }
        var initial = Activator.CreateInstance(type)!;
        json.WriteStartObject();
        json.WriteString("name", Name);
        json.WriteNumber("alignment", memory.Alignment);
        json.WriteStartArray("memory");
        foreach (var part in memory.Of(initial))
            json.WriteNumberValue(part);
        json.WriteEndArray();
        json.WriteStartArray("fields");
        foreach (var field in type.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic))
        {
            var property = new ScriptProperty(field);
            if (!property.IsUsable)
            {
                if (field.IsDefined(typeof(PropertyAttribute)))
                    Log.Warning($"{type.Name}.{field.Name} cannot be a [Property]. In a component it can be a number, a bool, a vector, a color, a rotation or an enum");
                continue;
            }
            json.WriteStartObject();
            property.Describe(json, initial);
            json.WriteNumber("offset", OffsetOf(field));
            json.WriteBoolean("is_saved", field.IsDefined(typeof(PropertyAttribute)));
            json.WriteEndObject();
        }
        json.WriteEndArray();
        json.WriteEndObject();
    }

    private static int OffsetOf(FieldInfo field)
    {
        var method = new DynamicMethod("", typeof(int), [], typeof(DataType).Module, skipVisibility: true);
        var code = method.GetILGenerator();
        var owner = code.DeclareLocal(field.DeclaringType!);
        code.Emit(OpCodes.Ldloca, owner);
        code.Emit(OpCodes.Ldflda, field);
        code.Emit(OpCodes.Conv_U);
        code.Emit(OpCodes.Ldloca, owner);
        code.Emit(OpCodes.Conv_U);
        code.Emit(OpCodes.Sub);
        code.Emit(OpCodes.Conv_I4);
        code.Emit(OpCodes.Ret);
        return (int)method.Invoke(null, null)!;
    }

    private interface IDataMemory
    {
        bool HoldsReferences { get; }
        int Alignment { get; }
        byte[] Of(object value);
    }

    private sealed class DataMemory<T> : IDataMemory where T : struct
    {
        public bool HoldsReferences => RuntimeHelpers.IsReferenceOrContainsReferences<T>();
        public int Alignment => Unsafe.SizeOf<Probe>() - Unsafe.SizeOf<T>();

        public byte[] Of(object value)
        {
            var bytes = new byte[Unsafe.SizeOf<T>()];
            Unsafe.WriteUnaligned(ref bytes[0], (T)value);
            return bytes;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct Probe
        {
            public byte First;
            public T Value;
        }
    }
}
