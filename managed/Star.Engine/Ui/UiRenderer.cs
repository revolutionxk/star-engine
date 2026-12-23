using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text.RegularExpressions;
using Microsoft.AspNetCore.Components;
using Microsoft.AspNetCore.Components.Rendering;
using Microsoft.AspNetCore.Components.RenderTree;
using Microsoft.AspNetCore.Components.Web;
using Microsoft.Extensions.Logging.Abstractions;
using Microsoft.JSInterop;

namespace Star.Runtime;

using IComponent = Microsoft.AspNetCore.Components.IComponent;

#pragma warning disable BL0006, BL0016

internal sealed partial class UiRenderer : Renderer
{
    private const string StopsEvent = "__internal_stopPropagation_on";
    private const string PreventsEvent = "__internal_preventDefault_on";

    private static readonly ProblemLog Problems = new();
    private static readonly Lazy<FieldInfo[]> Caches = new(FindCaches);
    private static bool _wasUsed;

    private readonly SortedDictionary<int, UiNode> _components = [];
    private readonly Dictionary<int, Part> _parts = [];
    private readonly HashSet<UiNode> _changedSelects = [];
    private readonly HashSet<int> _drawn = [];
    private readonly List<int> _toDraw = [];
    private readonly Dictionary<ulong, UiNode> _elements = [];
    private readonly Dictionary<string, UiNode> _references = [];
    private readonly HashSet<Type> _styled = [];
    private readonly ulong _body;
    private bool _isVisible = true;
    private bool _isRaised;

    public UiRenderer(Screen screen, IReadOnlyList<object> kept) : this(screen, new Maker(kept)) { }

    private UiRenderer(Screen screen, Maker maker) : base(GameServices.Provider, NullLoggerFactory.Instance, maker)
    {
        _wasUsed = true;
        _body = Ui.Open(this);
        ElementReferenceContext = new WebElementReferenceContext(new BrowserCalls(this));
        AddStyleOf(screen.GetType());
        var root = AssignRootComponentId(screen);
        _components[root] = new UiNode(_body) { Component = root };
        _ = RenderRootComponentAsync(root);
        maker.Finish();
    }

    public IEnumerable<object> Parts => _components[0].Parts.Select(id => (object)_parts[id].Component);

    public static void ForgetTypes()
    {
        if (!_wasUsed)
            return;
        foreach (var cache in Caches.Value)
            (cache.GetValue(null) as System.Collections.IDictionary)?.Clear();
    }

    public override Dispatcher Dispatcher { get; } = new MainDispatcher();

    public void Draw(Action drawScreen)
    {
        _drawn.Clear();
        drawScreen();
        _toDraw.Clear();
        _toDraw.AddRange(_components.Keys);
        foreach (var id in _toDraw)
            if (!_drawn.Contains(id) && _parts.TryGetValue(id, out var part) && part.Component is ComponentBase component)
                Redraw(component);
    }

    public void Show(bool isVisible)
    {
        if (_isVisible == isVisible)
            return;
        _isVisible = isVisible;
        Ui.Show(_body, isVisible);
    }

    public void Raise()
    {
        if (!_isRaised)
            Ui.SetAttribute(_body, "style", "z-index: 1000");
        _isRaised = true;
    }

    public void Close(bool isReloading)
    {
        foreach (var part in _parts.Values)
            part.IsKept = isReloading;
        Dispose();
        Ui.Close(_body);
    }

    public void Receive(ulong element, string name, UiEvent happened)
    {
        if (!_elements.TryGetValue(element, out var node) || node.Events == null)
            return;
        if (node.Tag == "select")
            node.Choice = happened.Value;
        if (node.Events.TryGetValue(name, out var handler))
            Dispatch(handler, node.Owner, ArgumentsOf(name, node, happened));
    }

    private async void Dispatch(ulong handler, int component, EventArgs arguments)
    {
        try
        {
            var field = arguments is ChangeEventArgs { Value: { } value } ? new EventFieldInfo { ComponentId = component, FieldValue = value } : null;
            await DispatchEventAsync(handler, field, arguments);
        }
        catch (Exception exception)
        {
            HandleException(exception);
        }
    }

    protected override void HandleException(Exception exception) => Problems.Write("A screen", exception.GetBaseException());

    protected override Task UpdateDisplayAsync(in RenderBatch batch)
    {
        var frames = batch.ReferenceFrames.Array;
        for (var i = 0; i < batch.UpdatedComponents.Count; ++i)
        {
            ref var diff = ref batch.UpdatedComponents.Array[i];
            _drawn.Add(diff.ComponentId);
            Apply(_components[diff.ComponentId], diff.Edits, frames);
        }
        for (var i = 0; i < batch.DisposedComponentIDs.Count; ++i)
        {
            _components.Remove(batch.DisposedComponentIDs.Array[i]);
            _parts.Remove(batch.DisposedComponentIDs.Array[i]);
        }
        foreach (var select in _changedSelects)
            if (select.Choice is { } choice && _elements.ContainsKey(select.Handle))
                Ui.SetAttribute(select.Handle, "value", choice);
        _changedSelects.Clear();
        return Task.CompletedTask;
    }

    protected override ComponentState CreateComponentState(int id, IComponent component, ComponentState? parent) =>
        _parts[id] = new Part(this, id, component, parent);

    private void Apply(UiNode component, ArrayBuilderSegment<RenderTreeEdit> edits, RenderTreeFrame[] frames)
    {
        var parent = component;
        var moves = new List<(int From, int To)>();
        foreach (var edit in edits)
            switch (edit.Type)
            {
                case RenderTreeEditType.PrependFrame:
                    InsertFrame(parent, edit.SiblingIndex, frames, edit.ReferenceFrameIndex);
                    break;
                case RenderTreeEditType.RemoveFrame:
                    Remove(parent, edit.SiblingIndex);
                    break;
                case RenderTreeEditType.SetAttribute:
                    SetAttribute(parent.Children[edit.SiblingIndex], frames[edit.ReferenceFrameIndex]);
                    break;
                case RenderTreeEditType.RemoveAttribute:
                    RemoveAttribute(parent.Children[edit.SiblingIndex], edit.RemovedAttributeName!);
                    break;
                case RenderTreeEditType.UpdateText:
                    UpdateText(parent, edit.SiblingIndex, frames[edit.ReferenceFrameIndex].TextContent);
                    break;
                case RenderTreeEditType.UpdateMarkup:
                    Remove(parent, edit.SiblingIndex);
                    InsertMarkup(parent, edit.SiblingIndex, frames[edit.ReferenceFrameIndex].MarkupContent);
                    break;
                case RenderTreeEditType.StepIn:
                    parent = parent.Children[edit.SiblingIndex];
                    break;
                case RenderTreeEditType.StepOut:
                    parent = parent.Parent!;
                    break;
                case RenderTreeEditType.PermutationListEntry:
                    moves.Add((edit.SiblingIndex, edit.MoveToSiblingIndex));
                    break;
                case RenderTreeEditType.PermutationListEnd:
                    parent.Reorder(moves);
                    moves.Clear();
                    break;
            }
    }

    private int InsertFrame(UiNode parent, int index, RenderTreeFrame[] frames, int at)
    {
        ref var frame = ref frames[at];
        switch (frame.FrameType)
        {
            case RenderTreeFrameType.Element:
                InsertElement(parent, index, frames, at);
                return 1;
            case RenderTreeFrameType.Text:
                InsertText(parent, index, frame.TextContent);
                return 1;
            case RenderTreeFrameType.Markup:
                InsertMarkup(parent, index, frame.MarkupContent);
                return 1;
            case RenderTreeFrameType.Component:
                var container = new UiNode(0) { Component = frame.ComponentId };
                parent.Insert(index, container);
                _components[frame.ComponentId] = container;
                AddStyleOf(frame.ComponentType);
                return 1;
            case RenderTreeFrameType.ElementReferenceCapture:
                parent.Reference = frame.ElementReferenceCaptureId;
                _references[parent.Reference] = parent;
                return 0;
            case RenderTreeFrameType.Region:
                return InsertRange(parent, index, frames, at + 1, at + frame.RegionSubtreeLength);
            default:
                return 0;
        }
    }

    private int InsertRange(UiNode parent, int index, RenderTreeFrame[] frames, int from, int to)
    {
        var first = index;
        for (var at = from; at < to; at += LengthOf(frames[at]))
            index += InsertFrame(parent, index, frames, at);
        return index - first;
    }

    private void InsertElement(UiNode parent, int index, RenderTreeFrame[] frames, int at)
    {
        ref var frame = ref frames[at];
        var tag = frame.ElementName.ToLowerInvariant();
        var node = new UiNode(Ui.Element(_body, tag)) { Tag = tag };
        _elements[node.Handle] = node;
        var inside = at + 1;
        var end = at + frame.ElementSubtreeLength;
        while (inside < end && frames[inside].FrameType == RenderTreeFrameType.Attribute)
            ++inside;
        var attributes = frames[(at + 1)..inside].ToLookup(attribute => attribute.AttributeName is "value" or "checked");
        foreach (var attribute in attributes[false].OrderBy(attribute => attribute.AttributeName != "type"))
            SetAttribute(node, attribute);
        InsertRange(node, 0, frames, inside, end);
        foreach (var attribute in attributes[true])
            SetAttribute(node, attribute);
        parent.Insert(index, node);
        NoteOption(node);
    }

    private void InsertText(UiNode parent, int index, string text) =>
        parent.Insert(index, new UiNode(IsNothing(text) ? 0 : Ui.Text(_body, text)));

    private void UpdateText(UiNode parent, int index, string text)
    {
        var node = parent.Children[index];
        if (node.Handle != 0 && !IsNothing(text))
        {
            Ui.SetText(node.Handle, text);
            return;
        }
        Remove(parent, index);
        InsertText(parent, index, text);
    }

    private void InsertMarkup(UiNode parent, int index, string markup)
    {
        var container = new UiNode(0);
        foreach (var handle in string.IsNullOrWhiteSpace(markup) ? [] : Ui.Markup(_body, Closed().Replace(markup, "<$1$2/>")))
            container.Children.Add(new UiNode(handle));
        parent.Insert(index, container);
    }

    private void Remove(UiNode parent, int index)
    {
        var node = parent.Children[index];
        parent.Children.RemoveAt(index);
        NoteOption(node);
        foreach (var inside in node.Everything())
        {
            _elements.Remove(inside.Handle);
            if (inside.Reference != null)
                _references.Remove(inside.Reference);
        }
        foreach (var handle in node.OwnHandles())
            Ui.Remove(handle);
    }

    private void SetAttribute(UiNode node, in RenderTreeFrame frame)
    {
        if (frame.AttributeEventHandlerId != 0)
        {
            Listen(node, frame.AttributeName[2..].ToLowerInvariant(), frame.AttributeEventHandlerId);
            return;
        }
        if (NameOf(frame.AttributeName) is not { } name)
            return;
        var value = frame.AttributeValue switch
        {
            null or false => null,
            true => "",
            var given => Convert.ToString(given, System.Globalization.CultureInfo.InvariantCulture),
        };
        if (name.StartsWith("prevent-", StringComparison.Ordinal))
            Ui.Hear(_body, name["prevent-".Length..]);
        node.IsSwitch |= name == "type" && value == "checkbox";
        Ui.SetAttribute(node.Handle, name, value);
        if (name == "value" && node.Tag == "select")
            node.Choice = value;
        NoteOption(node);
    }

    private void RemoveAttribute(UiNode node, string name)
    {
        if (name.StartsWith("on", StringComparison.Ordinal) && node.Events?.Remove(name[2..].ToLowerInvariant()) == true)
        {
            Ui.SetAttribute(node.Handle, "hears-" + name[2..].ToLowerInvariant(), null);
            Ui.SetAttribute(node.Handle, "takes-mouse", node.Events.Keys.Any(IsOfMouse) ? "" : null);
        }
        else if (NameOf(name) is { } known)
            Ui.SetAttribute(node.Handle, known, null);
    }

    private void Listen(UiNode node, string name, ulong handler)
    {
        node.Events ??= [];
        if (!node.Events.TryAdd(name, handler))
        {
            node.Events[name] = handler;
            return;
        }
        Ui.Hear(_body, name);
        Ui.SetAttribute(node.Handle, "hears-" + name, "");
        if (IsOfMouse(name))
            Ui.SetAttribute(node.Handle, "takes-mouse", "");
    }

    private static bool IsOfMouse(string name) =>
        name is "click" or "dblclick" || name.StartsWith("mouse", StringComparison.Ordinal) || name.StartsWith("drag", StringComparison.Ordinal);

    private static string? NameOf(string attribute) =>
        attribute.StartsWith(StopsEvent, StringComparison.Ordinal) ? "stop-" + attribute[StopsEvent.Length..] :
        attribute.StartsWith(PreventsEvent, StringComparison.Ordinal) ? "prevent-" + attribute[PreventsEvent.Length..] :
        attribute.StartsWith("__internal_", StringComparison.Ordinal) ? null : attribute;

    private void NoteOption(UiNode node)
    {
        if (node is { Tag: "option", Parent.Select: { } select })
            _changedSelects.Add(select);
    }

    private static bool IsNothing(string text) => text.Length == 0 || string.IsNullOrWhiteSpace(text) && text.Contains('\n');

    private void AddStyleOf(Type type)
    {
        if (_styled.Add(type) && GameCode.StyleOf(type) is { } file)
            Ui.AddStyle(_body, file);
    }

    [GeneratedRegex(@"<(br|hr|img|input|progress|link|meta)\b((?:[^>""]|""[^""]*"")*?)\s*/?>")]
    private static partial Regex Closed();

    private static FieldInfo[] FindCaches() =>
        new[] { typeof(ComponentBase).Assembly, typeof(MouseEventArgs).Assembly }
            .SelectMany(assembly => assembly.GetTypes())
            .Where(type => !type.ContainsGenericParameters)
            .SelectMany(type => type.GetFields(BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.DeclaredOnly))
            .Where(field => field.FieldType.IsGenericType && field.FieldType.GetGenericTypeDefinition() == typeof(System.Collections.Concurrent.ConcurrentDictionary<,>))
            .ToArray();

    private static int LengthOf(in RenderTreeFrame frame) => frame.FrameType switch
    {
        RenderTreeFrameType.Element => frame.ElementSubtreeLength,
        RenderTreeFrameType.Component => frame.ComponentSubtreeLength,
        RenderTreeFrameType.Region => frame.RegionSubtreeLength,
        _ => 1,
    };

    [UnsafeAccessor(UnsafeAccessorKind.Method, Name = "StateHasChanged")]
    private static extern void Redraw(ComponentBase component);

    [UnsafeAccessor(UnsafeAccessorKind.Field, Name = "_initialized")]
    private static extern ref bool IsInitialized(ComponentBase component);

    [UnsafeAccessor(UnsafeAccessorKind.Field, Name = "_hasCalledOnAfterRender")]
    private static extern ref bool HasBeenDrawn(ComponentBase component);

    private static EventArgs ArgumentsOf(string name, UiNode node, UiEvent happened) => name switch
    {
        "click" or "dblclick" or "mousedown" or "mouseup" or "mousemove" or "mouseover" or "mouseout" or "mouseenter" or "mouseleave" => new MouseEventArgs
        {
            Type = name, ClientX = happened.Mouse.X, ClientY = happened.Mouse.Y, Button = happened.Button,
            ShiftKey = happened.Shift, CtrlKey = happened.Control, AltKey = happened.Alt,
        },
        "keydown" or "keyup" => new KeyboardEventArgs
        {
            Type = name, Key = happened.Key, Code = happened.Key,
            ShiftKey = happened.Shift, CtrlKey = happened.Control, AltKey = happened.Alt,
        },
        "input" or "change" => new ChangeEventArgs { Value = node.IsSwitch ? happened.Value == "true" : happened.Value },
        "focus" or "blur" => new FocusEventArgs { Type = name },
        _ => EventArgs.Empty,
    };

    private sealed class BrowserCalls(UiRenderer owner) : IJSRuntime
    {
        public ValueTask<T> InvokeAsync<T>(string name, object?[]? arguments)
        {
            if (name != "Blazor._internal.domWrapper.focus" || arguments is not [ElementReference element, ..])
                throw new NotSupportedException($"'{name}' needs a browser, and screens have none");
            if (owner._references.TryGetValue(element.Id, out var node))
                Ui.Focus(node.Handle);
            return default;
        }

        public ValueTask<T> InvokeAsync<T>(string name, CancellationToken cancellation, object?[]? arguments) =>
            InvokeAsync<T>(name, arguments);
    }

    private sealed class Part(Renderer renderer, int id, IComponent component, ComponentState? parent)
        : ComponentState(renderer, id, component, parent)
    {
        public bool IsKept { get; set; }

        public override ValueTask DisposeAsync() => IsKept ? ValueTask.CompletedTask : base.DisposeAsync();
    }

    private sealed class Maker(IEnumerable<object> kept) : IComponentActivator
    {
        private readonly List<object> _kept = [.. kept];

        public IComponent CreateInstance(Type type)
        {
            var place = _kept.FindIndex(part => part.GetType() == type);
            if (place < 0)
                return (IComponent)Activator.CreateInstance(type)!;
            var known = _kept[place];
            _kept.RemoveAt(place);
            if (known is ComponentBase component)
                IsInitialized(component) = HasBeenDrawn(component) = true;
            return (IComponent)known;
        }

        public void Finish()
        {
            foreach (var part in _kept.OfType<IDisposable>())
                try
                {
                    part.Dispose();
                }
                catch (Exception exception)
                {
                    Problems.Write($"{part.GetType().Name}.Dispose", exception);
                }
            _kept.Clear();
        }
    }

    private sealed class MainDispatcher : Dispatcher
    {
        public override bool CheckAccess() => MainThread.IsHere;

        public override Task InvokeAsync(Action work) => InvokeAsync(() =>
        {
            work();
            return Task.FromResult(true);
        });

        public override Task InvokeAsync(Func<Task> work) => InvokeAsync(async () =>
        {
            await work();
            return true;
        });

        public override Task<T> InvokeAsync<T>(Func<T> work) => InvokeAsync(() => Task.FromResult(work()));

        public override Task<T> InvokeAsync<T>(Func<Task<T>> work)
        {
            if (CheckAccess())
                return work();
            var done = new TaskCompletionSource<T>();
            MainThread.Send(async () =>
            {
                try
                {
                    done.SetResult(await work());
                }
                catch (Exception exception)
                {
                    done.SetException(exception);
                }
            });
            return done.Task;
        }
    }
}
