public sealed class Lamp : Script
{
    [Property] public Entity? Bulb;
    [Property, Range(0, 200, 0.5f)] public float Brightness = 45;
    [Property, Tip("Lit before the power is back")] public bool IsOn;
    [Property, Range(0, 1, 0.01f), Tip("How often it fails")] public float Flicker;

    private Light _light = null!;
    private float _wait;

    public void TurnOn()
    {
        IsOn = true;
        _wait = 0.7f;
        Sound.Play("Click", Bulb!.Transform.WorldPosition);
    }

    protected override void OnStart()
    {
        _light = Bulb!.Get<Light>()!;
        _light.Intensity = IsOn ? Brightness : 0;
    }

    protected override void OnUpdate()
    {
        _wait -= Time.Delta;
        var isStarting = _wait > 0;
        if (!isStarting && Flicker > 0 && Random.Shared.NextSingle() < Flicker * Time.Delta)
            _wait = 0.35f;
        var isDark = isStarting && MathF.Sin(Time.Now * 71) * MathF.Sin(Time.Now * 43) > 0.1f;
        _light.Intensity = IsOn && !isDark ? Brightness : 0;
        Bulb!.Get<MeshRenderer>()!.Visible = IsOn && !isDark;
    }
}
