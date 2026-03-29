// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class VTraceUtilities : ModuleRules
{
	public VTraceUtilities(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
                "Core",
				"CoreUObject",
				"Engine",
			}
			);
	}
}
