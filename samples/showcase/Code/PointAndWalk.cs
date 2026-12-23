public sealed class PointAndWalk : Script
{
    [Property, Tip("Shows where it goes")] public Entity? Mark;

    private NavigationAgent _agent = null!;

    protected override void OnStart() => _agent = Entity.Get<NavigationAgent>()!;

    protected override void OnUpdate()
    {
        if (Input.IsDown(MouseButton.Left) && Physics.Raycast(Camera.Main!.MouseRay, 200, Entity) is { } hit)
        {
            _agent.MoveTo(hit.Point);
            Mark!.Transform.WorldPosition = hit.Point;
        }
    }
}
