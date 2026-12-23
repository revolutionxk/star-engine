using System.Text;
using Star.Runtime;

namespace Star;

public sealed unsafe partial class Animator
{
    /// <summary>The names of the animations in the model.</summary>
    public IEnumerable<string> Clips
    {
        get
        {
            for (var i = 0; NameAt(i) is { } name; ++i)
                yield return name;
        }
    }

    /// <summary>Seconds that an animation takes at normal speed, or 0 when the model does not have it.</summary>
    public float LengthOf(string clip)
    {
        fixed (byte* name = Encoding.UTF8.GetBytes(clip + '\0'))
            return Native.Functions.ClipLength(Entity.Id, name);
    }

    /// <summary>Plays an animation once from the start. The task ends with it, so it can be awaited.</summary>
    public Task PlayOnce(string clip)
    {
        Clip = clip;
        Loop = false;
        Time = 0;
        return Star.Time.Wait(LengthOf(clip) / Math.Max(Math.Abs(Speed), 0.001f));
    }

    /// <summary>Plays an animation again and again.</summary>
    public void Play(string clip)
    {
        Clip = clip;
        Loop = true;
    }

    /// <summary>Where a joint is in the world, such as the hand that holds a sword.</summary>
    public (Vector3 Position, Quaternion Rotation)? Joint(string joint)
    {
        Vector3 position;
        Quaternion rotation;
        fixed (byte* name = Encoding.UTF8.GetBytes(joint + '\0'))
            return Native.Functions.JointPlace(Entity.Id, name, &position, &rotation) != 0 ? (position, rotation) : null;
    }

    private string? NameAt(int index)
    {
        var name = Native.Functions.ClipName(Entity.Id, index);
        return name != null ? Native.TextAt(name) : null;
    }
}
