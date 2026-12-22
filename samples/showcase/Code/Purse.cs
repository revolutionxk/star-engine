public sealed class Purse : GameSystem
{
    private const float CoinsPerSecond = 3;

    public float Coins { get; private set; } = 40;

    public void Pay(int price) => Coins -= price;

    protected override void OnUpdate() => Coins += CoinsPerSecond * Time.Delta;
}
