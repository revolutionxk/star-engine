namespace Star;

public sealed partial class NavigationAgent
{
    /// <summary>Walks there by the shortest way, around walls and other agents. Call it again to follow what moves.</summary>
    public void MoveTo(Vector3 target)
    {
        Target = target;
        HasTarget = true;
        HasArrived = false;
    }

    public void Stop() => HasTarget = false;
}
