public sealed class Party : Script, INetworkListener
{
    [Property, Tip("What each player gets")] public Prefab? Friend;
    [Property, Range(0, 20, 0.5f)] public float Around = 4;

    private static readonly Color[] Colors =
        [new(1, 0.3f, 0.2f), new(1, 0.7f, 0.2f), new(0.2f, 0.7f, 1), new(0.4f, 1, 0.4f), new(0.9f, 0.4f, 1), new(1, 1, 0.5f)];

    protected override void OnStart()
    {
        if (Network.IsHost && !Network.IsDedicated)
            Welcome(Network.Me);
    }

    public void OnPlayerJoined(Connection player)
    {
        Log.Info($"{player} is here");
        if (Network.IsHost)
            Welcome(player);
    }

    public void OnPlayerLeft(Connection player) => Log.Info($"{player} left");

    public void OnDisconnected()
    {
        Log.Info("The host left");
        Scene.Load("Gameplay/Together");
    }

    private void Welcome(Connection player)
    {
        var angle = player.Number * 1.9f;
        var place = Transform.WorldPosition + new Vector3(MathF.Cos(angle), 0, MathF.Sin(angle)) * Around;
        var friend = Friend!.Spawn<Friend>(place);
        friend.Color = Colors[player.Number % Colors.Length];
        friend.Entity.GiveTo(player);
    }
}
