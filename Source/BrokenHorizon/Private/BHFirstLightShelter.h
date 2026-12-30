#pragma once

#include "BHFirstLightSite.h"
#include "BHFirstLightShelter.generated.h"

class ABHCharacter;
class UAnimSequence;
class USkeletalMesh;
class UStaticMesh;

// Presentation on the original playable ground. Never creates a second
// squad, a navigation island, a supply station or a new operation.
UCLASS(Transient, NotPlaceable, NotBlueprintable)
class ABHFirstLightShelter final : public ABHFirstLightSite
{
    GENERATED_BODY()

public:
    ABHFirstLightShelter();
    static void Present(ABHCharacter& Player);
    static bool IsInsideShelter(const ABHCharacter& Player);

private:
    void BuildSite() override;
    void FinishGraybox();
    void ShowSurvivor(const FBHFieldSquadMemberState& Member, int32 Slot);

    UPROPERTY()
    TObjectPtr<USkeletalMesh> Operative;

    UPROPERTY()
    TObjectPtr<UAnimSequence> Resting;

    UPROPERTY()
    TObjectPtr<UStaticMesh> Helmet;
};
