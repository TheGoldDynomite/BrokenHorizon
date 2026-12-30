#pragma once

#include "BHFirstLightSite.h"
#include "BHInteractable.h"
#include "BHFirstLightPass.generated.h"

class ABHOperationSiteMarker;
class UBoxComponent;
class UTextRenderComponent;

// The physical desk belongs to the pass. Only the live director can arm
// the radio and accept a transmission from its player.
UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHPassRadio final : public AActor, public IBHInteractable
{
    GENERATED_BODY()

public:
    ABHPassRadio();
    FText GetInteractionText_Implementation() const override;
    void Interact_Implementation(AActor* InteractingActor) override;

private:
    UPROPERTY()
    TObjectPtr<UBoxComponent> Panel;

    UPROPERTY()
    TObjectPtr<UTextRenderComponent> Indicator;
};

UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightPass final : public ABHFirstLightSite
{
    GENERATED_BODY()

public:
    ABHFirstLightPass();
    static constexpr double ApproachDistance = 3600.0;
    static bool Supports(const ABHOperationSiteMarker& Marker);
    static FVector ObjectiveFor(const ABHOperationSiteMarker& Marker);
    static bool ContainsPosition(const FVector& Location, const FVector& Objective);
    static ABHFirstLightPass* PrepareForDeployment(UWorld* World, const FVector& Objective);
    static FVector EnemyOffset(int32 Wave, int32 Index, int32 Attempt);
    static FVector PatrolOffset(int32 Index);
    ABHPassRadio* CreateRadio(ABHOpenWorldOperationDirector& Director);
    ABHSectorResupplyStation* CreateStagingStation(ABHOpenWorldOperationDirector& Director, FName Source);

private:
    bool CanEnterSite() const override;
    void BuildSite() override;
    void AddPines();
    void AddLamp(const FVector& Position, FLinearColor Color, float Radius);

    UPROPERTY()
    TObjectPtr<UStaticMesh> Cone;
};
