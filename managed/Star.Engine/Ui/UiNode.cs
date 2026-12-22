namespace Star.Runtime;

internal sealed class UiNode(ulong handle)
{
    public ulong Handle { get; set; } = handle;
    public UiNode? Parent { get; private set; }
    public List<UiNode> Children { get; } = [];
    public Dictionary<string, ulong>? Events { get; set; }
    public int? Component { get; init; }
    public string Tag { get; init; } = "";
    public string? Choice { get; set; }
    public string? Reference { get; set; }
    public bool IsSwitch { get; set; }

    public UiNode Host => Handle != 0 ? this : Parent!.Host;
    public int Owner => Component ?? Parent!.Owner;
    public UiNode? Select => Tag == "select" ? this : Parent?.Select;

    public IEnumerable<int> Parts
    {
        get
        {
            var waiting = new Queue<UiNode>([this]);
            while (waiting.TryDequeue(out var component))
                foreach (var inside in component.Children.SelectMany(child => child.FirstComponents()))
                {
                    yield return inside.Component!.Value;
                    waiting.Enqueue(inside);
                }
        }
    }

    public void Insert(int index, UiNode child)
    {
        child.Parent = this;
        Children.Insert(index, child);
        var before = child.NextHandle();
        foreach (var handle in child.OwnHandles())
            Ui.Insert(Host.Handle, handle, before);
    }

    public IEnumerable<ulong> OwnHandles() => Handle != 0 ? [Handle] : Children.SelectMany(child => child.OwnHandles());

    public IEnumerable<UiNode> Everything() => Children.SelectMany(child => child.Everything()).Prepend(this);

    public void Reorder(IReadOnlyList<(int From, int To)> moves)
    {
        var moved = moves.Select(move => (Node: Children[move.From], move.To)).ToArray();
        foreach (var (node, to) in moved)
            Children[to] = node;
        var before = Children.Count > 0 ? Children[^1].NextHandle() : 0;
        for (var i = Children.Count - 1; i >= 0; --i)
            foreach (var handle in Children[i].OwnHandles().Reverse())
            {
                Ui.Insert(Host.Handle, handle, before);
                before = handle;
            }
    }

    private IEnumerable<UiNode> FirstComponents() =>
        Component != null ? [this] : Children.SelectMany(child => child.FirstComponents());

    private ulong NextHandle()
    {
        for (var node = this; node.Parent is { } parent; node = parent)
        {
            for (var i = parent.Children.IndexOf(node) + 1; i < parent.Children.Count; ++i)
                if (parent.Children[i].OwnHandles().FirstOrDefault() is var handle and not 0)
                    return handle;
            if (parent.Handle != 0)
                break;
        }
        return 0;
    }
}
