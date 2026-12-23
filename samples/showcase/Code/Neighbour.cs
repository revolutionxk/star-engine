public sealed class Neighbour : Script
{
    [Property, Tip("A scene of the project, such as Physics/Joints")] public string Name = "";
    [Property, Range(0, 500, 0.5f), Tip("Meters from here to who is walking")] public float Reach = 34;
    [Property] public Entity? Loaded;

    private bool _isComing;

    protected override void OnUpdate()
    {
        if (Scene.All<PointAndWalk>().FirstOrDefault() is not { } walker)
            return;
        var away = Vector3.Distance(walker.Transform.WorldPosition, Transform.WorldPosition);
        if (Loaded is not { IsValid: true } && away < Reach && !_isComing)
            Bring();
        else if (Loaded is { IsValid: true } && away > Reach + 2)
        {
            Loaded.Destroy();
            Loaded = null;
        }
    }

    private async void Bring()
    {
        _isComing = true;
        Loaded = await Scene.AddAsync(Name, Transform.WorldPosition);
        _isComing = false;
    }

    protected override void OnDrawGizmos() => DebugOverlay.Circle(Transform.WorldPosition, Reach, color: Color.Green, fill: 0.08f);
}
