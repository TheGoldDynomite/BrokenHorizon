#include "BHKeycard.h"

#include "BHCharacter.h"
#include "BHMissionData.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ABHKeycard::ABHKeycard()
{
    PrimaryActorTick.bCanEverTick = false;
    SetReplicates(true);

    KeycardMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("KeycardMesh")
    );

    InteractionCollision = CreateDefaultSubobject<UBoxComponent>(
        TEXT("InteractionCollision")
    );
    SetRootComponent(InteractionCollision);
    KeycardMesh->SetupAttachment(InteractionCollision);

    KeycardMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    KeycardMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    KeycardMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    KeycardMesh->SetSimulatePhysics(false);

    InteractionCollision->SetBoxExtent(FVector(35.0f, 65.0f, 20.0f));
    InteractionCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionCollision->SetCollisionResponseToChannel(
        ECC_Visibility,
        ECR_Block
    );
    InteractionCollision->SetGenerateOverlapEvents(false);
}

void ABHKeycard::PreRegisterAllComponents()
{
    Super::PreRegisterAllComponents();

    // The existing First Light card material only has conventional mesh
    // shaders. Select them before the placed card creates its render proxy.
    if (IsValid(KeycardMesh) && PersistenceID == TEXT("FirstLightRedKeycard") &&
        IsValid(GetWorld()) && GetWorld()->IsGameWorld())
    {
        KeycardMesh->SetForceDisableNanite(true);
    }
}

void ABHKeycard::BeginPlay()
{
    Super::BeginPlay();

    if (PersistenceID.IsNone())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Keycard %s has no persistence ID."),
            *GetPathName()
        );
    }
}

void ABHKeycard::Interact_Implementation(AActor* InteractingActor)
{
    if (!HasAuthority())
    {
        return;
    }

    ABHCharacter* Character = Cast<ABHCharacter>(InteractingActor);

    if (!IsValid(Character))
    {
        return;
    }

    bool bCollectorReceivedKeycard = false;
    int32 RecipientCount = 0;
    for (TActorIterator<ABHCharacter> It(GetWorld()); It; ++It)
    {
        ABHCharacter* PlayerCharacter = *It;
        if (!IsValid(PlayerCharacter) ||
            !PlayerCharacter->IsPlayerControlled())
        {
            continue;
        }

        const bool bCollected = PlayerCharacter->CollectKeycard(
            KeycardID,
            PersistenceID
        );
        if (bCollected)
        {
            ++RecipientCount;
        }
        if (PlayerCharacter == Character)
        {
            bCollectorReceivedKeycard = bCollected;
        }
    }

    if (!bCollectorReceivedKeycard)
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("BH_SHARED_KEYCARD_COLLECTED id=%s players=%d"),
        *KeycardID.ToString(),
        RecipientCount
    );

    Character->CompleteSharedObjective(
        BHObjectiveIds::FindRedKeycard
    );

    Destroy();
}

FText ABHKeycard::GetInteractionText_Implementation() const
{
    return FText::FromString(TEXT("Press [F] to Pick Up Red Keycard"));
}

FName ABHKeycard::GetPersistenceID() const
{
    return PersistenceID;
}
