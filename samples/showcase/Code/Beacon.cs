public sealed class Beacon : Script
{
    [Property] public Sound? Beep;
    [Property, Range(0.1f, 30, 0.1f), Tip("Seconds between one and the next")] public float Every = 1.2f;

    protected override async void OnStart()
    {
        while (true)
        {
            if (Beep != null)
                Entity.PlaySound(Beep);
            await Time.Wait(Every);
        }
    }
}
