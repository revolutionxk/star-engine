public sealed class Pistol : Tool
{
    [Property] public Prefab? Hole;
    [Property] public Prefab? Spark;
    [Property] public Entity? Muzzle;
    [Property, Range(1, 30, 1)] public int Magazine = 8;
    [Property, Range(0, 90, 1)] public int Carried = 8;
    [Property, Range(0.05f, 1, 0.01f), Tip("Seconds between shots")] public float Pause = 0.17f;
    [Property, Range(0, 60, 0.5f), Tip("Newtons for a second on what it hits")] public float Punch = 9;
    [Property, Range(0, 10, 0.05f), Tip("Degrees")] public float Spread = 0.6f;

    private float _wait;
    private float _reloading;

    public int Loaded { get; private set; }
    public bool IsReloading => _reloading > 0;

    public void Give(int rounds) => Carried += rounds;

    protected override void OnStart()
    {
        base.OnStart();
        Loaded = Magazine;
    }

    protected override void LetGo() => _reloading = 0;

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        var flash = Muzzle!.Get<Light>()!;
        flash.Intensity = Math.Max(flash.Intensity - Time.Delta * 260, 0);
        if (!IsHeld || Shift.Now?.IsStopped != false)
            return;
        if (_reloading > 0 && (_reloading -= Time.Delta) <= 0)
            Fill();
        if (IsReloading)
            return;
        if (Input.Pressed("Reload") || Loaded == 0 && Carried > 0 && _wait <= 0)
            Reload();
        else if (Input.Pressed("Attack") && _wait <= 0)
            Pull();
    }

    private void Pull()
    {
        _wait = Pause;
        if (Loaded == 0)
        {
            Sound.Play("Click");
            return;
        }
        --Loaded;
        Recoil(0.09f);
        Hero.Kick(1.6f, Miss() * 1.5f);
        Muzzle!.Get<Light>()!.Intensity = 14;
        Sound.Play("Shot");
        Watchman.Hear(Hero.Head, 26);

        var way = (Hero.Eyes!.Transform.WorldRotation * Quaternion.FromDegrees(Miss() * Spread, Miss() * Spread)).Forward;
        if (Physics.Raycast(Hero.Head, way, 80, Hero.Entity) is { } hit)
            Hit(hit, way);
    }

    private void Hit(RayHit hit, Vector3 way)
    {
        Spark?.Spawn(hit.Point, Quaternion.LookingAlong(hit.Normal));
        if (hit.Entity.Get<Watchman>() is { } man)
        {
            man.Shoot(hit, way);
            return;
        }
        if (hit.Entity.Get<Breakable>() is { } breakable)
            breakable.Break(way * 4, hit.Point);
        else if (hit.Entity.Get<RigidBody>() is { Motion: RigidBodyMotion.Dynamic } body)
            body.Push(way * Punch, hit.Point);
        else if (Hole != null)
            Decal.Place(Hole, hit);
    }

    private void Reload()
    {
        if (Loaded == Magazine || Carried == 0)
            return;
        _reloading = 1.1f;
        Sound.Play("Reload");
    }

    private void Fill()
    {
        var taken = Math.Min(Magazine - Loaded, Carried);
        Loaded += taken;
        Carried -= taken;
    }

    private static float Miss() => Random.Shared.NextSingle() * 2 - 1;
}
