#include "BHFirstLightSounds.h"

#include "BHDoor.h"
#include "BHFirstLightSoundTiming.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogBHFirstLightSound, Warning, All);

namespace
{
USoundAttenuation* MakeRange(UObject* Outer, float Near, float Far)
{
    auto* Range = NewObject<USoundAttenuation>(Outer, NAME_None, RF_Transient);
    auto& Attenuation = Range->Attenuation;
    Attenuation.bAttenuate = true;
    Attenuation.bSpatialize = true;
    Attenuation.StereoSpread = 20.f;
    Attenuation.bApplyNormalizationToStereoSounds = true;
    Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
    Attenuation.FalloffMode = ENaturalSoundFalloffMode::Silent;
    Attenuation.dBAttenuationAtMax = -48.f;
    Attenuation.AttenuationShape = EAttenuationShape::Sphere;
    Attenuation.AttenuationShapeExtents = FVector(Near, 0, 0);
    Attenuation.FalloffDistance = Far - Near;
    Attenuation.bEnableOcclusion = true;
    Attenuation.OcclusionVolumeAttenuation = 0.44f;
    Attenuation.OcclusionLowPassFilterFrequency = 1800.f;
    return Range;
}

USoundConcurrency* MakeLimit(UObject* Outer, int32 Voices, float Retrigger = 0.f)
{
    auto* Limit = NewObject<USoundConcurrency>(Outer, NAME_None, RF_Transient);
    Limit->Concurrency.MaxCount = Voices;
    Limit->Concurrency.bLimitToOwner = true;
    Limit->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
    Limit->Concurrency.VoiceStealReleaseTime = 0.04f;
    Limit->Concurrency.RetriggerTime = Retrigger;
    return Limit;
}

void TraceCue(const AActor& Source, const USoundBase* Clip, FVector Point)
{
    UE_LOG(LogBHFirstLightSound, Verbose, TEXT("world=%s t=%.3f from=%s clip=%s at=%s"),
        *Source.GetWorld()->GetOutermost()->GetName(), Source.GetWorld()->GetTimeSeconds(),
        *Source.GetName(), *GetNameSafe(Clip), *Point.ToCompactString());
}
}

UBHFirstLightSounds* UBHFirstLightSounds::Find(const AActor& Source)
{
    UWorld* World = Source.GetWorld();
    if (!IsValid(World) || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer ||
        !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return nullptr;
    }

    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (It->ActorHasTag(TEXT("BH_Auto_FirstLight")))
        {
            return It->FindComponentByClass<UBHFirstLightSounds>();
        }
    }
    return nullptr;
}

void UBHFirstLightSounds::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer) { return; }

    GunRange = MakeRange(this, 240.f, 10500.f);
    HandlingRange = MakeRange(this, 140.f, 1600.f);
    ShotsPerWeapon = MakeLimit(this, 5);
    TailsPerWeapon = MakeLimit(this, 2);
    LatchLimit = MakeLimit(this, 2, 0.1f);
}

void UBHFirstLightSounds::Fire(UBHFirstLightSounds* Sounds, AActor& Source, FVector Origin,
    bool bEnclosed, USoundBase* OriginalShot, USoundBase* OriginalTail, bool bMounted)
{
    if (Source.GetNetMode() == NM_DedicatedServer) { return; }

    if (!IsValid(Sounds) || !IsValid(Sounds->GunRange) || Sounds->Shots.IsEmpty() ||
        !IsValid(Sounds->IndoorTail) || !IsValid(Sounds->OutdoorTail) ||
        Sounds->Shots.ContainsByPredicate([](const USoundBase* Clip) { return !IsValid(Clip); }))
    {
        if (IsValid(OriginalShot)) { UGameplayStatics::PlaySoundAtLocation(&Source, OriginalShot, Origin); }
        if (IsValid(OriginalTail)) { UGameplayStatics::PlaySoundAtLocation(&Source, OriginalTail, Origin); }
        return;
    }

    // Presentation only. No extra weapon noise event, server random draw or hit.
    const int32 Count = Sounds->Shots.Num();
    USoundBase* Shot = Sounds->Shots[Sounds->NextShot % Count];
    Sounds->NextShot = (Sounds->NextShot + 1) % Count;
    USoundBase* Tail = bEnclosed ? Sounds->IndoorTail.Get() : Sounds->OutdoorTail.Get();
    const float Pitch = bMounted ? 0.80f : 1.f;
    UGameplayStatics::PlaySoundAtLocation(&Source, Shot, Origin, FRotator::ZeroRotator,
        bMounted ? 0.9f : 0.72f, Pitch, 0.f, Sounds->GunRange, Sounds->ShotsPerWeapon, &Source);
    UGameplayStatics::PlaySoundAtLocation(&Source, Tail, Origin, FRotator::ZeroRotator,
        bEnclosed ? 0.52f : 0.68f, Pitch, 0.f, Sounds->GunRange, Sounds->TailsPerWeapon, &Source);
    TraceCue(Source, Shot, Origin);
    TraceCue(Source, Tail, Origin);
}

bool UBHFirstLightSounds::HasReload() const
{
    return IsValid(HandlingRange) && ReloadSteps.Num() == BHFirstLight::Sound::ReloadCount &&
        !ReloadSteps.ContainsByPredicate([](const USoundBase* Clip) { return !IsValid(Clip); });
}

UAudioComponent* UBHFirstLightSounds::PlayReload(AActor& Rifle, int32 Stage)
{
    if (!HasReload() || !ReloadSteps.IsValidIndex(Stage) || !IsValid(Rifle.GetRootComponent()))
    {
        return nullptr;
    }

    USoundBase* Clip = ReloadSteps[Stage];
    UAudioComponent* Audio = UGameplayStatics::SpawnSoundAttached(Clip, Rifle.GetRootComponent(),
        NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
        true, Stage == 1 ? 1.6f : 1.f, 1.f, 0.f, HandlingRange);
    if (IsValid(Audio)) { TraceCue(Rifle, Clip, Audio->GetComponentLocation()); }
    return Audio;
}

bool UBHFirstLightSounds::PlayEmpty(AActor& Rifle)
{
    if (!IsValid(EmptyClick) || !IsValid(HandlingRange)) { return false; }
    const FVector Origin = Rifle.GetActorLocation();
    UGameplayStatics::PlaySoundAtLocation(&Rifle, EmptyClick, Origin, 0.8f, 1.f, 0.f, HandlingRange);
    TraceCue(Rifle, EmptyClick, Origin);
    return true;
}

void UBHFirstLightSounds::PlayLatch(AActor& Door, FVector Origin, EBHSecurityLatch Cue)
{
    USoundBase* Clip = nullptr;
    switch (Cue)
    {
    case EBHSecurityLatch::Denied: Clip = Denied; break;
    case EBHSecurityLatch::Release: Clip = Release; break;
    case EBHSecurityLatch::Open: Clip = OpenLatch; break;
    case EBHSecurityLatch::Close: Clip = CloseLatch; break;
    }
    if (IsValid(Clip) && IsValid(HandlingRange))
    {
        UGameplayStatics::PlaySoundAtLocation(&Door, Clip, Origin, FRotator::ZeroRotator,
            1.f, 1.f, 0.f, HandlingRange, LatchLimit, &Door);
        TraceCue(Door, Clip, Origin);
    }
}
