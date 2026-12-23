using Star.Runtime;

namespace Star;

public sealed unsafe partial class SoundSource
{
    /// <summary>What it plays.</summary>
    public Sound? Sound
    {
        get => Native.TextAt(Native.Functions.SourceSound(Entity.Id)) is { Length: > 0 } name ? Star.Sound.Find(name) : null;
        set
        {
            if (value != null)
                value.GiveTo(Entity.Id);
            else
                fixed (byte* nothing = "\0"u8)
                    Native.Functions.SetSourceSound(Entity.Id, nothing, nothing);
        }
    }

    /// <summary>The sound that plays now, to jump to a time or wait for its end.</summary>
    public SoundHandle Handle => new(Native.Functions.SourceVoice(Entity.Id));

    /// <summary>Plays from the start.</summary>
    public void Play() => Native.Functions.SourceRestart(Entity.Id);

    public void Stop() => Playing = false;
}
