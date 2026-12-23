public sealed class FocusPuller : Script
{
    [Property, Range(0.1f, 30, 0.1f), Tip("Seconds on each thing")] public float Pause = 2.5f;
    [Property, Range(0.1f, 20, 0.1f), Tip("How fast the focus moves")] public float Speed = 3;

    private Camera _camera = null!;
    private int _next;
    private float _wait;

    protected override void OnStart() => _camera = Entity.Get<Camera>()!;

    protected override void OnUpdate()
    {
        var subjects = Entity.Find("Subjects")?.Children ?? [];
        if (subjects.Count == 0)
            return;
        _wait -= Time.Delta;
        if (_wait < 0)
        {
            _wait = Pause;
            _next = (_next + 1) % subjects.Count;
        }
        var away = Vector3.Dot(subjects[_next].Transform.WorldPosition - Transform.WorldPosition, Transform.Forward);
        _camera.FocusDistance += (away - _camera.FocusDistance) * (1 - MathF.Exp(-Speed * Time.Delta));
    }
}
