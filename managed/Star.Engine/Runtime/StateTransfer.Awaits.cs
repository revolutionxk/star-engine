using System.Reflection;
using System.Runtime.CompilerServices;

namespace Star.Runtime;

internal sealed partial class StateTransfer
{
    public void Extend(StateTransfer next)
    {
        foreach (var (old, moved) in _moved.ToArray())
            _moved[old] = next.Move(moved);
        _to = next._to;
    }

    public void Continue(SendOrPostCallback work, object? state)
    {
        var box = state is Delegate { Target: Task target } ? target : state as Task;
        if (box?.GetType().GetField("StateMachine")?.GetValue(box) is IAsyncStateMachine paused)
            Resume(box, paused);
        else if (Move(work) is SendOrPostCallback moved)
            moved(Move(state));
    }

    private void Resume(Task old, IAsyncStateMachine paused)
    {
        if (Renew(paused) is not { } fresh)
        {
            Log.Warning($"{NameOf(paused.GetType())} was in an await when its code changed, and it can't go on from there");
            return;
        }
        fresh.MoveNext();
        if (TaskOf(fresh) is { } rest)
            rest.ContinueWith(done => Finish(old, BuilderOf(paused), done), TaskContinuationOptions.ExecuteSynchronously);
    }

    private IAsyncStateMachine? Renew(IAsyncStateMachine paused)
    {
        var type = paused.GetType();
        if (MachineLike(type) is not { } newType)
            return null;
        var fresh = RuntimeHelpers.GetUninitializedObject(newType);
        foreach (var fields in type.GetFields(Declared).GroupBy(NameInMethod))
        {
            var places = newType.GetFields(Declared).Where(field => NameInMethod(field) == fields.Key).ToArray();
            foreach (var (field, place) in fields.Zip(places))
                if (fields.Key == "<>t__builder")
                    place.SetValue(fresh, place.FieldType.GetMethod("Create")!.Invoke(null, null));
                else if (fields.Key == "<>u__" && place.FieldType != NewVersionOf(field.FieldType))
                    return null;
                else
                    Put(place, fresh, field.GetValue(paused));
        }
        return (IAsyncStateMachine)fresh;
    }

    private Type? MachineLike(Type type)
    {
        if (type.Assembly != from.Code)
            return NewVersionOf(type);
        if (StartOf(type) is not { } start || NewVersionOf(start) is not { } same || from.AwaitsIn(start) != _to.AwaitsIn(same))
            return null;
        return same.GetCustomAttribute<AsyncStateMachineAttribute>()?.StateMachineType;
    }

    private static MethodInfo? StartOf(Type machine) =>
        machine.IsGenericType ? null : machine.DeclaringType!.GetMethods(Declared | BindingFlags.Static)
            .FirstOrDefault(method => method.GetCustomAttribute<AsyncStateMachineAttribute>()?.StateMachineType == machine);

    private static string NameInMethod(FieldInfo field) => field.Name.TrimEnd("0123456789".ToCharArray());

    private static string NameOf(Type machine)
    {
        var owner = machine.DeclaringType!;
        while (IsGenerated(owner) && owner.DeclaringType is { } outer)
            owner = outer;
        return $"{owner.Name}.{machine.Name.Split('<', '>').First(part => part.Length > 0)}";
    }

    private static object BuilderOf(IAsyncStateMachine machine) =>
        machine.GetType().GetField("<>t__builder", Declared)!.GetValue(machine)!;

    private static Task? TaskOf(IAsyncStateMachine machine)
    {
        var builder = BuilderOf(machine);
        var task = builder.GetType().GetProperty("Task")?.GetValue(builder);
        return task as Task ?? task?.GetType().GetMethod("AsTask")!.Invoke(task, null) as Task;
    }

    private void Finish(Task old, object builder, Task done)
    {
        var type = builder.GetType();
        if (!done.IsCompletedSuccessfully)
        {
            type.GetMethod("SetException")!.Invoke(builder, [done.Exception?.InnerException ?? new TaskCanceledException(done)]);
            return;
        }
        var set = type.GetMethod("SetResult")!;
        if (set.GetParameters() is not [var result])
        {
            set.Invoke(builder, null);
            return;
        }
        var value = done.GetType().GetProperty("Result")!.GetValue(done);
        if (value != null && !result.ParameterType.IsInstanceOfType(value))
        {
            _moved[old] = done;
            value = null;
        }
        set.Invoke(builder, [value]);
    }

    private object? MoveTask(Task task)
    {
        if (ResultOf(task.GetType()) is not { } result)
            return task.IsCompletedSuccessfully ? Task.CompletedTask : task;
        if (!Holds(result))
            return task;
        if (!task.IsCompletedSuccessfully || NewVersionOf(result) is not { } newResult)
            return null;
        var value = Move(task.GetType().GetProperty("Result")!.GetValue(task));
        return typeof(Task).GetMethod(nameof(Task.FromResult))!.MakeGenericMethod(newResult).Invoke(null, [value]);
    }

    private static Type? ResultOf(Type? task)
    {
        while (task != null && !(task.IsGenericType && task.GetGenericTypeDefinition() == typeof(Task<>)))
            task = task.BaseType;
        return task?.GetGenericArguments()[0] is { Name: not "VoidTaskResult" } result ? result : null;
    }
}
