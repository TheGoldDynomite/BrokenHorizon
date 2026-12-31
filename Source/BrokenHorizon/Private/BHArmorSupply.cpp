#include "BHArmorSupply.h"

#include "BHCharacter.h"
#include "BHInjuryComponent.h"

ABHArmorSupply::ABHArmorSupply()
{
    InteractionText = NSLOCTEXT(
        "BrokenHorizon",
        "ArmorSupplyInteraction",
        "Install Armor Plate"
    );
}

void ABHArmorSupply::BeginPlay()
{
    // The original First Light map serialized plate settings on its helmet.
    // Recover only that stale tuple from the placed Blueprint's own defaults.
    if (!IsRuntimeSupply() && PersistenceID == TEXT("FirstLightHelmetSupply") &&
        HelmetDurabilityAmount == 0.0f && BodyArmorDurabilityAmount == 50.0f &&
        InteractionText.BuildSourceString() == TEXT("Install Armor Plate"))
    {
        const auto* Defaults = GetClass()->GetDefaultObject<ABHArmorSupply>();
        if (Defaults->HelmetDurabilityAmount > 0.0f && Defaults->BodyArmorDurabilityAmount == 0.0f)
        {
            HelmetDurabilityAmount = Defaults->HelmetDurabilityAmount;
            BodyArmorDurabilityAmount = Defaults->BodyArmorDurabilityAmount;
            InteractionText = Defaults->InteractionText;
        }
    }
    Super::BeginPlay();
}

bool ABHArmorSupply::TryApplyToCharacter(
    ABHCharacter* Character
)
{
    UBHInjuryComponent* InjuryComponent = IsValid(Character)
        ? Character->GetInjuryComponent()
        : nullptr;
    const float SafeHelmetAmount =
        FMath::Max(0.0f, HelmetDurabilityAmount);
    const float SafeBodyArmorAmount =
        FMath::Max(0.0f, BodyArmorDurabilityAmount);

    if (!IsValid(InjuryComponent) ||
        !InjuryComponent->RepairArmor(
            SafeHelmetAmount,
            SafeBodyArmorAmount
        ))
    {
        return false;
    }

    FString Feedback(TEXT("ARMOR RESUPPLY"));

    if (SafeHelmetAmount > 0.0f)
    {
        Feedback += TEXT("\nHELMET RESTORED");
    }

    if (SafeBodyArmorAmount > 0.0f)
    {
        Feedback += SafeHelmetAmount > 0.0f
            ? TEXT("  VEST RESTORED")
            : TEXT("\nVEST RESTORED");
    }

    Character->ShowStatusNotification(
        FText::FromString(Feedback)
    );
    return true;
}
