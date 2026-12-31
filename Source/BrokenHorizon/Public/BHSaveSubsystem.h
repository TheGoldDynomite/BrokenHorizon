#pragma once

#include "BHWarTypes.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "Containers/Ticker.h"
#include "UObject/StrongObjectPtr.h"
#include "BHSaveSubsystem.generated.h"

class ABHCharacter;
class UNetConnection;
class ABHEnemySoldier;
class UBHSaveGame;
class UWorld;
class FSubsystemCollectionBase;

enum class EBHLoadProgressResult : uint8 { Applied, Failed, TimedOut, Cancelled };
DECLARE_DELEGATE_FourParams(FBHLoadProgressCompletion, FGuid, EBHLoadProgressResult, FName, UWorld*);

struct FBHFirstLightCampaignSummary
{
    bool bExists = false;
    bool bAvailable = false;
    bool bFromBackup = false;
    bool bVictory = false;
    int32 Turn = 0;
    int32 Operations = 0;
    int32 Merit = 0;
    FName OpeningObjective = NAME_None;
};

using FBHSoloCampaignSummary = FBHFirstLightCampaignSummary;

struct FBHPendingSurrenderEnemyState
{
    FName SectorID = NAME_None;
    FTransform Transform = FTransform::Identity;
    bool bHasCombatState = false;
    float Health = 0.0f;
    int32 MagazineAmmo = 0;
    int32 ReserveAmmo = 0;
    int32 FragGrenades = 0;
    float CombatReadiness = 1.0f;
    bool bSurrendered = true;
    bool bCustodySecured = false;
    float SurrenderEscapeSecondsRemaining = 0.0f;
};

struct FBHPendingDefeatedEnemyState
{
    FName SectorID = NAME_None;
    FTransform Transform = FTransform::Identity;
};
UCLASS()
class BROKENHORIZON_API UBHSaveSubsystem
    : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(
        FSubsystemCollectionBase& Collection
    ) override;

    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool SaveProgress();

    bool SaveProgressForCharacter(ABHCharacter* Character);

    FBHSoloCampaignSummary GetSoloCampaignSummary() const;
    FBHFirstLightCampaignSummary GetFirstLightPairSummary() const;
    bool IsSoloCampaign() const { return ActiveCampaign == ECampaignProfile::Solo; }
    bool IsFirstLightPair() const { return ActiveCampaign == ECampaignProfile::FirstLightPair; }
    bool IsSharedCampaign() const { return ActiveCampaign == ECampaignProfile::Shared; }
    static constexpr int32 FirstLightPlayerLimit = 2;
    void EnterMainMenu();

#if WITH_DEV_AUTOMATION_TESTS
    // Inspect the isolated primary checkpoint with its normal integrity
    // checks. Never silently recover from the backup during a disk assertion.
    static UBHSaveGame* ReadPrimaryForTest(bool bSolo = false);
    static UBHSaveGame* ReadSoloBackupForTest();
#endif

    bool SavePlayerResources();

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool LoadProgress();

    // Acceptance is separate from restoration. A bound completion must be UObject-owned.
    bool PrepareLoadProgress(const FGuid& RequestID, FBHLoadProgressCompletion Completion);
    bool StartPreparedLoad(const FGuid& RequestID);
    bool CancelLoadProgress(const FGuid& RequestID);

    bool ReloadCheckpointAfterPlayerDeath(
        FName CasualtySectorID
    );

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool DeployNextOperation();

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool DeployOperation(
        FName SectorID,
        EBHWarPriorityType OperationType
    );

    bool DeployOperationForCharacter(
        ABHCharacter* RequestingCharacter,
        FName SectorID,
        EBHWarPriorityType OperationType
    );

    UFUNCTION(BlueprintPure, Category = "Save")
    bool HasSaveGame() const;

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool HasValidSaveGame() const;

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool DeleteSaveGame();

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool RecordConsumedWorldItem(FName PersistenceID);

    UFUNCTION(BlueprintPure, Category = "Save")
    bool IsWorldItemConsumed(FName PersistenceID) const;

    bool ApplyPendingSurrenderState(ABHEnemySoldier* Enemy);
    void RecordDefeatedEnemy(ABHEnemySoldier* Enemy);

private:
    static const FString SaveSlotName;
    static const FString BackupSaveSlotName;
    friend class UBHSessionSubsystem;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FBHFirstLightPairProfileTest;
#endif
    enum class ECampaignProfile : uint8 { Shared, Solo, FirstLightPair };
    ECampaignProfile ActiveCampaign = ECampaignProfile::Shared;
    FBHFirstLightCampaignSummary GetFirstLightSummary(ECampaignProfile Profile) const;
    bool SelectFirstLightCampaign(ECampaignProfile Profile, bool bContinue, FString& OutPackage);
    void RestoreCampaignBootstrap();
    void ResetCampaignState(UWorld* World);
    static FString CampaignSlot(ECampaignProfile Profile, bool bBackup);
    FString GetActiveSaveSlotName() const { return CampaignSlot(ActiveCampaign, false); }
    FString GetActiveBackupSaveSlotName() const { return CampaignSlot(ActiveCampaign, true); }
    static constexpr int32 SaveUserIndex = 0;

    bool IsClientCampaignWorld(const UWorld* World) const;

    ABHCharacter* FindPlayerCharacter(UWorld* World) const;

    UBHSaveGame* LoadBestSaveGame(bool* bOutUsedBackup = nullptr) const
    {
        return LoadCampaignSlots(ActiveCampaign, bOutUsedBackup);
    }
    UBHSaveGame* LoadCampaignSlots(ECampaignProfile Profile, bool* bOutUsedBackup) const;

    bool SavePrimaryWithBackup(UBHSaveGame* SaveData) const;

    // Only an uninterrupted server connection may reclaim its own kit.
    // These records never enter a profile or the serialized campaign.
    void RememberSquadDefense(UWorld* World, const UBHSaveGame& Saved, bool bUpdatePosition);
    bool RestoreSquadDefense(UWorld* World, ABHCharacter& Commander, FName Order);
    const UBHSaveGame* FindDefenseKit(const ABHCharacter& Member, FName Order) const;
    TMap<TWeakObjectPtr<UNetConnection>, TStrongObjectPtr<UBHSaveGame>> SquadKits;
    TArray<uint8> SquadCheckpoint;
    bool bRestoreSquadKits = false;

    bool ValidatePersistenceIDs(UWorld* World) const;

    bool ApplySaveData(
        UBHSaveGame* SaveData,
        UWorld* World
    );

    void HandlePostLoadMap(UWorld* LoadedWorld);

    enum class ELoadProgressPhase : uint8 { None, Prepared, AwaitDestination, Applying };
    bool BeginPreparedLoad(const FGuid& RequestID, UBHSaveGame* SaveData, bool bUsedBackup, FBHLoadProgressCompletion Completion);
    void FinishLoadProgress(FGuid RequestID, EBHLoadProgressResult Result, FName Reason, UWorld* AppliedWorld);
    void ApplyPendingSave(FGuid RequestID, TWeakObjectPtr<UWorld> ExpectedWorld);
    bool IsOwnedLoadWorld(const UWorld* World) const;
    bool TickLoadDeadline(float DeltaTime);
    void ClearLoadTimers();
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FBHSaveSubsystemTestAccess;
#endif
    FGuid ActiveLoadRequestID;
    FBHLoadProgressCompletion LoadCompletion;
    ELoadProgressPhase LoadPhase = ELoadProgressPhase::None;
    TWeakObjectPtr<UGameInstance> LoadGameInstance;
    TWeakObjectPtr<UWorld> LoadOriginWorld;
    TWeakObjectPtr<UWorld> LoadApplyWorld;
    FName LoadDestinationLevel;
    FTimerHandle LoadApplyTimer;
    FTSTicker::FDelegateHandle LoadDeadlineTicker;
    double LoadDeadlineSeconds = 0.0;
    bool bCheckpointWritesProtected = false;
    bool bExecutingLoadMutation = false;
    bool bLoadSubsystemDeinitializing = false;
    bool bCancelLoadAfterMutation = false;


    UFUNCTION()
    void HandleWarStateChanged(
        int32 TurnNumber,
        FName PrioritySectorID,
        EBHWarPriorityType PriorityType
    );

    void PerformWarAutosave();
    void ClearPendingWarAutosave(UWorld* World);
    void ScheduleFieldAutosave(UWorld* World);
    void PerformFieldAutosave();
    bool ShouldDeferCrashRecoveryAutosave() const;

#if !UE_BUILD_SHIPPING
    void StartContinueRecoveryTest();
    bool TickContinueRecoveryTest(float DeltaTime);
    void InstallContinueRecoveryFault(UWorld* World);
    void LogContinueRecoveryTest(const TCHAR* Phase, const FString& Detail = FString()) const;
    bool CheckContinueRecoveryWrites(const TCHAR* Stage);
    bool CheckContinueRecoveryReset();
    bool PrepareContinueRecoveryNegativeControl();
    FString ContinueRecoveryRunID;
    FString ContinueRecoveryDirectory;
    FString ContinueRecoveryPrimaryHash;
    FString ContinueRecoveryBackupHash;
    FTSTicker::FDelegateHandle ContinueRecoveryTicker;
    double ContinueRecoveryDeadline = 0.0;
    int32 ContinueRecoveryPhase = 0;
    bool bContinueRecoveryValid = false;
    bool bContinueRecoveryFaultInstalled = false;
    bool bContinueRecoveryApplyFailed = false;
    bool bContinueRecoveryApplied = false;
    TStrongObjectPtr<UBHSaveGame> ContinueRecoveryExpected;
#endif

    UPROPERTY(Transient)
    TObjectPtr<UBHSaveGame> PendingSaveData;

    TMap<FName, FBHPendingSurrenderEnemyState>
        PendingSurrenderEnemyStates;

    TMap<FName, FBHPendingDefeatedEnemyState> PendingDefeatedEnemyStates;

    FName PendingSurrenderLevelName = NAME_None;

    int32 PendingSaveApplyAttempts = 0;

    int32 PendingLoadedSchemaVersion = 0;

    bool bPendingLoadedFromBackup = false;

    FName PendingPlayerDeathAttritionSectorID = NAME_None;

    FDelegateHandle PostLoadMapHandle;

    TSet<FName> RuntimeConsumedWorldItemIDs;

    TMap<FName, FBHPendingDefeatedEnemyState> RuntimeDefeatedEnemyStates;

    FTimerHandle WarAutosaveTimerHandle;
    FTimerHandle FieldAutosaveTimerHandle;
    float WarAutosaveDelaySeconds = 5.0f;
    float FieldAutosaveIntervalSeconds = 90.0f;
    bool bSuppressWarAutosave = false;
    bool bCrashRecoveryLoadStarted = false;
};
