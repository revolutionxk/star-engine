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
        fixed (byte* name = NameOf(clip))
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
        fixed (byte* name = NameOf(joint))
            return Native.Functions.JointPlace(Entity.Id, name, &position, &rotation) != 0 ? (position, rotation) : null;
    }

    /// <summary>The state that the animation graph is in, such as "Ground" or "Ground/Turn".</summary>
    public string State => Native.TextAt(Native.Functions.GraphState(Entity.Id));

    /// <summary>How far the animation walked in the last frame, for clips with root motion.</summary>
    public Vector3 Travel
    {
        get
        {
            Vector3 travel;
            Native.Functions.GraphTravel(Entity.Id, &travel);
            return travel;
        }
    }

    /// <summary>Changes a number of the animation graph, such as how fast the character walks.</summary>
    public void Set(string parameter, float value)
    {
        fixed (byte* name = NameOf(parameter))
            Native.Functions.SetGraphNumber(Entity.Id, name, value);
    }

    /// <summary>Turns a switch of the animation graph on or off.</summary>
    public void Set(string parameter, bool value)
    {
        fixed (byte* name = NameOf(parameter))
            Native.Functions.SetGraphSwitch(Entity.Id, name, value ? (byte)1 : (byte)0);
    }

    /// <summary>Moves a point of the animation graph, such as what the character looks at.</summary>
    public void Set(string parameter, Vector3 value)
    {
        fixed (byte* name = NameOf(parameter))
            Native.Functions.SetGraphPoint(Entity.Id, name, &value);
    }

    /// <summary>Fires a trigger of the animation graph. It is over once a state answers it.</summary>
    public void Trigger(string parameter)
    {
        fixed (byte* name = NameOf(parameter))
            Native.Functions.FireGraphTrigger(Entity.Id, name);
    }

    public float GetNumber(string parameter)
    {
        fixed (byte* name = NameOf(parameter))
            return Native.Functions.GraphNumber(Entity.Id, name);
    }

    public bool GetSwitch(string parameter)
    {
        fixed (byte* name = NameOf(parameter))
            return Native.Functions.GraphSwitch(Entity.Id, name) != 0;
    }

    public Vector3 GetPoint(string parameter)
    {
        Vector3 point;
        fixed (byte* name = NameOf(parameter))
            Native.Functions.GraphPoint(Entity.Id, name, &point);
        return point;
    }

    private static byte[] NameOf(string text) => Encoding.UTF8.GetBytes(text + '\0');

    private string? NameAt(int index)
    {
        var name = Native.Functions.ClipName(Entity.Id, index);
        return name != null ? Native.TextAt(name) : null;
    }
}
