using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text.Json;

namespace Star.Compiler;

internal static unsafe class Bridge
{
    private static readonly JsonSerializerOptions Options = new(JsonSerializerDefaults.Web);

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    public static int Compile(byte* request, int size, void* problems, void* code, void* symbols,
                              delegate* unmanaged[Cdecl]<void*, byte*, int, void> receiveText,
                              delegate* unmanaged[Cdecl]<void*, byte*, int, void> receiveBytes)
    {
        try
        {
            var asked = JsonSerializer.Deserialize<CompileRequest>(new ReadOnlySpan<byte>(request, size), Options)!;
            var answer = CodeCompiler.Compile(asked);
            Send(JsonSerializer.SerializeToUtf8Bytes(answer.Problems, Options), problems, receiveText);
            Send(answer.Code, code, receiveBytes);
            Send(answer.Symbols, symbols, receiveBytes);
            return answer.Code.Length > 0 ? 0 : 1;
        }
        catch (Exception exception)
        {
            CompileProblem[] failure = [new("", 0, 0, "", exception.Message, true)];
            Send(JsonSerializer.SerializeToUtf8Bytes(failure, Options), problems, receiveText);
            return 2;
        }
    }

    private static void Send(byte[] bytes, void* context, delegate* unmanaged[Cdecl]<void*, byte*, int, void> receive)
    {
        fixed (byte* start = bytes)
            receive(context, start, bytes.Length);
    }
}
