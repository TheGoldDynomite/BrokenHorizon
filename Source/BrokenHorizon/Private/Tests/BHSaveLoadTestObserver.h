#pragma once

#include "CoreMinimal.h"
#include "BHSessionSubsystem.h"
#include "UObject/Object.h"
#include "BHSaveLoadTestObserver.generated.h"

// Scoped native test callbacks for dynamic restoration events.
UCLASS(Transient)
class UBHSaveLoadTestObserver : public UObject
{
    GENERATED_BODY()

public:
    TFunction<void(float, float)> OnObservedHealth;
    TFunction<void()> OnSessionIdle;

    UFUNCTION()
    void HandleSessionStateChanged(EBHSessionState State, FText Message)
    {
        if (State == EBHSessionState::Idle && OnSessionIdle) { OnSessionIdle(); }
    }

    UFUNCTION()
    void HandleHealthChanged(float CurrentHealth, float MaxHealth)
    {
        if (OnObservedHealth) { OnObservedHealth(CurrentHealth, MaxHealth); }
    }
};
