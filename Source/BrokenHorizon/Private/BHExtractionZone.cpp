#include "BHExtractionZone.h"

#include "BHCharacter.h"
#include "BHFirstLightRally.h"
#include "BHHealthComponent.h"
#include "BHMissionData.h"
#include "BHObjectiveNotificationWidget.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
BHFirstLight::ERallyHold GetRallyHold(const ABHCharacter& Player, FName Objective)
{
    using BHFirstLight::ERallyHold;
    UWorld* World = Player.GetWorld();
    if (Objective != BHObjectiveIds::ReachExtraction || Player.IsRuntimeWarOperation() ||
        !World || World->GetNetMode() == NM_Standalone ||
        !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return ERallyHold::None;
    }

    // Match the players about to receive the shared result. Do not commit
    // while one would be left in the field with a death timer or no movement.
    for (TActorIterator<ABHCharacter> It(World); It; ++It)
    {
        if (!It->IsPlayerControlled() || It->IsRuntimeWarOperation() ||
            It->GetCurrentObjectiveID() != Objective) { continue; }
        const UBHHealthComponent* Health = It->GetHealthComponent();
        const ERallyHold Hold = BHFirstLight::MemberHold(IsValid(Health) && !Health->IsDead(),
            It->IsPlayerIncapacitated(), It->IsPlayerCasualtyStabilized());
        if (Hold != ERallyHold::None) { return Hold; }
    }
    return ERallyHold::None;
}

FText RallyMessage(BHFirstLight::ERallyHold Hold)
{
    using BHFirstLight::ERallyHold;
    if (Hold == ERallyHold::Replacement)
    {
        return NSLOCTEXT("BrokenHorizon", "RallyReplacement", "04 RALLY // Waiting for a replacement at the shelter");
    }
    if (Hold == ERallyHold::Medkit)
    {
        return NSLOCTEXT("BrokenHorizon", "RallyRevive", "04 RALLY // Partner stabilized. Use a medkit to revive them.");
    }
    return NSLOCTEXT("BrokenHorizon", "RallyAid", "04 RALLY // Partner down. Give aid or wait for a replacement.");
}
}

ABHExtractionZone::ABHExtractionZone()
{
    PrimaryActorTick.bCanEverTick = false;

    ExtractionRoot = CreateDefaultSubobject<USceneComponent>(
        TEXT("ExtractionRoot")
    );
    SetRootComponent(ExtractionRoot);

    ExtractionBox = CreateDefaultSubobject<UBoxComponent>(
        TEXT("ExtractionBox")
    );
    ExtractionBox->SetupAttachment(ExtractionRoot);
    ExtractionBox->SetBoxExtent(FVector(200.0f, 200.0f, 100.0f));
    ExtractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ExtractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    ExtractionBox->SetCollisionResponseToChannel(
        ECC_Pawn,
        ECR_Overlap
    );
    ExtractionBox->SetGenerateOverlapEvents(true);
    ExtractionBox->SetHiddenInGame(true);

    RequiredObjectiveId = BHObjectiveIds::EliminateGuard;
    ExtractionObjectiveId = BHObjectiveIds::ReachExtraction;
}

void ABHExtractionZone::BeginPlay()
{
    Super::BeginPlay();

    // Extraction changes shared mission state and must only be resolved by the
    // authority. Clients receive the resulting objective/debrief state through
    // the existing replicated character path.
    if (!HasAuthority())
    {
        return;
    }

    ExtractionBox->OnComponentBeginOverlap.AddDynamic(
        this,
        &ABHExtractionZone::HandleExtractionOverlap
    );
}

bool ABHExtractionZone::CanCompleteExtraction(
    FName RequiredObjectiveID,
    FName ExtractionObjectiveID,
    FName CurrentObjectiveID,
    const TArray<FName>& CompletedObjectiveIDs
)
{
    return !ExtractionObjectiveID.IsNone() &&
        CurrentObjectiveID == ExtractionObjectiveID &&
        (
            RequiredObjectiveID.IsNone() ||
            CompletedObjectiveIDs.Contains(RequiredObjectiveID)
        );
}

void ABHExtractionZone::HandleExtractionOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComponent,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult
)
{
    if (!HasAuthority() || bCompletionTriggered)
    {
        return;
    }

    TryExtraction(Cast<ABHCharacter>(OtherActor), false);
}

void ABHExtractionZone::RecheckRally()
{
    if (!HasAuthority() || bCompletionTriggered || !IsValid(ExtractionBox)) { return; }

    // Only a player still inside the box may finish the extraction. A player
    // walking back to give aid must return to Rally to claim the result.
    TArray<AActor*> Inside;
    ExtractionBox->GetOverlappingActors(Inside, ABHCharacter::StaticClass());
    for (AActor* Actor : Inside)
    {
        ABHCharacter* Player = Cast<ABHCharacter>(Actor);
        if (IsValid(Player) && Player->IsPlayerControlled() &&
            Player->GetCurrentObjectiveID() == ExtractionObjectiveId)
        {
            TryExtraction(Player, true);
            return;
        }
    }
}

void ABHExtractionZone::TryExtraction(ABHCharacter* Character, bool bRechecking)
{
    if (!IsValid(Character) || !Character->IsPlayerControlled())
    {
        return;
    }

    if (!CanCompleteExtraction(
            RequiredObjectiveId,
            ExtractionObjectiveId,
            Character->GetCurrentObjectiveID(),
            Character->GetCompletedObjectiveIDs()
        ))
    {
        if (!bRechecking) { OnExtractionUnavailable(Character); }
        return;
    }

    const BHFirstLight::ERallyHold Hold = GetRallyHold(*Character, ExtractionObjectiveId);
    if (Hold != BHFirstLight::ERallyHold::None)
    {
        if (!bRechecking)
        {
            OnExtractionUnavailable(Character);
            Character->ShowPriorityStatusNotification(RallyMessage(Hold), EBHNotificationPriority::High);
            UE_LOG(LogTemp, Display, TEXT("BH_FIRST_LIGHT_RALLY_WAIT player=%s reason=%d"),
                *Character->GetName(), static_cast<int32>(Hold));
        }
        GetWorldTimerManager().SetTimer(RallyRetryTimer, this, &ABHExtractionZone::RecheckRally, 0.5f, false);
        return;
    }

    GetWorldTimerManager().ClearTimer(RallyRetryTimer);
    OnExtractionAvailable(Character);

    if (!Character->CompleteSharedObjective(ExtractionObjectiveId) ||
        !Character->IsMissionComplete())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "Extraction zone %s could not complete mission. "
                "Ensure %s is the final mission objective."
            ),
            *GetPathName(),
            *ExtractionObjectiveId.ToString()
        );
        OnExtractionUnavailable(Character);
        return;
    }

    bCompletionTriggered = true;
    ExtractionBox->SetGenerateOverlapEvents(false);
    OnExtractionCompleted(Character);
}
