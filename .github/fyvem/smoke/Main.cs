using Godot;

public partial class Main : Node
{
    public override void _Ready()
    {
        GD.Print("FYVEM_SMOKE_OK ", Engine.GetVersionInfo()["string"]);
    }
}
