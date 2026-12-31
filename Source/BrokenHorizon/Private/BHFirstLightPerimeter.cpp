#include "BHFirstLightPerimeter.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"

void BHFirstLight::ProtectWalkableEdges(UPrimitiveComponent& Surface)
{
    // The route has one continuous 90 x 30 m deck. The shoreline, outlying
    // pads and nonblocking cliff scans are separate from this footprint.
    AActor* Ground = Surface.GetOwner();
    const auto& Bounds = Surface.Bounds;
    const FVector Half = Bounds.BoxExtent;
    static const FName PerimeterTag(TEXT("FirstLightFootBoundary"));
    if (!IsValid(Ground) || !Surface.IsRegistered() ||
        !Half.Equals(FVector(4500, 1500, 25), 1.0) ||
        !Bounds.Origin.Equals(FVector(4200, 0, -25), 1.0) ||
        Ground->FindComponentByTag<UBoxComponent>(PerimeterTag))
    {
        return;
    }

    // Keep the full lane width. Do not block fire, camera traces or the
    // WorldDynamic ferry crossing the east rim. Recast ends at the floor.
    const FVector Center = Bounds.Origin + FVector(0, 0, Half.Z + 250);
    constexpr double Lip = 25;
    auto AddEdge = [&](const FVector& Offset, const FVector& Extent)
    {
        UBoxComponent* Edge = NewObject<UBoxComponent>(Ground, NAME_None, RF_Transient);
        Edge->ComponentTags.Add(PerimeterTag);
        Edge->SetMobility(EComponentMobility::Static);
        Edge->SetupAttachment(&Surface);
        Edge->SetAbsolute(true, true, true);
        Edge->SetWorldLocation(Center + Offset);
        Edge->InitBoxExtent(Extent);
        Edge->SetCanEverAffectNavigation(false);
        Edge->SetGenerateOverlapEvents(false);
        Edge->CanCharacterStepUpOn = ECB_No;
        Edge->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Edge->SetCollisionObjectType(ECC_WorldStatic);
        Edge->SetCollisionResponseToAllChannels(ECR_Ignore);
        Edge->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        Edge->RegisterComponent();
    };

    for (const double Side : {-1.0, 1.0})
    {
        AddEdge({0, Side * (Half.Y + Lip), 0}, {Half.X + 2 * Lip, Lip, 350});
        AddEdge({Side * (Half.X + Lip), 0, 0}, {Lip, Half.Y, 350});
    }
}
