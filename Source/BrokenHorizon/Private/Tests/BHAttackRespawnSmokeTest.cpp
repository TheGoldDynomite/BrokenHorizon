#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHHealthComponent.h"
#include "BHOpenWorldOperationDirector.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
// Run only in an unattended standalone process with its own save directory.
bool IsIsolatedAttackRun(UWorld* World)
{
    const TCHAR* Args = FCommandLine::Get();
    FString UserDir, Suffix, Type;
    FParse::Value(Args, TEXT("UserDir="), UserDir);
    FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix);
    FParse::Value(Args, TEXT("BHTestOperationType="), Type);
    FPaths::NormalizeDirectoryName(UserDir);
    return IsValid(World) && World->WorldType == EWorldType::Game &&
        World->GetNetMode() == NM_Standalone && FParse::Param(Args, TEXT("unattended")) &&
        FParse::Param(Args, TEXT("game")) && FParse::Param(Args, TEXT("BHTestCommitPriorityOperation")) &&
        FParse::Param(Args, TEXT("BHTestForceAttackTarget")) &&
        FParse::Param(Args, TEXT("BHTestBeginCommittedOperation")) && Type == TEXT("Attack") &&
        Suffix.StartsWith(TEXT("Attack_")) && Suffix.Len() > 7 && FPaths::MakeValidFileName(Suffix) == Suffix &&
        !FPaths::IsRelative(UserDir) && UserDir.EndsWith(TEXT("/") + Suffix) &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), UserDir);
}

struct FAttackRespawnProbe
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Player;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<ABHOpenWorldOperationDirector> Director;
    FName OperationID;
    double Deadline = FPlatformTime::Seconds() + 30.0;

    bool Finish(bool bPassed, const TCHAR* Detail) const
    {
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_RESPAWN result=%s operation=%s detail=%s"),
            bPassed ? TEXT("success") : TEXT("failure"), *OperationID.ToString(), Detail);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
        return false;
    }

    bool Poll(float)
    {
        if (!World.IsValid()) { return Finish(false, TEXT("world_lost")); }
        const bool bExpired = FPlatformTime::Seconds() >= Deadline;
        APlayerController* PC = World->GetFirstPlayerController();
        ABHCharacter* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        UBHHealthComponent* Health = IsValid(Pawn) ? Pawn->GetHealthComponent() : nullptr;
        UCharacterMovementComponent* Movement = IsValid(Pawn) ? Pawn->GetCharacterMovement() : nullptr;
        if (!IsValid(Health) || !IsValid(Movement) || Pawn->GetController() != PC || !PC->IsLocalController())
        {
            if (!OperationID.IsNone() || bExpired) { return Finish(false, TEXT("missing_owned_pawn")); }
            return true;
        }

        const FBHOpenWorldOperationState State = Pawn->GetOpenWorldOperationState();
        const bool bActive = State.bHasSnapshot && State.bOperationActivated && !State.OperationID.IsNone() &&
            Pawn->GetAssignedWarSectorID() == FName(TEXT("NorthPass")) &&
            Pawn->GetAssignedWarPriorityType() == EBHWarPriorityType::Attack && State.OperationVariationIndex == 0;
        if (OperationID.IsNone())
        {
            if (bExpired) { return Finish(false, TEXT("attack_start_timeout")); }
            if (!bActive || Health->IsDead() || !Pawn->InputEnabled() || !Movement->IsMovingOnGround())
            {
                return true;
            }
            for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
            {
                if (It->IsOperationInProgress() && It->IsOperationActivated())
                {
                    if (Director.IsValid()) { return Finish(false, TEXT("multiple_directors")); }
                    Director = *It;
                }
            }
            if (!Director.IsValid()) { return Finish(false, TEXT("no_active_director")); }
            Player = Pawn;
            Controller = PC;
            OperationID = State.OperationID;
            Health->ApplyDamage(Health->GetCurrentHealth() + 10.0f, Pawn);
            if (!Health->IsDead() || Pawn->InputEnabled() || Movement->MovementMode != MOVE_None ||
                !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored())
            {
                return Finish(false, TEXT("death_state_missing"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_RESPAWN phase=dead sector=NorthPass variation=A operation=%s director=%s"),
                *OperationID.ToString(), *Director->GetName());
            return true;
        }

        if (Player.Get() != Pawn || Controller.Get() != PC || !bActive || OperationID != State.OperationID ||
            !Director.IsValid() || !Director->IsOperationInProgress() || !Director->IsOperationActivated())
        {
            return Finish(false, TEXT("ownership_or_operation_changed"));
        }
        const bool bAlive = !Health->IsDead() && Health->GetCurrentHealth() > 0 && !Pawn->IsPlayerIncapacitated();
        const bool bControls = Pawn->InputEnabled() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
        const bool bGrounded = Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor();
        if (!bExpired && !(bAlive && bControls && bGrounded)) { return true; }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_RESPAWN phase=recovery health=%.1f controls=%d grounded=%d director=%s location=%s"),
            Health->GetCurrentHealth(), bControls, bGrounded, *Director->GetName(), *Pawn->GetActorLocation().ToCompactString());
        return bAlive && bControls && bGrounded
            ? Finish(true, TEXT("same_operation_recovered"))
            : Finish(false, TEXT("recovery_timeout"));
    }
};

FAutoConsoleCommandWithWorld GAttackRespawnSmokeTest(
    TEXT("BH.TestAttackRespawn"),
    TEXT("Verify death and recovery in an isolated NorthPass Attack A run."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        if (!IsIsolatedAttackRun(World))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_ATTACK_RESPAWN result=failure detail=unsafe_fixture"));
            return;
        }
        const TSharedRef<FAttackRespawnProbe> Probe = MakeShared<FAttackRespawnProbe>();
        Probe->World = World;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.1f);
    }));
}

#endif
