using Star.Runtime;

namespace Star;

/// <summary>One sound while it plays. After it ends nothing here does anything, so it is safe to keep.</summary>
public sealed unsafe class SoundHandle
{
    private static readonly List<(SoundHandle Handle, TaskCompletionSource Done)> Waits = [];

    private readonly ulong _voice;
    private RawVoice _nothing;

    internal SoundHandle(ulong voice) => _voice = voice;

    /// <summary>It is true from Play until the end or Stop, also while IsPaused.</summary>
    public bool IsPlaying => Native.Functions.VoiceSettings(_voice) != null;

    /// <summary>Ends with the sound, for use with await.</summary>
    public Task Finished
    {
        get
        {
            if (!IsPlaying)
                return Task.CompletedTask;
            var done = new TaskCompletionSource();
            Waits.Add((this, done));
            return done.Task;
        }
    }

    public float Volume { get => Voice.Volume; set => Voice.Volume = value; }

    /// <summary>2 is one octave higher and twice as fast.</summary>
    public float Pitch { get => Voice.Pitch; set => Voice.Pitch = value; }

    public bool Loop { get => Voice.Loops != 0; set => Voice.Loops = value ? (byte)1 : (byte)0; }

    public bool IsPaused { get => Voice.IsPaused != 0; set => Voice.IsPaused = value ? (byte)1 : (byte)0; }

    /// <summary>It goes on when another scene opens, like the music of a whole game.</summary>
    public bool KeepsPlaying { get => Voice.OutlivesScene != 0; set => Voice.OutlivesScene = value ? (byte)1 : (byte)0; }

    /// <summary>The volume that it obeys, besides its own.</summary>
    public Mixer Mixer { get => Mixer.At(Voice.Mixer); set => Voice.Mixer = value.Index; }

    /// <summary>Where it is in the world. Changing it takes the sound there. One that follows an entity goes back to it.</summary>
    public Vector3 Position
    {
        get => Voice.Position;
        set
        {
            Voice.Position = value;
            Voice.IsPlaced = 1;
        }
    }

    /// <summary>In meters. It has its full volume inside it.</summary>
    public float Radius { get => Voice.Radius; set => Voice.Radius = value; }

    /// <summary>In meters. Nobody hears it from farther than this.</summary>
    public float Distance { get => Voice.Distance; set => Voice.Distance = value; }

    /// <summary>Higher as it comes and lower as it goes away. 1 is what happens in the world, 0 turns it off.</summary>
    public float Doppler { get => Voice.Doppler; set => Voice.Doppler = value; }

    /// <summary>From 0 to 1, how much of it is lost behind what collides.</summary>
    public float MuffledByWalls { get => Voice.Walls; set => Voice.Walls = value; }

    /// <summary>How much of it the reverb zones hear.</summary>
    public float Reverb { get => Voice.Reverb; set => Voice.Reverb = value; }

    /// <summary>Seconds from its start. Change it to jump to another part.</summary>
    public float Time { get => Native.Functions.VoiceTime(_voice); set => Native.Functions.SetVoiceTime(_voice, value); }

    /// <summary>Ends it, at once or after it fades for some seconds.</summary>
    public void Stop(float fadeOut = 0) => Native.Functions.VoiceStop(_voice, fadeOut);

    internal static void EndWaits()
    {
        foreach (var wait in Waits.Where(wait => !wait.Handle.IsPlaying).ToArray())
        {
            Waits.Remove(wait);
            wait.Done.SetResult();
        }
    }

    internal static void ForgetWaits() => Waits.Clear();

    private ref RawVoice Voice
    {
        get
        {
            var voice = Native.Functions.VoiceSettings(_voice);
            if (voice != null)
                return ref *voice;
            _nothing = default;
            return ref _nothing;
        }
    }
}

/// <summary>A volume for many sounds at once, such as all the music. Every mixer also obeys Master.</summary>
public sealed unsafe class Mixer
{
    public static readonly Mixer Master = new(0);
    public static readonly Mixer Music = new(1);
    public static readonly Mixer Effects = new(2);
    public static readonly Mixer Voice = new(3);
    public static readonly Mixer Interface = new(4);

    private static readonly Mixer[] All = [Master, Music, Effects, Voice, Interface];

    private RawMixer _nothing;

    private Mixer(byte index) => Index = index;

    public float Volume { get => Settings.Volume; set => Settings.Volume = value; }

    public bool IsMuted { get => Settings.IsMuted != 0; set => Settings.IsMuted = value ? (byte)1 : (byte)0; }

    internal byte Index { get; }

    internal static Mixer At(byte index) => All[Math.Min(index, All.Length - 1)];

    private ref RawMixer Settings
    {
        get
        {
            var settings = Native.Functions.MixerSettings(Index);
            if (settings != null)
                return ref *settings;
            _nothing = default;
            return ref _nothing;
        }
    }
}
