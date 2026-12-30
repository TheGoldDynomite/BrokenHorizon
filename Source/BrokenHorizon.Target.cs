// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class BrokenHorizonTarget : TargetRules
{
	public BrokenHorizonTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		// Match the installed UnrealGame shared build settings on UE 5.8 and 5.9.
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("BrokenHorizon");
	}
}
