namespace Star;

public sealed partial class Particles
{
    /// <summary>True after the last particle, when they do not loop.</summary>
    public bool IsFinished => !Loops && Elapsed > Delay + Duration + MathF.Max(Life.X, Life.Y);

    /// <summary>Starts from the beginning. The ones in the air stay until their time comes.</summary>
    public void Play()
    {
        Enabled = true;
        Elapsed = 0;
        ++Restarts;
    }

    /// <summary>No more particles are born. The ones in the air stay until their time comes.</summary>
    public void Stop() => Enabled = false;

    /// <summary>Gives birth to some particles now, on top of the rate, such as a puff on each step.</summary>
    public void Emit(int count) => Emitted += (uint)Math.Max(count, 0);
}
