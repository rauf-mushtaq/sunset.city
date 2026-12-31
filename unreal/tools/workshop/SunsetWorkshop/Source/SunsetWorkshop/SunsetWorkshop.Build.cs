using UnrealBuildTool;

public class SunsetWorkshop : ModuleRules
{
	public SunsetWorkshop(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		// (the list Epic's own MetaHumanCharacterMigrationEditor uses for the same calls)
		PrivateDependencyModuleNames.AddRange(new string[] {
			"UnrealEd", "EditorSubsystem", "SlateCore", "Slate", "HairStrandsCore", "RigLogicModule", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription",
			"MetaHumanSDKRuntime", "MetaHumanSDKEditor", "MetaHumanCoreTech", "MetaHumanCoreTechLib",
			"MetaHumanCharacter", "MetaHumanCharacterPalette", "MetaHumanCharacterEditor", "MetaHumanCharacterPaletteEditor", "MetaHumanDefaultPipeline"
		});
	}
}
