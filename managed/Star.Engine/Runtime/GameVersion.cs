using System.Reflection;
using System.Reflection.Metadata;
using System.Reflection.Metadata.Ecma335;

namespace Star.Runtime;

internal sealed class GameVersion(Assembly code, byte[] symbols)
{
    private static readonly Guid AwaitsOfMethod = new("8B78CD68-2EDE-420B-980B-E15884B8AAA3");

    private readonly Lazy<Dictionary<int, int>> _awaits = new(() => CountAwaits(symbols));

    public Assembly Code { get; } = code;

    public int AwaitsIn(MethodInfo method) => _awaits.Value.GetValueOrDefault(method.MetadataToken);

    private static Dictionary<int, int> CountAwaits(byte[] symbols)
    {
        if (symbols.Length == 0)
            return [];
        using var provider = MetadataReaderProvider.FromPortablePdbStream(new MemoryStream(symbols));
        var reader = provider.GetMetadataReader();
        return reader.CustomDebugInformation.Select(reader.GetCustomDebugInformation)
                     .Where(info => reader.GetGuid(info.Kind) == AwaitsOfMethod)
                     .ToDictionary(info => MetadataTokens.GetToken(info.Parent), info => reader.GetBlobReader(info.Value).ReadCompressedInteger());
    }
}
