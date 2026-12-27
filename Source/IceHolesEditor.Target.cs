using UnrealBuildTool;

public class IceHolesEditorTarget : TargetRules
{
    public IceHolesEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("IceHoles");
    }
}
