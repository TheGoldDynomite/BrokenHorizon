#include "BHPlayerResolver.h"

#include "BHCharacter.h"
#include "BHFieldTransport.h"
#include "BHHealthComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

bool BHPlayerResolver::CanBeTargeted(const APawn* Pawn)
{
    if (!IsValid(Pawn))
    {
        return false;
    }
    const auto* Transport = Cast<ABHFieldTransport>(Pawn);
    const ABHCharacter* Player = Transport ? Transport->GetOccupant() : Cast<ABHCharacter>(Pawn);
    if (!IsValid(Player))
    {
        // Preserve the caller's existing treatment of other pawn classes.
        return !Transport && !Pawn->IsA<ABHCharacter>();
    }
    const UBHHealthComponent* Health = Player->GetHealthComponent();
    return !Player->IsPlayerIncapacitated() && IsValid(Health) && !Health->IsDead();
}

APawn* BHPlayerResolver::FindCombatPawn(
    const UObject* WorldContextObject,
    int32 PlayerIndex
)
{
    if (!IsValid(WorldContextObject) || PlayerIndex < 0)
    {
        return nullptr;
    }

    APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(
        WorldContextObject,
        PlayerIndex
    );

    if (!IsValid(PlayerPawn))
    {
        return nullptr;
    }

    if (PlayerPawn->IsA<ABHCharacter>())
    {
        return PlayerPawn;
    }

    if (const ABHFieldTransport* Transport =
        Cast<ABHFieldTransport>(PlayerPawn))
    {
        return IsValid(Transport->GetOccupant())
            ? PlayerPawn
            : nullptr;
    }

    return nullptr;
}

ABHCharacter* BHPlayerResolver::Find(
    const UObject* WorldContextObject,
    int32 PlayerIndex
)
{
    if (!IsValid(WorldContextObject) || PlayerIndex < 0)
    {
        return nullptr;
    }

    APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(
        WorldContextObject,
        PlayerIndex
    );

    if (!IsValid(PlayerPawn))
    {
        return nullptr;
    }

    if (ABHCharacter* Character =
        Cast<ABHCharacter>(PlayerPawn))
    {
        return Character;
    }

    if (const ABHFieldTransport* Transport =
        Cast<ABHFieldTransport>(PlayerPawn))
    {
        return Transport->GetOccupant();
    }

    return nullptr;
}
