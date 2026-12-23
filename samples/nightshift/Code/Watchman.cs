public sealed class Watchman : Script
{
    private enum Mood { Rounds, Curious, Chasing }

    [Property, Tip("Places it goes through, one after the other")] public Entity? Rounds;
    [Property, Group("Senses"), Range(0, 60, 0.5f), Tip("Meters in the dark")] public float Sight = 8;
    [Property, Group("Senses"), Range(0, 60, 0.5f), Tip("Meters when the player holds a light, or the power is on")] public float SightInLight = 19;
    [Property, Group("Senses"), Range(10, 180, 1), Tip("Degrees")] public float FieldOfView = 120;
    [Property, Group("Moves"), Range(0, 10, 0.05f)] public float Walk = 1.15f;
    [Property, Group("Moves"), Range(0, 10, 0.05f)] public float Chase = 2.7f;
    [Property, Group("Fight"), Range(0, 100, 1)] public float Blow = 24;
    [Property, Group("Fight"), Range(0.2f, 5, 0.05f), Tip("Seconds between blows")] public float Pause = 1.3f;
    [Property] public Prefab? Drop;

    private static event Action<Vector3, float>? Noise;

    private NavigationAgent _agent = null!;
    private CharacterController _body = null!;
    private Animator _animator = null!;
    private Ragdoll _ragdoll = null!;
    private Mood _mood;
    private Vector3 _goal;
    private float _health = 100;
    private float _wait;
    private float _lost;
    private float _asks;
    private int _stop;

    public bool IsDead => _health <= 0;
    public bool IsDown => IsDead || _ragdoll.HasFallen;
    public bool IsChasing => _mood == Mood.Chasing && !IsDead;

    private Vector3 Head => Transform.WorldPosition + Vector3.Up * 1.55f;

    public static void Hear(Vector3 place, float reach) => Noise?.Invoke(place, reach);

    public void Shoot(RayHit hit, Vector3 way)
    {
        var height = hit.Point.Y - Transform.WorldPosition.Y;
        var isHead = height > 1.42f;
        var isLeg = height < 0.8f && !IsDown;
        _ragdoll.Push(way * (isHead ? 45 : isLeg ? 130 : 75), hit.Point);
        Hurt(isHead ? 100 : isLeg ? 22 : 38);
        if (isLeg && !IsDead)
            Trip(way * 60, hit.Point);
        Alert(Scene.All<Hero>().First().Transform.WorldPosition);
    }

    public void Shove(Vector3 impulse)
    {
        _ragdoll.Push(impulse, Transform.WorldPosition + Vector3.Up * 1.25f);
        Hurt(6);
        Alert(Transform.WorldPosition - impulse.Normalized * 3);
    }

    public void Trip(Vector3 impulse, Vector3 point)
    {
        if (!IsDead)
            _ragdoll.Fall(impulse, point);
        _wait = 2.4f;
        _isUp = false;
    }

    public void Alert(Vector3 place)
    {
        if (IsDead)
            return;
        if (_mood == Mood.Rounds)
            Sound.Play("Alert", Head);
        _goal = place;
        _mood = _mood == Mood.Chasing ? Mood.Chasing : Mood.Curious;
        _lost = 0;
    }

    private bool _isUp = true;

    protected override void OnStart()
    {
        _agent = Entity.Get<NavigationAgent>()!;
        _body = Entity.Get<CharacterController>()!;
        _animator = Entity.Get<Animator>()!;
        _ragdoll = Entity.Get<Ragdoll>()!;
        _goal = Transform.WorldPosition;
        Noise += OnNoise;
    }

    protected override void OnDestroy() => Noise -= OnNoise;

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        if (IsDead)
            return;
        if (!_isUp && _wait <= 0)
        {
            _ragdoll.State = RagdollState.Alive;
            _isUp = true;
        }
        if (IsDown || !_isUp)
        {
            _agent.Stop();
            _body.Walk = Vector3.Zero;
            return;
        }
        Think(Scene.All<Hero>().First());
        Turn();
        _animator.Speed = Math.Clamp(_body.Velocity.WithY(0).Length / 1.15f, 0, 2.2f);
    }

    protected override void OnDrawGizmos()
    {
        DebugOverlay.Cone(Head, -Transform.Forward, Sight, FieldOfView, Color.Yellow, fill: 0.06f);
        DebugOverlay.Circle(Transform.WorldPosition, SightInLight, color: Color.Yellow);
    }

    private void Think(Hero hero)
    {
        if (!hero.IsDead && Sees(hero))
        {
            if (_mood != Mood.Chasing)
                Sound.Play("Alert", Head);
            _mood = Mood.Chasing;
            _goal = hero.Transform.WorldPosition;
            _lost = 0;
        }
        switch (_mood)
        {
            case Mood.Chasing:
                Fight(hero);
                break;
            case Mood.Curious:
                Search();
                break;
            default:
                Go();
                break;
        }
    }

    private void Fight(Hero hero)
    {
        _lost += Time.Delta;
        if (_lost > 5 || hero.IsDead)
        {
            _mood = Mood.Curious;
            _lost = 0;
            return;
        }
        var way = (hero.Transform.WorldPosition - Transform.WorldPosition).WithY(0);
        if (way.Length > 1.25f)
        {
            MoveTo(_goal, Chase);
            return;
        }
        _agent.Stop();
        _body.Walk = Vector3.Zero;
        if (_wait > 0)
            return;
        _wait = Pause;
        _ragdoll.Push(way.Normalized * 85, Head);
        Sound.Play("Blow", Head);
        hero.Hurt(Blow, way.Normalized * 5 + Vector3.Up * 1.5f);
    }

    private void Search()
    {
        MoveTo(_goal, Walk * 1.5f);
        if ((_goal - Transform.WorldPosition).WithY(0).Length > 1.4f && !_agent.IsLost)
            return;
        _lost += Time.Delta;
        Transform.Rotation = Quaternion.FromDegrees(0, MathF.Sin(_lost * 1.6f) * 110 * Time.Delta) * Transform.Rotation;
        if (_lost > 5)
            _mood = Mood.Rounds;
    }

    private void Go()
    {
        if (Rounds == null || Rounds.Children.Count == 0)
            return;
        var stop = Rounds.Children[_stop % Rounds.Children.Count].Transform.WorldPosition;
        MoveTo(stop, Walk);
        if ((stop - Transform.WorldPosition).WithY(0).Length > 0.8f)
            _wait = Math.Max(_wait, 1.5f);
        else if (_wait <= 0)
            ++_stop;
    }

    private void MoveTo(Vector3 place, float speed)
    {
        _agent.Speed = speed;
        _asks -= Time.Delta;
        if (_asks > 0)
            return;
        _asks = 0.25f;
        _agent.MoveTo(place);
    }

    private void Turn()
    {
        var way = _mood == Mood.Chasing && !_agent.HasTarget ? _goal - Transform.WorldPosition : _body.Velocity;
        if (way.WithY(0).Length > 0.25f)
            Transform.Rotation = Quaternion.Slerp(Transform.Rotation, Quaternion.LookingAlong(-way.WithY(0)), Math.Min(Time.Delta * 7, 1));
    }

    private bool Sees(Hero hero)
    {
        var way = hero.Head - Head;
        var reach = hero.IsLit || Shift.Now?.HasPower == true ? SightInLight : Sight;
        var isAhead = Vector3.Dot(way.WithY(0).Normalized, -Transform.Forward) > MathF.Cos(FieldOfView * MathF.PI / 360);
        if (way.Length > reach || !isAhead && way.Length > 1.6f)
            return false;
        return Physics.Raycast(Head, way, way.Length, Entity) is not { } hit || hit.Entity == hero.Entity;
    }

    private void OnNoise(Vector3 place, float reach)
    {
        if (!IsDead && _mood != Mood.Chasing && Vector3.Distance(place, Transform.WorldPosition) < reach)
            Alert(place);
    }

    private void Hurt(float amount)
    {
        if (IsDead)
            return;
        _health -= amount;
        if (!IsDead)
            return;
        _agent.Stop();
        _agent.Entity.Remove<NavigationAgent>();
        _body.Walk = Vector3.Zero;
        _ragdoll.Fall();
        Drop?.Spawn(Transform.WorldPosition + Vector3.Up * 0.6f + Transform.Right * 0.4f);
    }
}
