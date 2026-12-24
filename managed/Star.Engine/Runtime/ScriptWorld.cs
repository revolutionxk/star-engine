using System.Reflection;
using System.Text.Json;

namespace Star.Runtime;

internal static unsafe class ScriptWorld
{
    private static readonly Dictionary<ulong, List<Script>> ByEntity = [];
    private static readonly List<Entity> Doomed = [];
    private static readonly List<string> Saves = [];
    private static readonly Dictionary<(ulong Entity, ulong Type), Script> Shown = [];
    private static List<Script> _scripts = [];
    private static List<GameSystem> _systems = [];
    private static bool _isRunning;
    private static bool _isEntered;

    public static IReadOnlyList<Script> Scripts => _scripts;
    public static IReadOnlyList<GameSystem> Systems => _systems;

    public static IReadOnlyList<LoadingStep> Steps =>
        [.. _systems.Select(system => system.Step).Concat(_scripts.Select(script => script.Step))
                    .OfType<LoadingStep>().Where(step => step != LoadingStep.Nothing)];

    public static void Begin()
    {
        Clear();
        _isRunning = true;
        NetSession.BeginScene();
        _systems = GameCode.Systems.Select(Create).ToList();
    }

    public static void End()
    {
        _isRunning = false;
        foreach (var script in _scripts.ToArray())
            Retire(script);
        foreach (var system in _systems)
            if (system.HasStarted)
                Run(system, s => s.OnDestroy(), nameof(GameSystem.OnDestroy));
        NetSession.End();
        Clear();
    }

    public static void Replace(IReadOnlyDictionary<Script, Script> replaced, IReadOnlyList<GameSystem> systems, StateTransfer transfer)
    {
        foreach (var screen in _scripts.OfType<Screen>())
            screen.Close(isReloading: true);
        ++QueryShape.Revision;
        MainThread.HandOver(transfer);
        if (_isRunning)
            _systems = [.. systems];
        _scripts = _scripts.Where(replaced.ContainsKey).Select(script => replaced[script]).ToList();
        ByEntity.Clear();
        foreach (var script in _scripts)
        {
            Of(script.Entity.Id).Add(script);
            FillIn(script);
        }
    }

    public static T? Find<T>(ulong entity) where T : class =>
        ByEntity.TryGetValue(entity, out var scripts) ? scripts.OfType<T>().FirstOrDefault() : null;

    public static Script? Find(ulong entity, Type type) =>
        ByEntity.TryGetValue(entity, out var scripts) ? scripts.Find(type.IsInstanceOfType) : null;

    public static IEnumerable<T> All<T>() where T : class => _scripts.Where(script => script.IsAlive).OfType<T>().ToArray();

    public static IReadOnlyList<Script> On(ulong entity) => ByEntity.TryGetValue(entity, out var scripts) ? scripts : [];

    public static void Tell(Action<INetworkListener> news, string method)
    {
        foreach (var system in _systems.Where(system => system is INetworkListener).ToArray())
            Run(system, listener => news((INetworkListener)listener), method);
        foreach (var script in _scripts.Where(script => script is INetworkListener).ToArray())
            Run(script, listener => news((INetworkListener)listener), method);
    }

    public static Script Add(Entity entity, Type type)
    {
        Structure.Change();
        var description = GameCode.Find(type) ??
                          throw new InvalidOperationException($"{type.Name} is not a script that can be added");
        if (Native.Functions.ComponentAdd(entity.Id, description.Id) == 0)
            throw new InvalidOperationException($"{entity} no longer exists");
        return Attach(entity.Id, description);
    }

    public static void Create(ulong entity, ulong type, ReadOnlySpan<byte> values)
    {
        if (!_isRunning || GameCode.Find(type) is not { } description || Find(entity, type) != null)
            return;
        var reader = new Utf8JsonReader(values);
        description.ReadValues(JsonElement.ParseValue(ref reader), Attach(entity, description));
    }

    public static void Remove(ulong entity, ulong type)
    {
        if (Find(entity, type) is not { } script)
            return;
        Retire(script);
        var siblings = ByEntity[entity];
        siblings.Remove(script);
        if (siblings.Count == 0)
            ByEntity.Remove(entity);
    }

    public static Script? Find(ulong entity, ulong type) =>
        ByEntity.TryGetValue(entity, out var scripts) ? scripts.Find(script => script.TypeId == type) : null;

    public static void StoreValues(Entity entity)
    {
        if (ByEntity.TryGetValue(entity.Id, out var scripts))
            foreach (var script in scripts)
            {
                var values = script.Description.ValuesOf(script);
                fixed (byte* start = values)
                    Native.Functions.ComponentWrite(entity.Id, script.TypeId, start, values.Length);
            }
        foreach (var child in entity.Children)
            StoreValues(child);
    }

    public static void DestroyLater(Entity entity) => Doomed.Add(entity);

    public static void SaveLater(string file) => Saves.Add(file);

    public static int Load()
    {
        EndWaits();
        Enter();
        var left = _systems.Count(system => !IsLoaded(system));
        for (var i = 0; i < _scripts.Count; ++i)
            if (_scripts[i].IsAlive && !IsLoaded(_scripts[i]))
                ++left;
        Finish();
        if (left == 0)
            Time.StartOver();
        return left;
    }

    public static void Update()
    {
        EndWaits();
        Enter();
        NetSession.Receive();
        Start();
        NetWorld.Show();
        Each(system => system.OnUpdate(), nameof(GameSystem.OnUpdate));
        Each(type => type.HasUpdate, script => script.OnUpdate(), nameof(Script.OnUpdate));
        Each(system => system.OnLateUpdate(), nameof(GameSystem.OnLateUpdate));
        Each(type => type.HasLateUpdate, script => script.OnLateUpdate(), nameof(Script.OnLateUpdate));
        Each(type => type.IsScreen, script => ((Screen)script).Refresh(), "BuildRenderTree");
        Finish();
        NetWorld.Send();
    }

    public static void FixedUpdate()
    {
        Enter();
        Start();
        Each(system => system.OnFixedUpdate(), nameof(GameSystem.OnFixedUpdate));
        Each(type => type.HasFixedUpdate, script => script.OnFixedUpdate(), nameof(Script.OnFixedUpdate));
        Finish();
    }

    public static void Touch(ReadOnlySpan<RawContact> contacts)
    {
        foreach (var contact in contacts)
        {
            if (!ByEntity.TryGetValue(contact.Entity, out var scripts))
                continue;
            var other = new Entity(contact.Other);
            var collision = new Collision(other, contact.Point, contact.Normal, contact.Speed);
            foreach (var script in StartedOf(scripts))
                switch (contact.IsTrigger != 0, contact.HasBegun != 0)
                {
                    case (true, true): Run(script, s => s.OnTriggerEnter(other), nameof(Script.OnTriggerEnter)); break;
                    case (true, false): Run(script, s => s.OnTriggerExit(other), nameof(Script.OnTriggerExit)); break;
                    case (false, true): Run(script, s => s.OnCollisionStart(collision), nameof(Script.OnCollisionStart)); break;
                    case (false, false): Run(script, s => s.OnCollisionStop(collision), nameof(Script.OnCollisionStop)); break;
                }
        }
        Finish();
    }

    public static void HearAnimation(Entity animated, string name)
    {
        for (Entity? entity = animated; entity is not null; entity = entity.Parent)
            if (ByEntity.TryGetValue(entity.Id, out var scripts))
                foreach (var script in StartedOf(scripts))
                    Run(script, s => s.OnAnimationEvent(name), nameof(Script.OnAnimationEvent));
        Finish();
    }

    public static void BreakJoint(ulong entity)
    {
        if (ByEntity.TryGetValue(entity, out var scripts))
            foreach (var script in StartedOf(scripts))
                Run(script, s => s.OnJointBreak(), nameof(Script.OnJointBreak));
        Finish();
    }

    public static void DrawGizmos(ulong entity, ulong type, ReadOnlySpan<byte> values)
    {
        if ((Find(entity, type) ?? Show(entity, type, values)) is { } script)
            Run(script, s => s.OnDrawGizmos(), nameof(Script.OnDrawGizmos));
    }

    public static void ForgetShown() => Shown.Clear();

    private static Script? Show(ulong entity, ulong type, ReadOnlySpan<byte> values)
    {
        if (GameCode.Find(type) is not { } description)
            return null;
        if (!Shown.TryGetValue((entity, type), out var script))
        {
            script = description.Create();
            script.Entity = new Entity(entity);
            Shown[(entity, type)] = script;
        }
        var reader = new Utf8JsonReader(values);
        description.ReadValues(JsonElement.ParseValue(ref reader), script);
        return script;
    }

    private static Script Attach(ulong entity, ScriptType type)
    {
        var script = type.Create();
        script.Entity = new Entity(entity);
        _scripts.Add(script);
        Of(entity).Add(script);
        FillIn(script);
        return script;
    }

    private static void FillIn(Script script)
    {
        if (script is Screen screen)
            Run(script, _ => GameServices.FillIn(screen), "@inject");
    }

    private static void Enter()
    {
        if (_isEntered)
            return;
        _isEntered = true;
        NetSession.EnterScene();
    }

    private static void Start()
    {
        foreach (var system in _systems)
            if (!system.HasStarted && IsLoaded(system))
            {
                system.HasStarted = true;
                Run(system, s => s.OnStart(), nameof(GameSystem.OnStart));
            }
        for (var i = 0; i < _scripts.Count; ++i)
            if (!_scripts[i].HasStarted && IsLoaded(_scripts[i]))
            {
                _scripts[i].HasStarted = true;
                Run(_scripts[i], script => script.OnStart(), nameof(Script.OnStart));
            }
    }

    private static void EndWaits()
    {
        MainThread.Continue();
        Time.EndWaits();
        Input.EndWaits();
        SoundHandle.EndWaits();
        Scene.EndWaits();
    }

    private static bool IsLoaded(GameSystem system)
    {
        if (system.Step == null && system.GetType().GetMethod(nameof(GameSystem.OnLoad), BindingFlags.Instance | BindingFlags.NonPublic)!.DeclaringType == typeof(GameSystem))
            system.Step = LoadingStep.Nothing;
        if (system.Step == null)
            (system.Step = new LoadingStep()).Follow(system.OnLoad, system.Problems, $"{system.GetType().Name}.{nameof(GameSystem.OnLoad)}");
        return system.Step.IsDone;
    }

    private static bool IsLoaded(Script script)
    {
        if (script.Step == null && !script.Description.HasLoad)
            script.Step = LoadingStep.Nothing;
        if (script.Step == null)
            (script.Step = new LoadingStep()).Follow(script.OnLoad, script.Problems, $"{script.GetType().Name}.{nameof(Script.OnLoad)} on {script.Entity}");
        return script.Step.IsDone;
    }

    private static Script[] StartedOf(List<Script> scripts) => [.. scripts.Where(script => script.HasStarted)];

    private static void Each(Predicate<ScriptType> wants, Action<Script> work, string method)
    {
        var count = _scripts.Count;
        for (var i = 0; i < count; ++i)
            if (_scripts[i].HasStarted && wants(_scripts[i].Description))
                Run(_scripts[i], work, method);
    }

    private static void Each(Action<GameSystem> work, string method)
    {
        foreach (var system in _systems)
            if (system.HasStarted)
                Run(system, work, method);
    }

    private static void Run(GameSystem system, Action<GameSystem> work, string method)
    {
        try
        {
            work(system);
        }
        catch (Exception exception)
        {
            system.Problems.Write($"{system.GetType().Name}.{method}", exception);
        }
    }

    private static void Run(Script script, Action<Script> work, string method)
    {
        if (!script.IsAlive)
            return;
        try
        {
            work(script);
        }
        catch (Exception exception)
        {
            script.Problems.Write($"{script.GetType().Name}.{method} on {script.Entity}", exception);
        }
    }

    private static void Finish()
    {
        for (var i = 0; i < Doomed.Count; ++i)
            Native.Functions.EntityDestroy(Doomed[i].Id);
        Doomed.Clear();
        _scripts.RemoveAll(script => !script.IsAlive);
        Save();
    }

    private static void Save()
    {
        if (Saves.Count == 0)
            return;
        foreach (var root in Scene.Roots)
            StoreValues(root);
        foreach (var file in Saves)
            Native.WithText(file, (text, size) => Native.Functions.SceneSave((byte*)text, size));
        Saves.Clear();
    }

    private static void Retire(Script script)
    {
        if (!script.IsAlive)
            return;
        if (script.HasStarted)
            Run(script, s => s.OnDestroy(), nameof(Script.OnDestroy));
        (script as Screen)?.Close();
        script.IsAlive = false;
    }

    public static GameSystem Create(Type type) => (GameSystem)Activator.CreateInstance(type, nonPublic: true)!;

    private static List<Script> Of(ulong entity)
    {
        if (!ByEntity.TryGetValue(entity, out var scripts))
            ByEntity[entity] = scripts = [];
        return scripts;
    }

    private static void Clear()
    {
        MainThread.Restart();
        Time.ForgetWaits();
        Input.ForgetWaits();
        SoundHandle.ForgetWaits();
        Scene.ForgetWaits();
        ++QueryShape.Revision;
        _systems = [];
        _scripts = [];
        ByEntity.Clear();
        Doomed.Clear();
        Saves.Clear();
        Prefab.ForgetSpawned();
        _isEntered = false;
        ForgetShown();
    }
}
