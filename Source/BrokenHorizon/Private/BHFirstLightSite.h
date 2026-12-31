#pragma once

#include "CoreMinimal.h"
#include "BHWarTypes.h"
#include "GameFramework/Actor.h"
#include "BHFirstLightSite.generated.h"

class ABHOpenWorldOperationDirector;
class ABHSectorResupplyStation;
class ABHSupplyBase;
class ANavMeshBoundsVolume;
class UMaterialInterface;
class UExponentialHeightFogComponent;
class USkyAtmosphereComponent;
class UPostProcessComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UBHWarSubsystem;
namespace BHFirstLight { struct FLayout; }

// Only the trigger exists until deployment or a saved player enters the
// site. Keep nearby navigation islands out of other insertion searches.
UCLASS(Abstract, Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightSite : public AActor
{
    GENERATED_BODY()

public:
    ABHFirstLightSite();
    static FVector SupplyDropLocation(const AActor& Soldier, bool bAmmo);
    static void FitCorridorDrop(ABHSupplyBase& Drop, UStaticMeshComponent& Target);
    static constexpr float PreparationSeconds = 20.0f;
    ABHSectorResupplyStation* CreatePreparationStation(ABHOpenWorldOperationDirector& Director,
        FName SourceSector, const FVector& LocalPosition, FRotator Facing);

protected:
    float DaylightExposureBias = 0.0f;
    void ConfigureArea(const FVector& Center, const FVector& Extent);
    bool EnsureBuilt(bool bAddNavigation = true);
    void ShowScene();
    void LeaveSite();
    virtual bool CanEnterSite() const { return true; }
    virtual void BuildSite() PURE_VIRTUAL(ABHFirstLightSite::BuildSite, );
    int32 BuildGeometry(const BHFirstLight::FLayout& Layout);
    UMaterialInterface* GetSurfaceMaterial(int32 Index) const;
    void SetSurfaceMaterial(int32 Index, UMaterialInterface* Material);
    UStaticMesh* GetBlockMesh() const { return Cube.Get(); }
    void AddSign(const FVector& Location, FRotator Facing, float Size, const FText& Message,
        FColor Tint = FColor(255, 230, 146));

    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
    virtual void NotifyActorEndOverlap(AActor* OtherActor) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    FVector BoundsCenter = FVector::ZeroVector;
    FVector BoundsExtent = FVector::ZeroVector;
    bool bBuilt = false;
    void AddNavigationBounds();
    void OnActorSpawned(AActor* Actor);
    void PlaceSupply(TWeakObjectPtr<ABHSupplyBase> Drop);
    FDelegateHandle DropHandler;
    TWeakObjectPtr<UBHWarSubsystem> ActiveWar;
    int32 LastVisibleTurn = INDEX_NONE;

    UFUNCTION()
    void RefreshConditions(int32 TurnNumber, FName PrioritySectorID, EBHWarPriorityType PriorityType);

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

    UPROPERTY(Transient)
    TObjectPtr<UPostProcessComponent> Grading;
};
