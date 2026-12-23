public sealed class Puppet : Script
{
    [Property, Range(0, 60, 0.1f), Tip("Seconds before it is hit")] public float Delay = 2;
    [Property, Range(0, 60, 0.1f), Tip("Seconds on the ground. 0 stays there")] public float Rest = 4;
    [Property, Tip("The hit, in newtons for a second")] public Vector3 Hit = new(0, 60, 220);

    protected override async void OnStart()
    {
        var ragdoll = Entity.Get<Ragdoll>()!;
        while (Entity.IsValid)
        {
            await Time.Wait(Delay);
            ragdoll.Fall(Hit, Transform.WorldPosition + Vector3.Up * 1.3f);
            if (Rest <= 0)
                return;
            await Time.Wait(Rest);
            Transform.WorldPosition = Physics.Raycast(ragdoll.Position, Vector3.Down, 5, Entity)?.Point ?? ragdoll.Position;
            ragdoll.StandUp();
        }
    }
}
