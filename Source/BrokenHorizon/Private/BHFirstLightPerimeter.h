#pragma once

class UPrimitiveComponent;

namespace BHFirstLight
{
// Install once per copy of the authored yard, including local movement prediction.
void ProtectWalkableEdges(UPrimitiveComponent& Surface);
}
