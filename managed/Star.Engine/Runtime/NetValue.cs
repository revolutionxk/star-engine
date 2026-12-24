using System.Collections;
using System.Reflection;

namespace Star.Runtime;

internal static class NetValue
{
    private const BindingFlags Fields = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;

    public static bool IsSupported(Type type)
    {
        if (type.IsPrimitive || type.IsEnum || type == typeof(string) || type == typeof(Entity) || type == typeof(Connection) || type == typeof(Prefab))
            return true;
        if (Nullable.GetUnderlyingType(type) is { } inside)
            return IsSupported(inside);
        if (type.IsArray)
            return IsSupported(type.GetElementType()!);
        if (type.IsAssignableTo(typeof(Component)))
            return true;
        if (IsList(type) || IsTable(type))
            return type.GetGenericArguments().All(IsSupported);
        return type.IsValueType && type.GetFields(Fields).All(field => IsSupported(field.FieldType));
    }

    public static void Write(BinaryWriter to, Type type, object? value)
    {
        if (Nullable.GetUnderlyingType(type) is { } inside)
        {
            to.Write(value != null);
            if (value != null)
                Write(to, inside, value);
            return;
        }
        if (type.IsEnum)
        {
            to.Write(Convert.ToInt64(value));
            return;
        }
        switch (Type.GetTypeCode(type))
        {
            case TypeCode.Boolean: to.Write((bool)value!); return;
            case TypeCode.Byte: to.Write((byte)value!); return;
            case TypeCode.SByte: to.Write((sbyte)value!); return;
            case TypeCode.Char: to.Write((ushort)(char)value!); return;
            case TypeCode.Int16: to.Write((short)value!); return;
            case TypeCode.UInt16: to.Write((ushort)value!); return;
            case TypeCode.Int32: to.Write((int)value!); return;
            case TypeCode.UInt32: to.Write((uint)value!); return;
            case TypeCode.Int64: to.Write((long)value!); return;
            case TypeCode.UInt64: to.Write((ulong)value!); return;
            case TypeCode.Single: to.Write((float)value!); return;
            case TypeCode.Double: to.Write((double)value!); return;
        }
        if (type == typeof(Entity))
            to.Write(NetWorld.NumberOf((Entity?)value));
        else if (type.IsAssignableTo(typeof(Component)))
            to.Write(NetWorld.NumberOf(((Component?)value)?.Entity));
        else if (type == typeof(Connection))
            to.Write(((Connection?)value)?.Number ?? 0);
        else if (value == null)
            to.Write(false);
        else if (type.IsValueType)
            foreach (var field in type.GetFields(Fields))
                Write(to, field.FieldType, field.GetValue(value));
        else
            WriteObject(to, type, value);
    }

    public static object? Read(BinaryReader from, Type type)
    {
        if (Nullable.GetUnderlyingType(type) is { } inside)
            return from.ReadBoolean() ? Read(from, inside) : null;
        if (type.IsEnum)
            return Enum.ToObject(type, from.ReadInt64());
        switch (Type.GetTypeCode(type))
        {
            case TypeCode.Boolean: return from.ReadBoolean();
            case TypeCode.Byte: return from.ReadByte();
            case TypeCode.SByte: return from.ReadSByte();
            case TypeCode.Char: return (char)from.ReadUInt16();
            case TypeCode.Int16: return from.ReadInt16();
            case TypeCode.UInt16: return from.ReadUInt16();
            case TypeCode.Int32: return from.ReadInt32();
            case TypeCode.UInt32: return from.ReadUInt32();
            case TypeCode.Int64: return from.ReadInt64();
            case TypeCode.UInt64: return from.ReadUInt64();
            case TypeCode.Single: return from.ReadSingle();
            case TypeCode.Double: return from.ReadDouble();
        }
        if (type == typeof(Entity))
            return NetWorld.Find(from.ReadUInt32());
        if (type.IsAssignableTo(typeof(Component)))
            return NetWorld.Find(from.ReadUInt32()) is { } entity ? ComponentOf(entity, type) : null;
        if (type == typeof(Connection))
            return NetSession.Find(from.ReadInt32());
        if (!type.IsValueType)
            return from.ReadBoolean() ? ReadObject(from, type) : null;
        var value = Activator.CreateInstance(type)!;
        foreach (var field in type.GetFields(Fields))
            field.SetValue(value, Read(from, field.FieldType));
        return value;
    }

    private static void WriteObject(BinaryWriter to, Type type, object value)
    {
        to.Write(true);
        switch (value)
        {
            case string text:
                to.Write(text);
                break;
            case Prefab prefab:
                to.Write(prefab.Name);
                to.Write(prefab.Uuid);
                break;
            case IDictionary table:
                to.Write7BitEncodedInt(table.Count);
                foreach (DictionaryEntry entry in table)
                {
                    Write(to, type.GetGenericArguments()[0], entry.Key);
                    Write(to, type.GetGenericArguments()[1], entry.Value);
                }
                break;
            case IList list:
                to.Write7BitEncodedInt(list.Count);
                foreach (var item in list)
                    Write(to, type.GetElementType() ?? type.GetGenericArguments()[0], item);
                break;
        }
    }

    private static object ReadObject(BinaryReader from, Type type)
    {
        if (type == typeof(string))
            return from.ReadString();
        if (type == typeof(Prefab))
            return Prefab.Known(from.ReadString(), from.ReadString());
        var count = from.Read7BitEncodedInt();
        if (count < 0 || count > from.BaseStream.Length)
            throw new InvalidDataException("a list is longer than its message");
        if (IsTable(type))
        {
            var table = (IDictionary)Activator.CreateInstance(type)!;
            for (var i = 0; i < count; ++i)
                table[Read(from, type.GetGenericArguments()[0])!] = Read(from, type.GetGenericArguments()[1]);
            return table;
        }
        if (type.IsArray)
        {
            var array = Array.CreateInstance(type.GetElementType()!, count);
            for (var i = 0; i < count; ++i)
                array.SetValue(Read(from, type.GetElementType()!), i);
            return array;
        }
        var list = (IList)Activator.CreateInstance(type)!;
        for (var i = 0; i < count; ++i)
            list.Add(Read(from, type.GetGenericArguments()[0]));
        return list;
    }

    private static object? ComponentOf(Entity entity, Type type) =>
        ScriptType.IsScript(type)
            ? ScriptWorld.Find(entity.Id, type)
            : typeof(Entity).GetMethod(nameof(Entity.Get))!.MakeGenericMethod(type).Invoke(entity, null);

    private static bool IsList(Type type) => type.IsGenericType && type.GetGenericTypeDefinition() == typeof(List<>);

    private static bool IsTable(Type type) => type.IsGenericType && type.GetGenericTypeDefinition() == typeof(Dictionary<,>);
}
