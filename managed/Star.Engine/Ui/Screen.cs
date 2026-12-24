using Microsoft.AspNetCore.Components;
using Microsoft.AspNetCore.Components.Rendering;
using Star.Runtime;

namespace Star;

/// <summary>A screen written in a .razor file with "@inherits Screen". Add it to an entity like any script.</summary>
public abstract class Screen : Script, Microsoft.AspNetCore.Components.IComponent, IHandleEvent
{
    private readonly RenderFragment _content;
    private RenderHandle _handle;
    private UiRenderer? _renderer;
    private object[] _kept = [];
    private int _shown;
    private bool _isStale = true;

    protected Screen() => _content = BuildRenderTree;

    /// <summary>The size of what the player sees, in the units of Input.MousePosition.</summary>
    public static unsafe Vector2 Size
    {
        get
        {
            Vector2 size;
            Native.Functions.ScreenSize(&size);
            return size;
        }
    }

    /// <summary>What the camera and the round corners of a phone cover on each side, in the units of Size. The styles have it in var(--safe-left), var(--safe-top), var(--safe-right) and var(--safe-bottom).</summary>
    public static unsafe Edges SafeArea
    {
        get
        {
            Edges edges;
            Native.Functions.ScreenInsets(&edges);
            return edges;
        }
    }

    [Property] public bool IsVisible { get; set; } = true;

    protected virtual void BuildRenderTree(RenderTreeBuilder builder) { }

    /// <summary>The screen is drawn again when this number changes. Without it, the engine compares the screen on every frame.</summary>
    protected virtual int? BuildHash() => null;

    /// <summary>Draws the screen again on this frame, for values that BuildHash does not cover.</summary>
    protected void StateHasChanged() => _isStale = true;

    internal IEnumerable<object> Parts => _renderer?.Parts ?? _kept;

    void Microsoft.AspNetCore.Components.IComponent.Attach(RenderHandle handle) => _handle = handle;

    Task Microsoft.AspNetCore.Components.IComponent.SetParametersAsync(ParameterView parameters)
    {
        _handle.Render(_content);
        return Task.CompletedTask;
    }

    async Task IHandleEvent.HandleEventAsync(EventCallbackWorkItem work, object? argument)
    {
        var task = work.InvokeAsync(argument);
        Redraw();
        if (task.IsCompletedSuccessfully)
            return;
        await task;
        Redraw();
    }

    private void Redraw()
    {
        _isStale = true;
        if (_renderer != null)
            _handle.Render(_content);
    }

    internal void Continue(Screen old, IEnumerable<object> parts)
    {
        IsVisible = old.IsVisible;
        _kept = [.. parts];
    }

    internal void Refresh()
    {
        if (_renderer == null)
        {
            if (!IsVisible)
                return;
            _renderer = new UiRenderer(this, _kept);
            _kept = [];
        }
        _renderer.Show(IsVisible);
        if (!IsVisible)
            return;
        var hash = BuildHash();
        if (!_isStale && hash is { } known && known == _shown)
            return;
        _shown = hash ?? 0;
        _isStale = false;
        _renderer.Draw(() => _handle.Render(_content));
    }

    internal void Raise() => _renderer?.Raise();

    internal void Close(bool isReloading = false)
    {
        _renderer?.Close(isReloading);
        _renderer = null;
        _isStale = true;
    }
}
