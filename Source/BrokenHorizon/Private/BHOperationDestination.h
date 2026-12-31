#pragma once

#include "CoreMinimal.h"
#include "BHWarTypes.h"

class ACharacter;
class ABHDoor;
class ABHEnemySoldier;
class ABHSectorAnchor;
class APlayerStart;
struct FBHWarOperationForcePackage;

// A point-in-time lookup for deployment planning and initial activation only.
// Restored operations use their saved variation and center.
struct FBHOperationDestination
{
    ABHSectorAnchor* Anchor = nullptr;
    FVector Center = FVector::ZeroVector;
    FName Family;
    FName Variation;
    bool bAuthored = false;
    bool bDefendingCapturedCompound = false;
    bool bBridgeAssault = false;
    bool bDefendingCapturedBridge = false;
    bool bDepotAssault = false;
    bool bDefendingCapturedDepot = false;
    bool bPassAssault = false;

    bool IsWithinActivationRange(float DistanceCentimeters) const;
};

namespace BHOperationRoute
{
    bool IsKoronaCompoundHeld(const UWorld* World);
    // Both hosts use the captured site. Further regional orders still use the solo gate.
    inline constexpr float SquadDefenseRadius = 600.0f;
    inline constexpr float SquadInsertionDistance = 1000.0f;
    inline const FName FirstLightExtractionID(TEXT("FirstLightExtraction"));
    bool HasFirstLightVictory(const UWorld* World);
    bool HasKoronaDefenseVictory(const UWorld* World);
    // Attack A takes over these placed soldiers in preference to spawning a wave.
    TArray<ABHEnemySoldier*> FindAssaultGarrison(const UWorld* World);

    // Both the assault extraction and the postwar trip use the same side of the security door.
    APlayerStart* FindStagingShelter(const UWorld* World, const FVector& CompoundCenter, ABHDoor*& OutDoor);
    bool TryFindShelterArrival(ACharacter& Player, FVector& OutLocation, FRotator& OutRotation);
    bool ReturnFromFirstLight(ACharacter& Player);

    FBHOperationDestination Resolve(
        const UWorld* World,
        FName SectorID,
        EBHWarPriorityType Type,
        int32 VariationIndex,
        const FVector& PlayerLocation,
        const FVector& PlayerForward);

    FBHOperationDestination ResolveDeployment(
        const UWorld* World,
        FName SectorID,
        EBHWarPriorityType Type,
        int32 VariationIndex,
        const FVector& PlayerLocation,
        const FVector& PlayerForward);

    void ApplyForceModifiers(FBHWarOperationForcePackage& Forces, int32 VariationIndex);
    FString FormatDistance(float DistanceCentimeters);
    FText SectorLabel(const UWorld* World, FName SectorID);
    FText Label(EBHWarPriorityType Type, int32 VariationIndex);
}
