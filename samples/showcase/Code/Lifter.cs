public sealed class Lifter : Script
{
    [Property, Tip("Where the motor of the joint goes next, in turns")] public float Low = 0;
    [Property] public float High = 2;
    [Property, Range(0.1f, 60, 0.1f), Tip("Seconds in each place")] public float Pause = 3;

    protected override async void OnStart()
    {
        var joint = Entity.Get<Joint>()!;
        while (Entity.IsValid)
        {
            joint.Goal = High;
            await Time.Wait(Pause);
            joint.Goal = Low;
            await Time.Wait(Pause);
        }
    }
}
