using UnrealBuildTool;

public class IceHolesTarget : TargetRules
{
    public IceHolesTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("IceHoles");
    }
}
