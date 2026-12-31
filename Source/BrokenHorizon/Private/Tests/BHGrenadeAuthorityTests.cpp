#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHFragGrenade.h"
#include "BHSmokeGrenade.h"
#include "BHTacticalSupportZone.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHGrenadeAuthorityTest,
    "BrokenHorizon.Combat.Grenades.ServerOwnsLaunchAndKit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHGrenadeAuthorityTest::RunTest(const FString& Parameters)
{
    (void)Parameters;
    UClass* Character = ABHCharacter::StaticClass();
    for (const FName Name : {FName(TEXT("ServerBeginFragGrenadeCook")),
        FName(TEXT("ServerReleaseFragGrenade")), FName(TEXT("ServerThrowSmokeGrenade"))})
    {
        const UFunction* Request = Character->FindFunctionByName(Name);
        if (!TestNotNull(Name.ToString(), Request)) { continue; }
        TestTrue(TEXT("Press and release are ordered server requests"),
            Request->HasAllFunctionFlags(FUNC_Net | FUNC_NetServer | FUNC_NetReliable));
        // Cancelling is the only client-authored value. Never accept a transform, stock or fuse.
        const bool bRelease = Name == TEXT("ServerReleaseFragGrenade");
        TestTrue(TEXT("Request accepts input intent only"),
            Request->NumParms == (bRelease ? 1 : 0) &&
            (!bRelease || FindFProperty<FBoolProperty>(Request, TEXT("bCancel")) != nullptr));
    }

    // This test also runs before a net driver exists. Leave per-connection
    // delivery to PIE and verify the reflected callbacks without registering a layout.
    for (const FName Name : {FName(TEXT("FragGrenadeCount")), FName(TEXT("SmokeGrenadeCount"))})
    {
        const FProperty* Stock = FindFProperty<FProperty>(Character, Name);
        if (!TestNotNull(Name.ToString(), Stock)) { continue; }
        const FName ExpectedCallback = Name == TEXT("FragGrenadeCount")
            ? FName(TEXT("OnRep_FragInventory")) : FName(TEXT("OnRep_SmokeGrenadeInventory"));
        TestTrue(TEXT("Replicated stock refreshes the appropriate inventory"),
            Stock->HasAllPropertyFlags(CPF_Net | CPF_RepNotify) &&
            Stock->RepNotifyFunc == ExpectedCallback && Character->FindFunctionByName(ExpectedCallback));
    }

    const ABHFragGrenade* Frag = GetDefault<ABHFragGrenade>();
    const ABHSmokeGrenade* Smoke = GetDefault<ABHSmokeGrenade>();
    TestTrue(TEXT("Both projectiles replicate server movement"),
        Frag->GetIsReplicated() && Frag->IsReplicatingMovement() &&
        Smoke->GetIsReplicated() && Smoke->IsReplicatingMovement());
    TestTrue(TEXT("The resulting screen is shared"),
        GetDefault<ABHTacticalSupportZone>()->GetIsReplicated());
    TestEqual(TEXT("Negative hold cannot add time"), Frag->GetFuseDurationAfterCook(-1.f), Frag->GetFuseDuration());
    TestEqual(TEXT("One second held removes one second"), Frag->GetFuseDurationAfterCook(1.f), 2.5f);
    TestEqual(TEXT("A long hold retains the minimum fuse"), Frag->GetFuseDurationAfterCook(60.f), .6f);
    return true;
}

#endif
