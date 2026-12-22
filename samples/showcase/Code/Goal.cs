public sealed class Goal : Script
{
    [Property, Tip("The scene that opens when the player arrives")] public string NextScene = "Gameplay/Level";
    [Property, Range(0, 10, 0.1f), Tip("Seconds")] public float Wait = 1.5f;

    public bool HasArrived => _arrival < float.MaxValue;

    private float _arrival = float.MaxValue;

    protected override void OnTriggerEnter(Entity other)
    {
        if (other.Get<Player>() is not { } player)
            return;
        Log.Info($"Finished with {player.Coins} coins");
        _arrival = Math.Min(_arrival, Time.Now);
    }

    protected override void OnUpdate()
    {
        if (Time.Now > _arrival + Wait)
            Scene.Load(NextScene);
    }
}
