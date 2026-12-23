public sealed class QuickSave : Script
{
    [Property, Tip("The name of the save")] public string Name = "Quick";

    protected override void OnUpdate()
    {
        if (Input.Pressed(Key.F6))
            SaveGame.WriteScene(Name);
        if (Input.Pressed(Key.F9) && !SaveGame.LoadScene(Name))
            Log.Warning("There is no quick save yet, press F6 first");
    }
}
