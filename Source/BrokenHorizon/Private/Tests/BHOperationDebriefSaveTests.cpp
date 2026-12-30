#if WITH_DEV_AUTOMATION_TESTS

#include "BHSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationDebriefSaveTest,
    "BrokenHorizon.Save.OperationDebriefRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationDebriefSaveTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    Save->OpenWorldOperationState.bReturningToStaging = true;
    Save->OperationDebrief = FText::FromString(
        TEXT("STAGING SHELTER // SQUAD RETURNED 2 // LOSSES 0\n\nATTACK // Korona Crossroads"));
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize operation to memory"), UGameplayStatics::SaveGameToMemory(Save, Bytes)))
    {
        return false;
    }
    const auto* Restored = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Load operation from memory"), Restored)) { return false; }
    TestTrue(TEXT("Return to staging survives save/load"), Restored->OpenWorldOperationState.bReturningToStaging);
    TestEqual(TEXT("Full multiline debrief survives save/load"),
        Restored->OperationDebrief.ToString(), Save->OperationDebrief.ToString());
    return true;
}

#endif
