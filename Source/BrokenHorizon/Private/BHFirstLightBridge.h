#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BHFirstLightBridge.generated.h"

class ABHOperationSiteMarker;
class ABHOpenWorldOperationDirector;
class ABHSectorResupplyStation;
class ABHSupplyBase;
class ANavMeshBoundsVolume;
class UMaterialInterface;
class UExponentialHeightFogComponent;
class USkyAtmosphereComponent;
class UStaticMesh;

// Runtime geometry for the First Light offset site. The site marker owns
// the location, so a saved order needs no extra transform or map package.
UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightBridge final : public AActor
{
    GENERATED_BODY()

public:
    ABHFirstLightBridge();

    static bool Supports(const ABHOperationSiteMarker& Marker);
    static ABHFirstLightBridge* PrepareForDeployment(UWorld* World, const FVector& Marker);
    static bool ContainsPosition(const FVector& Location, const FVector& Marker);
    static FVector EnemyOffset(int32 Wave, int32 Index, int32 Attempt);
    static FVector CounterattackOffset(int32 Wave, int32 Index, int32 Attempt);
    static FVector PatrolOffset(int32 Index);
    ABHSectorResupplyStation* CreateDefenseStation(ABHOpenWorldOperationDirector& Director);
    static constexpr double DeckStart = 720.0;
    static constexpr double DeckEnd = 2320.0;
    static constexpr float ApproachDistance = 3200.0f;
    static constexpr float DefenseDistance = 310.0f;
    static constexpr float PreparationSeconds = 20.0f;

protected:
    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
    virtual void NotifyActorEndOverlap(AActor* OtherActor) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    bool EnsureBuilt();
    bool bBuilt = false;
    void BuildCrossing();
    void AddNavigationBounds();
    void OnActorSpawned(AActor* Actor);
    void PlaceSupply(TWeakObjectPtr<ABHSupplyBase> Drop);
    FDelegateHandle DropHandler;

    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;

    UPROPERTY()
    TArray<TObjectPtr<UMaterialInterface>> Materials;

    UPROPERTY(Transient)
    TObjectPtr<ANavMeshBoundsVolume> NavigationBounds;

    UPROPERTY(Transient)
    TObjectPtr<USkyAtmosphereComponent> Sky;

    UPROPERTY(Transient)
    TObjectPtr<UExponentialHeightFogComponent> Haze;
};
