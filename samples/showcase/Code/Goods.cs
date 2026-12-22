public sealed record Goods(string Name, string Use, int Price, float Delivery)
{
    public static readonly Goods[] All =
    [
        new("Rope", "Thirty metres of hemp", 8, 2),
        new("Lamp oil", "Four nights of light", 12, 3),
        new("Net", "For whatever swims", 25, 4),
        new("Sailcloth", "Patches a torn sail", 38, 5),
        new("Compass", "Knows where north is", 70, 7),
        new("Sea chart", "The coast, down to the rocks", 110, 9),
    ];
}
