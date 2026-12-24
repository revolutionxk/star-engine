namespace Star.Runtime;

/// <summary>Turns the time of another machine into the time of this one, by the quickest messages.</summary>
internal sealed class NetClock
{
    private const double Drift = 0.01;

    private double? _ahead;

    public double Here(double there, double now)
    {
        var ahead = now - there;
        _ahead = _ahead is { } known && ahead > known ? known + (ahead - known) * Drift : ahead;
        return there + _ahead.Value;
    }
}

/// <summary>Where an entity of another player was. It is shown a little late, so that there is always a next place to go to.</summary>
internal sealed class NetPlaces
{
    private const double Delay = 0.1;
    private const float Jump = 6;

    private readonly List<(double Time, Vector3 Position, Quaternion Rotation)> _known = [];

    public void Clear() => _known.Clear();

    public void Add(double time, Vector3 position, Quaternion rotation)
    {
        if (_known.Count > 0 && time <= _known[^1].Time)
            return;
        if (_known.Count > 0 && (position - _known[^1].Position).Length > Jump)
            _known.Clear();
        _known.Add((time, position, rotation));
    }

    public (Vector3 Position, Quaternion Rotation)? At(double now)
    {
        var shown = now - Delay;
        while (_known.Count > 1 && _known[1].Time <= shown)
            _known.RemoveAt(0);
        if (_known.Count == 0)
            return null;
        var from = _known[0];
        if (_known.Count == 1 || shown <= from.Time)
            return (from.Position, from.Rotation);
        var to = _known[1];
        var share = (float)((shown - from.Time) / (to.Time - from.Time));
        return (Vector3.Lerp(from.Position, to.Position, share), Quaternion.Slerp(from.Rotation, to.Rotation, share));
    }
}
