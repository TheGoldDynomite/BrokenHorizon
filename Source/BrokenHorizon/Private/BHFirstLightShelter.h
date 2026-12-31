#pragma once

#include "BHFirstLightSite.h"
#include "BHFirstLightShelter.generated.h"

class ABHCharacter;
class UBHSessionSubsystem;
class UAnimSequence;
class USkeletalMesh;
class UStaticMesh;
class USceneComponent;
enum class EBHSessionState : uint8;

// Presentation on the original playable ground. Never creates a second
// squad, a navigation island, a supply station or a new operation.
UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightShelter final : public ABHFirstLightSite
{
    GENERATED_BODY()

public:
    ABHFirstLightShelter();
    static void PrepareCorridor(ABHCharacter& Player);
    static void Present(ABHCharacter& Player);
    static FText GetOrdersReminder(const ABHCharacter& Player);
    static bool ContainsLocation(const FVector& Location);
    static bool IsInsideShelter(const ABHCharacter& Player);

private:
    static ABHFirstLightShelter* FindOrCreate(ABHCharacter& Player);
    void BuildSite() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void RefreshCorridor();
    void QueueRefresh();

    UFUNCTION()
    void HandleSiteTransition(AActor* Player, AActor* Site);

    UFUNCTION()
    void HandleSoloReady(EBHSessionState State, FText Message);

    TWeakObjectPtr<UBHSessionSubsystem> PendingSession;
    FTimerHandle PendingRefresh;
    bool bSurvivorsStaged = false;
    void FinishGraybox();
    void AddCaseTrim(USceneComponent* Parent, int32 Finish, FVector Center, FVector Size);
    void FinishAccessCard();
    void FinishSupplyCases();
    void FinishFieldEquipment(BHFirstLight::FLayout& Detail);
    void DressCheckpoint(BHFirstLight::FLayout& Detail);
    void AddLamp(FVector Location, FLinearColor Color);
    void ShowSurvivor(const FBHFieldSquadMemberState& Member, int32 Slot);

    UPROPERTY()
    TObjectPtr<USkeletalMesh> Operative;

    UPROPERTY()
    TObjectPtr<UAnimSequence> Resting;

    UPROPERTY()
    TObjectPtr<UStaticMesh> Helmet;
};
