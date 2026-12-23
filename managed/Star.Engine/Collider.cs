namespace Star;

public sealed partial class Collider
{
    /// <summary>The name of its collision layer, from the settings of the project.</summary>
    public string LayerName
    {
        get => LayerMask.NameOf(Layer);
        set => Layer = LayerMask.Find(value);
    }
}
