#pragma once

#include "BHFirstLightSite.h"
#include "BHFirstLightDepot.generated.h"

class ABHOperationSiteMarker;
class UStaticMesh;

// The apron is in front of the existing Eastern Depot facility. Coordinates
// are relative to the capture point, looking along -Y from the south gate.
UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightDepot final : public ABHFirstLightSite
{
    GENERATED_BODY()

public:
    ABHFirstLightDepot();

    static bool Supports(const ABHOperationSiteMarker& Marker);
    static FVector ObjectiveFor(const ABHOperationSiteMarker& Marker);
    static ABHFirstLightDepot* PrepareForDeployment(UWorld* World, const FVector& Objective);
    static bool ContainsPosition(const FVector& Location, const FVector& Objective);
    static FVector EnemyOffset(int32 Wave, int32 Index, int32 Attempt);
    static FVector CounterattackOffset(int32 Wave, int32 Index, int32 Attempt);
    static FVector PatrolOffset(int32 Index);
    ABHSectorResupplyStation* CreateStagingStation(ABHOpenWorldOperationDirector& Director, FName StagingSector);

    static constexpr float ApproachDistance = 3200.0f;
    static constexpr float DefenseDistance = 260.0f;

private:
    virtual bool CanEnterSite() const override;
    virtual void BuildSite() override;
    void AddLamp(const FVector& Position, bool bWarm);
    void AddFuelTanks();

    UPROPERTY()
    TObjectPtr<UStaticMesh> Cylinder;
};
