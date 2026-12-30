#pragma once

#if WITH_DEV_AUTOMATION_TESTS
#include "Templates/Function.h"

class UBHSaveSubsystem;

namespace BHSaveTest
{
    bool WithCheckpointWritesProtected(UBHSaveSubsystem& Save, TFunctionRef<bool()> Action);
}
#endif
