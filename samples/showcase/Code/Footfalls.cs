public sealed class Footfalls : Script
{
    [Property, Tip("Plays on the \"step\" events of the animation")] public Sound? Step;
    [Property] public Sound? Jump;
    [Property] public Sound? Land;
    [Property, Range(0, 20, 0.1f), Tip("Meters per second that land at full volume")] public float Hard = 6;

    private CharacterController _body = null!;
    private bool _wasOnGround = true;
    private float _fall;

    protected override void OnStart() => _body = Entity.Get<CharacterController>()!;

    protected override void OnUpdate()
    {
        if (_wasOnGround && !_body.OnGround && _body.Velocity.Y > 1)
            Play(Jump, 1);
        if (!_wasOnGround && _body.OnGround && _fall > 1)
            Play(Land, Math.Min(_fall / Hard, 1));
        _wasOnGround = _body.OnGround;
        _fall = -_body.Velocity.Y;
    }

    protected override void OnAnimationEvent(string name)
    {
        if (name == "step" && _body.OnGround)
            Play(Step, 1);
    }

    private void Play(Sound? sound, float volume) => sound?.Play(Transform.WorldPosition, volume);
}
