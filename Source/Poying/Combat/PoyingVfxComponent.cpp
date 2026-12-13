#include "Combat/PoyingVfxComponent.h"
#include "Combat/PoyingGuandaoFx.h"
#include "UObject/ConstructorHelpers.h"
#include "Characters/PoyingCharacterBase.h"
#include "Combat/PoyingSlashArcActor.h"
#include "Core/PoyingMoveRules.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"

namespace
{
    constexpr const TCHAR* DefaultGuanYuVfxAssetPath = TEXT("/Game/Poying/VFX/Data/DA_VFX_GuanYu_Guandao.DA_VFX_GuanYu_Guandao");
    constexpr const TCHAR* DefaultSlashArcMaterialPath = TEXT("/Game/Poying/VFX/Materials/M_Poying_SlashArc_Master.M_Poying_SlashArc_Master");
    constexpr const TCHAR* DefaultShockwaveMaterialPath = TEXT("/Game/Poying/VFX/Materials/M_Poying_Shockwave_Master.M_Poying_Shockwave_Master");
    constexpr const TCHAR* FallbackEngineMaterialPath = TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial");

    static const FName SocketBladeRootUpper(TEXT("BladeRoot"));
    static const FName SocketBladeTipUpper(TEXT("BladeTip"));
    static const FName SocketBladeRootLower(TEXT("blade_root"));
    static const FName SocketBladeTipLower(TEXT("blade_tip"));

    static const FName TrailParamArcSweepHead(TEXT("ArcSweepHeadParam"));
    static const FName TrailParamArcSweepTail(TEXT("ArcSweepTailParam"));
    static const FName TrailParamDissolve(TEXT("DissolveProgressParam"));
    static const FName TrailParamOpacity(TEXT("OpacityParam"));
    static const FName TrailParamBodyColor(TEXT("BodyColorParam"));
    static const FName TrailParamEdgeColor(TEXT("EdgeColorParam"));
    static const FName TrailParamHighlightColor(TEXT("HighlightColorParam"));
    static const FName TrailParamEmissive(TEXT("EmissiveIntensityParam"));
    static const FName TrailParamEnableBody(TEXT("EnableBodyLayer"));
    static const FName TrailParamEnableEdge(TEXT("EnableEdgeLayer"));
    static const FName TrailParamEnableHighlight(TEXT("EnableHighlightLayer"));
    static const FName TrailParamEnableNoise(TEXT("EnableNoiseLayer"));

    void ResolveAuraPaletteLinear(int32 AuraTier, FLinearColor& OutPrimary, FLinearColor& OutCore)
    {
        if (AuraTier >= 4)
        {
            OutPrimary = FLinearColor(0.75f, 0.36f, 1.0f, 1.f);
            OutCore = FLinearColor(1.0f, 0.88f, 0.32f, 1.f);
        }
        else if (AuraTier == 3)
        {
            OutPrimary = FLinearColor(1.0f, 0.32f, 0.12f, 1.f);
            OutCore = FLinearColor(1.0f, 0.82f, 0.25f, 1.f);
        }
        else
        {
            // Default Guan Yu Green Dragon Azure-Cyan & Gold
            OutPrimary = FLinearColor(0.08f, 0.86f, 0.78f, 1.f);
            OutCore = FLinearColor(1.0f, 0.82f, 0.26f, 1.f);
        }
    }
}

UPoyingVfxComponent::UPoyingVfxComponent()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BrushAsset(
        TEXT("/Game/Poying/VFX/Materials/M_Guandao_Brush.M_Guandao_Brush"));
    GuandaoBrushMaterial = BrushAsset.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CindersAsset(
        TEXT("/Game/Poying/VFX/Materials/M_Guandao_Cinders.M_Guandao_Cinders"));
    GuandaoCindersMaterial = CindersAsset.Object;
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPoyingVfxComponent::BeginPlay()
{
    Super::BeginPlay();

    ResolveVfxAssets();
    InitializeWeaponTrailMesh();

    if (AActor* Owner = GetOwner())
    {
        QualityTier = ResolveOwnerQualityTier();
        CombatComp = Owner->FindComponentByClass<UPoyingCombatComponent>();
        if (CombatComp.IsValid())
        {
            CombatComp->OnHitConfirmed.AddDynamic(this, &UPoyingVfxComponent::HandleHitConfirmed);
            CombatComp->OnCalloutTriggered.AddDynamic(this, &UPoyingVfxComponent::HandleCalloutTriggered);
            CombatComp->OnGuandaoWindup.AddUObject(this, &UPoyingVfxComponent::HandleGuandaoWindup);
            CombatComp->OnGuandaoMusouBeat.AddUObject(this, &UPoyingVfxComponent::HandleGuandaoMusouBeat);
            CombatComp->OnSwingStarted.AddDynamic(this, &UPoyingVfxComponent::HandleSwingStarted);
            CombatComp->OnBladePulseWindowChanged.AddDynamic(this, &UPoyingVfxComponent::HandleBladePulseWindowChanged);
        }
    }
}

void UPoyingVfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CancelAllOwnerVfx();

    if (CombatComp.IsValid())
    {
        CombatComp->OnHitConfirmed.RemoveDynamic(this, &UPoyingVfxComponent::HandleHitConfirmed);
        CombatComp->OnCalloutTriggered.RemoveDynamic(this, &UPoyingVfxComponent::HandleCalloutTriggered);
        CombatComp->OnGuandaoMusouBeat.RemoveAll(this);
        CombatComp->OnGuandaoWindup.RemoveAll(this);
        CombatComp->OnSwingStarted.RemoveDynamic(this, &UPoyingVfxComponent::HandleSwingStarted);
        CombatComp->OnBladePulseWindowChanged.RemoveDynamic(this, &UPoyingVfxComponent::HandleBladePulseWindowChanged);
    }

    if (BladeLight) BladeLight->DestroyComponent();
    if (GuandaoAura) GuandaoAura->DestroyComponent();
    if (RimLight) RimLight->DestroyComponent();
    if (AttackGrade) AttackGrade->DestroyComponent();
    if (WeaponTrailMesh)
    {
        WeaponTrailMesh->DestroyComponent();
        WeaponTrailMesh = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}

void UPoyingVfxComponent::ResolveVfxAssets()
{
    if (!VfxDataAsset)
    {
        VfxDataAsset = LoadObject<UPoyingVfxDataAsset>(nullptr, DefaultGuanYuVfxAssetPath);
    }

    if (VfxDataAsset)
    {
        if (!VfxDataAsset->SlashArcMasterMaterial.IsNull())
        {
            CachedSlashArcMaterial = VfxDataAsset->SlashArcMasterMaterial.LoadSynchronous();
        }
        if (!VfxDataAsset->ShockwaveMasterMaterial.IsNull())
        {
            CachedShockwaveMaterial = VfxDataAsset->ShockwaveMasterMaterial.LoadSynchronous();
        }
    }

    if (!CachedSlashArcMaterial)
    {
        CachedSlashArcMaterial = LoadObject<UMaterialInterface>(nullptr, DefaultSlashArcMaterialPath);
    }
    if (!CachedShockwaveMaterial)
    {
        CachedShockwaveMaterial = LoadObject<UMaterialInterface>(nullptr, DefaultShockwaveMaterialPath);
    }
}

void UPoyingVfxComponent::InitializeWeaponTrailMesh()
{
    AActor* Owner = GetOwner();
    if (!Owner || WeaponTrailMesh)
    {
        return;
    }

    WeaponTrailMesh = NewObject<UProceduralMeshComponent>(Owner, TEXT("PoyingWeaponTrailMesh"));
    if (!WeaponTrailMesh)
    {
        return;
    }

    // Use absolute world transform so sampled world blade root/tip coordinates render without double-transforming
    WeaponTrailMesh->SetUsingAbsoluteLocation(true);
    WeaponTrailMesh->SetUsingAbsoluteRotation(true);
    WeaponTrailMesh->SetUsingAbsoluteScale(true);
    WeaponTrailMesh->SetWorldTransform(FTransform::Identity);
    WeaponTrailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WeaponTrailMesh->SetGenerateOverlapEvents(false);
    WeaponTrailMesh->SetCastShadow(false);
    WeaponTrailMesh->bCastDynamicShadow = false;
    WeaponTrailMesh->bReceivesDecals = false;
    WeaponTrailMesh->bUseAsyncCooking = false;
    WeaponTrailMesh->SetVisibility(false);

    if (USceneComponent* RootComp = Owner->GetRootComponent())
    {
        WeaponTrailMesh->SetupAttachment(RootComp);
    }
    WeaponTrailMesh->RegisterComponent();

    UMaterialInterface* BaseMat = CachedSlashArcMaterial.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, FallbackEngineMaterialPath);
    }
    if (BaseMat)
    {
        WeaponTrailMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        if (WeaponTrailMID)
        {
            WeaponTrailMesh->SetMaterial(0, WeaponTrailMID);
        }
    }
}

UPrimitiveComponent* UPoyingVfxComponent::ResolveWeaponMeshComponent()
{
    if (CachedWeaponMesh.IsValid())
    {
        return CachedWeaponMesh.Get();
    }

    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return nullptr;
    }

    TArray<UStaticMeshComponent*> StaticMeshes;
    Owner->GetComponents<UStaticMeshComponent>(StaticMeshes);
    for (UStaticMeshComponent* StaticComp : StaticMeshes)
    {
        if (StaticComp && StaticComp->GetName().Contains(TEXT("PrimaryWeaponMesh")))
        {
            CachedWeaponMesh = StaticComp;
            return StaticComp;
        }
    }

    if (const ACharacter* CharOwner = Cast<ACharacter>(Owner))
    {
        if (USkeletalMeshComponent* SkelMesh = CharOwner->GetMesh())
        {
            CachedWeaponMesh = SkelMesh;
            return SkelMesh;
        }
    }

    return nullptr;
}

bool UPoyingVfxComponent::SampleWeaponBladeSockets(FVector& OutRoot, FVector& OutTip)
{
    UPrimitiveComponent* WeaponMesh = ResolveWeaponMeshComponent();
    if (!WeaponMesh)
    {
        return false;
    }

    bool bFoundRoot = false;
    bool bFoundTip = false;

    if (WeaponMesh->DoesSocketExist(SocketBladeRootUpper))
    {
        OutRoot = WeaponMesh->GetSocketLocation(SocketBladeRootUpper);
        bFoundRoot = true;
    }
    else if (WeaponMesh->DoesSocketExist(SocketBladeRootLower))
    {
        OutRoot = WeaponMesh->GetSocketLocation(SocketBladeRootLower);
        bFoundRoot = true;
    }

    if (WeaponMesh->DoesSocketExist(SocketBladeTipUpper))
    {
        OutTip = WeaponMesh->GetSocketLocation(SocketBladeTipUpper);
        bFoundTip = true;
    }
    else if (WeaponMesh->DoesSocketExist(SocketBladeTipLower))
    {
        OutTip = WeaponMesh->GetSocketLocation(SocketBladeTipLower);
        bFoundTip = true;
    }

    if (!bFoundRoot || !bFoundTip)
    {
        // Clean geometric fallback along the weapon mesh's longest local axis
        const FTransform MeshTransform = WeaponMesh->GetComponentTransform();
        const FBoxSphereBounds LocalBounds = WeaponMesh->CalcLocalBounds();
        const FVector Extent = LocalBounds.BoxExtent;

        FVector LocalAxis = FVector::UpVector;
        float HalfLen = FMath::Max(Extent.Z, 70.f);
        if (Extent.X >= Extent.Y && Extent.X >= Extent.Z)
        {
            LocalAxis = FVector::ForwardVector;
            HalfLen = FMath::Max(Extent.X, 70.f);
        }
        else if (Extent.Y >= Extent.X && Extent.Y >= Extent.Z)
        {
            LocalAxis = FVector::RightVector;
            HalfLen = FMath::Max(Extent.Y, 70.f);
        }

        const FVector CenterLocal = LocalBounds.Origin;
        if (!bFoundRoot)
        {
            OutRoot = MeshTransform.TransformPosition(CenterLocal + LocalAxis * (HalfLen * 0.15f));
        }
        if (!bFoundTip)
        {
            OutTip = MeshTransform.TransformPosition(CenterLocal + LocalAxis * (HalfLen * 1.05f));
        }
    }

    return true;
}

void UPoyingVfxComponent::PushTrailSample(const FVector& RootPos, const FVector& TipPos)
{
    TrailRingBuffer[TrailHeadIndex].RootPos = RootPos;
    TrailRingBuffer[TrailHeadIndex].TipPos = TipPos;
    TrailHeadIndex = (TrailHeadIndex + 1) % MaxTrailSamples;
    TrailSampleCount = FMath::Min(TrailSampleCount + 1, MaxTrailSamples);
}

void UPoyingVfxComponent::RebuildWeaponTrailMesh()
{
    if (!WeaponTrailMesh || TrailSampleCount < 2)
    {
        return;
    }

    const int32 Count = TrailSampleCount;
    const int32 OldestIndex = (TrailHeadIndex - Count + MaxTrailSamples) % MaxTrailSamples;

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(Count * 2);
    Normals.Reserve(Count * 2);
    UVs.Reserve(Count * 2);
    VertexColors.Reserve(Count * 2);
    Tangents.Reserve(Count * 2);
    Triangles.Reserve((Count - 1) * 6);

    for (int32 i = 0; i < Count; ++i)
    {
        const int32 RingIdx = (OldestIndex + i) % MaxTrailSamples;
        const FWeaponTrailSample& Sample = TrailRingBuffer[RingIdx];
        const float U = static_cast<float>(i) / static_cast<float>(Count - 1);

        FVector SweepDir = FVector::ForwardVector;
        if (i + 1 < Count)
        {
            const int32 NextIdx = (OldestIndex + i + 1) % MaxTrailSamples;
            SweepDir = (TrailRingBuffer[NextIdx].TipPos - Sample.TipPos).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::ForwardVector);
        }
        else if (i > 0)
        {
            const int32 PrevIdx = (OldestIndex + i - 1) % MaxTrailSamples;
            SweepDir = (Sample.TipPos - TrailRingBuffer[PrevIdx].TipPos).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::ForwardVector);
        }

        const FVector BladeDir = (Sample.TipPos - Sample.RootPos).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);
        const FVector RibbonNormal = FVector::CrossProduct(SweepDir, BladeDir).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);
        const FProcMeshTangent ProcTan(SweepDir, false);

        Vertices.Add(Sample.RootPos);
        Vertices.Add(Sample.TipPos);

        Normals.Add(RibbonNormal);
        Normals.Add(RibbonNormal);

        UVs.Add(FVector2D(U, 0.f));
        UVs.Add(FVector2D(U, 1.f));

        const float AlphaU = FMath::Pow(U, 0.7f) * TrailFadeAlpha;
        VertexColors.Add(FLinearColor(ActiveTrailSpec.BodyColor.R, ActiveTrailSpec.BodyColor.G, ActiveTrailSpec.BodyColor.B, AlphaU * 0.45f));
        VertexColors.Add(FLinearColor(ActiveTrailSpec.EdgeColor.R, ActiveTrailSpec.EdgeColor.G, ActiveTrailSpec.EdgeColor.B, AlphaU));

        Tangents.Add(ProcTan);
        Tangents.Add(ProcTan);

        if (i + 1 < Count)
        {
            const int32 Base0 = i * 2;
            const int32 Base1 = (i + 1) * 2;

            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 0);
            Triangles.Add(Base1 + 1);

            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 1);
            Triangles.Add(Base0 + 1);
        }
    }

    WeaponTrailMesh->ClearAllMeshSections();
    WeaponTrailMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
    WeaponTrailMesh->SetVisibility(true);
}

void UPoyingVfxComponent::ClearWeaponTrailImmediate()
{
    bWeaponTrailActive = false;
    bWeaponTrailFadingOut = false;
    TrailActiveRemainingSec = 0.f;
    TrailFadeAlpha = 0.f;
    TrailHeadIndex = 0;
    TrailSampleCount = 0;

    if (WeaponTrailMesh)
    {
        WeaponTrailMesh->ClearAllMeshSections();
        WeaponTrailMesh->SetVisibility(false);
    }

    SetComponentTickEnabled(false);
}

void UPoyingVfxComponent::UpdateTrailMaterialParams(float OpacityAlpha)
{
    if (!WeaponTrailMID)
    {
        return;
    }

    const float Emissive = (DebugOverrides.bOverrideEnabled && DebugOverrides.EmissiveOverride > KINDA_SMALL_NUMBER)
        ? DebugOverrides.EmissiveOverride
        : ActiveTrailSpec.EmissiveIntensity * 0.85f;

    WeaponTrailMID->SetVectorParameterValue(TrailParamBodyColor, ActiveTrailSpec.BodyColor);
    WeaponTrailMID->SetVectorParameterValue(TrailParamEdgeColor, ActiveTrailSpec.EdgeColor);
    WeaponTrailMID->SetVectorParameterValue(TrailParamHighlightColor, ActiveTrailSpec.HighlightColor);
    WeaponTrailMID->SetScalarParameterValue(TrailParamEmissive, Emissive);
    WeaponTrailMID->SetScalarParameterValue(TrailParamArcSweepHead, 1.15f);
    WeaponTrailMID->SetScalarParameterValue(TrailParamArcSweepTail, 0.0f);
    WeaponTrailMID->SetScalarParameterValue(TrailParamDissolve, 1.f - FMath::Clamp(OpacityAlpha, 0.f, 1.f));
    WeaponTrailMID->SetScalarParameterValue(TrailParamOpacity, FMath::Clamp(OpacityAlpha, 0.f, 1.f));

    const bool bUseLayerToggles = DebugOverrides.bOverrideEnabled;
    WeaponTrailMID->SetScalarParameterValue(TrailParamEnableBody, (!bUseLayerToggles || DebugOverrides.bShowBodyLayer) ? 1.f : 0.f);
    WeaponTrailMID->SetScalarParameterValue(TrailParamEnableEdge, (!bUseLayerToggles || DebugOverrides.bShowEdgeLayer) ? 1.f : 0.f);
    WeaponTrailMID->SetScalarParameterValue(TrailParamEnableHighlight, (!bUseLayerToggles || DebugOverrides.bShowHighlightLayer) ? 1.f : 0.f);
    WeaponTrailMID->SetScalarParameterValue(TrailParamEnableNoise, (!bUseLayerToggles || DebugOverrides.bShowNoiseLayer) ? 1.f : 0.f);
}

void UPoyingVfxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (const APoyingCharacterBase* CharOwner = Cast<APoyingCharacterBase>(GetOwner()))
    {
        if (!CharOwner->IsAlive())
        {
            CancelAllOwnerVfx();
            return;
        }
    }

    if (Brush)
    {
        FVector Root, Tip;
        if (!CombatComp.IsValid() || !WeaponTrailMesh || !SampleWeaponBladeSockets(Root,Tip) ||
            !Brush->Draw(*WeaponTrailMesh, *CombatComp, DeltaTime, Root, Tip, GetOwnerFeetLocation(), GetOwner()->GetActorForwardVector()))
        {
            EndBrush();
        }
        else
        {
            UpdateBrushLighting();
        }
        return;
    }

    if (!bWeaponTrailActive && !bWeaponTrailFadingOut)
    {
        SetComponentTickEnabled(false);
        return;
    }

    if (bWeaponTrailActive)
    {
        FVector CurRoot = FVector::ZeroVector;
        FVector CurTip = FVector::ZeroVector;
        if (SampleWeaponBladeSockets(CurRoot, CurTip))
        {
            PushTrailSample(CurRoot, CurTip);
        }

        TrailFadeAlpha = FMath::Min(TrailFadeAlpha + DeltaTime * 10.f, 1.f);
        if (GuandaoMusouBeat != INDEX_NONE)
        {
            // Read the same clock as the animation even during hit stop and speed buffs.
            const bool bActive = CombatComp.IsValid() && CombatComp->IsTimedGuandaoMusou();
            const float Elapsed = bActive ? CombatComp->GetMoveElapsedSeconds() : 0.f;
            TrailActiveRemainingSec = bActive ? camp::warlordMusouBeats[GuandaoMusouBeat + 2].time - Elapsed : 0.f;
            if (GuandaoMusouBeat == camp::musouPhaseCount(camp::HeroStyle::Guandao) - 1
                && Elapsed >= camp::warlordMusouImpactTime && !bMusouBurstPlayed)
            {
                bMusouBurstPlayed = true;
                SpawnMoveSlashArc(EPoyingMoveType::Musou);
            }
        }
        else
        {
            TrailActiveRemainingSec -= DeltaTime;
        }
        if (TrailActiveRemainingSec <= 0.f)
        {
            StopWeaponTrail();
        }
    }
    else if (bWeaponTrailFadingOut)
    {
        TrailFadeAlpha -= DeltaTime * 6.5f;
        if (TrailFadeAlpha <= 0.f)
        {
            ClearWeaponTrailImmediate();
            return;
        }
    }

    UpdateTrailMaterialParams(TrailFadeAlpha);
    RebuildWeaponTrailMesh();
}

void UPoyingVfxComponent::StartWeaponTrail(EPoyingMoveType MoveType)
{
    EndBrush();
    GuandaoMusouBeat = INDEX_NONE;
    ActiveTrailSpec = ResolveMoveSpec(MoveType);
    TrailHeadIndex = 0;
    TrailSampleCount = 0;
    bWeaponTrailActive = true;
    bWeaponTrailFadingOut = false;
    TrailFadeAlpha = 0.85f;
    TrailActiveRemainingSec = FMath::Max(ActiveTrailSpec.LifetimeSec * 0.95f, 0.16f);

    FVector InitialRoot = FVector::ZeroVector;
    FVector InitialTip = FVector::ZeroVector;
    if (SampleWeaponBladeSockets(InitialRoot, InitialTip))
    {
        PushTrailSample(InitialRoot, InitialTip);
    }

    UpdateTrailMaterialParams(TrailFadeAlpha);
    SetComponentTickEnabled(true);
}

void UPoyingVfxComponent::StopWeaponTrail()
{
    if (!bWeaponTrailActive && !bWeaponTrailFadingOut)
    {
        return;
    }

    bWeaponTrailActive = false;
    bWeaponTrailFadingOut = true;
    SetComponentTickEnabled(true);
}

void UPoyingVfxComponent::SpawnMoveSlashArc(EPoyingMoveType MoveType)
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return;
    }

    UPoyingVfxPoolSubsystem* PoolSubsystem = World->GetSubsystem<UPoyingVfxPoolSubsystem>();
    if (!PoolSubsystem)
    {
        return;
    }

    const bool bMusouBurst = MoveType == EPoyingMoveType::Musou && CombatComp.IsValid() && CombatComp->IsTimedGuandaoMusou();
    FPoyingSlashArcSpec Spec = ResolveMoveSpec(MoveType);
    if (bMusouBurst)
    {
        Spec.WidthCm *= .46f;
        Spec.EmissiveIntensity *= .60f;
        Spec.LifetimeSec = .28f;
    }
    const FVector Forward = Owner->GetActorForwardVector();
    const FVector Up = Owner->GetActorUpVector();

    // Anchor curved 3D crescent at chest/waist blade sweep plane
    const FVector ArcOrigin = Owner->GetActorLocation() + Forward * 26.f + Up * 38.f;
    const FTransform SpawnTransform(Owner->GetActorQuat(), ArcOrigin, FVector::OneVector);

    PoolSubsystem->SpawnPooledSlashArc(
        Owner,
        SpawnTransform,
        Spec,
        DebugOverrides,
        CachedSlashArcMaterial.Get(),
        QualityTier);

    const FVector FeetLoc = GetOwnerFeetLocation();

    if (Spec.bSpawnShockwave)
    {
        if (ShockwaveFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShockwaveFX.Get(), FeetLoc, FRotator::ZeroRotator);
        }

        PoolSubsystem->SpawnPooledShockwave(
            Owner,
            FeetLoc,
            Spec.ShockwaveRadiusCm,
            FMath::Max(Spec.LifetimeSec * 1.15f, 0.28f),
            Spec.BodyColor,
            Spec.EmissiveIntensity,
            CachedShockwaveMaterial.Get(),
            QualityTier);
    }

    const bool bTriggerGroundCrack =
        (MoveType == EPoyingMoveType::Sweep) ||
        (MoveType == EPoyingMoveType::C6_Finisher) ||
        (MoveType == EPoyingMoveType::AirSlam);

    if (Spec.bSpawnGroundImpact || bTriggerGroundCrack)
    {
        const FVector SlamPoint = FeetLoc + Forward * 135.f;

        if (bTriggerGroundCrack)
        {
            const float CrackRadiusCm = (MoveType == EPoyingMoveType::C6_Finisher)
                ? FMath::Max(Spec.ShockwaveRadiusCm * 0.85f, 280.f)
                : FMath::Max(Spec.ShockwaveRadiusCm * 0.78f, 235.f);

            PoolSubsystem->SpawnPooledGroundImpact(
                Owner,
                SlamPoint,
                Forward,
                CrackRadiusCm,
                0.55f,
                CachedSlashArcMaterial.Get(),
                QualityTier);
        }

        PoolSubsystem->SpawnPooledShockwave(
            Owner,
            SlamPoint,
            Spec.ShockwaveRadiusCm * 0.72f,
            0.26f,
            Spec.EdgeColor,
            Spec.EmissiveIntensity * 1.15f,
            CachedShockwaveMaterial.Get(),
            QualityTier);

        PoolSubsystem->SpawnPooledHitSpark(
            Owner,
            SlamPoint + FVector(0.f, 0.f, 18.f),
            FVector::UpVector,
            Forward,
            Spec.EdgeColor,
            Spec.HighlightColor,
            1.25f,
            CachedSlashArcMaterial.Get(),
            QualityTier);
    }

    if (MoveType == EPoyingMoveType::Musou)
    {
        FPoyingVfxDebugOverrides Spiral = DebugOverrides;
        if (bMusouBurst && !Spiral.bOverrideEnabled)
        {
            // Keep the silhouette visible through the low landing.
            Spiral.bOverrideEnabled = true;
            Spiral.WidthOverrideCm = 12.f;
            Spiral.EmissiveOverride = 1.65f;
        }
        PoolSubsystem->SpawnPooledDragonSpiral(
            Owner,
            150.f,
            bMusouBurst ? .46f : .78f,
            Spiral,
            CachedSlashArcMaterial.Get(),
            QualityTier);
    }

    if (Spec.bSpawnTrailDust)
    {
        // Subtle low-emissive ground sweep ring to anchor wide 300/360 whirlwind moves
        const FLinearColor DustCyan(0.28f, 0.72f, 0.68f, 0.75f);
        PoolSubsystem->SpawnPooledShockwave(
            Owner,
            FeetLoc,
            Spec.RadiusCm * 0.92f,
            0.30f,
            DustCyan,
            1.6f,
            CachedShockwaveMaterial.Get(),
            QualityTier);
    }
}

void UPoyingVfxComponent::PreviewMoveVfx(EPoyingMoveType MoveType)
{
    StartWeaponTrail(MoveType);
    SpawnMoveSlashArc(MoveType);
}

void UPoyingVfxComponent::CancelAllOwnerVfx()
{
    UpdateGuandaoAura(0);
    EndBrush();
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PendingVfxTimerHandle);

        if (UPoyingVfxPoolSubsystem* PoolSubsystem = World->GetSubsystem<UPoyingVfxPoolSubsystem>())
        {
            PoolSubsystem->CancelActiveVfxForOwner(GetOwner());
        }
    }

    ClearWeaponTrailImmediate();
}

void UPoyingVfxComponent::SetDebugOverrides(const FPoyingVfxDebugOverrides& NewOverrides)
{
    DebugOverrides = NewOverrides;
    if (bWeaponTrailActive || bWeaponTrailFadingOut)
    {
        UpdateTrailMaterialParams(TrailFadeAlpha);
    }
}

FPoyingSlashArcSpec UPoyingVfxComponent::ResolveMoveSpec(EPoyingMoveType MoveType) const
{
    if (VfxDataAsset)
    {
        return VfxDataAsset->GetSpecForMove(MoveType);
    }
    return UPoyingVfxDataAsset::GetDefaultGuanYuSpecForMove(MoveType);
}

bool UPoyingVfxComponent::UpdateGuandaoAura(int32 Tier)
{
    if (Tier < 2 || !GuandaoBrushMaterial || DebugOverrides.bOverrideEnabled)
    {
        if (GuandaoAura && GuandaoAura->IsVisible()) GuandaoAura->SetVisibility(false);
        return false;
    }
    if (!GuandaoAura)
    {
        GuandaoAura = NewObject<UProceduralMeshComponent>(GetOwner());
        GuandaoAura->SetupAttachment(GetOwner()->GetRootComponent());
        GuandaoAura->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GuandaoAura->SetGenerateOverlapEvents(false);
        GuandaoAura->SetCastShadow(false);
        GuandaoAura->SetMaterial(0, GuandaoBrushMaterial);
        GuandaoAura->RegisterComponent();
    }
    if (Tier != AuraLevel)
    {
        AuraLevel = Tier;
        FPoyingGuandaoFx::BuildAura(*GuandaoAura, Tier);
    }
    GuandaoAura->SetVisibility(true);
    GuandaoAura->SetWorldLocationAndRotation(GetOwnerFeetLocation(), FRotator(0,GetWorld()->GetTimeSeconds()*141.,0));
    return true;
}

void UPoyingVfxComponent::UpdateBrushLighting()
{
    AActor* Owner = GetOwner();
    const APawn* Pawn = Cast<APawn>(Owner);
    if (!Owner || !Pawn || !Pawn->IsLocallyControlled())
    {
        return;
    }
    if (!AttackGrade)
    {
        // An independent blend leaves map and player-camera settings intact.
        AttackGrade = NewObject<UPostProcessComponent>(Owner);
        AttackGrade->bUnbound = true;
        AttackGrade->Priority = 35.f;
        AttackGrade->BlendWeight = 0.f;
        FPostProcessSettings& S = AttackGrade->Settings;
        S.bOverride_SceneColorTint = true;
        S.SceneColorTint = FLinearColor(.123f,.084f,.125f);
        S.bOverride_ColorContrast = true;
        S.ColorContrast = FVector4(1,1,1,1.08);
        S.bOverride_BloomIntensity = true;
        S.BloomIntensity = 1.42f;
        S.bOverride_BloomThreshold = true;
        S.BloomThreshold = .77f;
        S.bOverride_VignetteIntensity = true;
        S.VignetteIntensity = .71f;
        AttackGrade->RegisterComponent();
        auto MakeLight = [Owner](float Radius)
        {
            UPointLightComponent* Light = NewObject<UPointLightComponent>(Owner);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);
            Light->SetUseInverseSquaredFalloff(false);
            Light->SetLightFalloffExponent(2.f);
            Light->SetAttenuationRadius(Radius);
            Light->SetVisibility(false);
            Light->RegisterComponent();
            return Light;
        };
        BladeLight = MakeLight(445);
        RimLight = MakeLight(700);
    }
    const float Flash = Brush->Flash;
    AttackGrade->BlendWeight = FMath::Clamp(Brush->Shade - .29f*Flash,0.f,1.f);
    BladeLight->SetWorldLocation(Brush->LightPosition);
    BladeLight->SetLightColor(FLinearColor(1,.008f+.18f*Flash,.004f+.08f*Flash));
    BladeLight->SetIntensity(34.f*Brush->Glow + 116.f*Flash);
    BladeLight->SetVisibility(Brush->Glow + Flash > .015f);
    RimLight->SetWorldLocation(Brush->RimPosition);
    RimLight->SetLightColor(FLinearColor(1,.095f+.21f*Flash,.046f+.145f*Flash));
    RimLight->SetIntensity(14.f*Brush->Glow+67.f*Flash);
    RimLight->SetVisibility(Brush->Glow + Flash > .015f);
}

bool UPoyingVfxComponent::BeginBrush()
{
    if (!GuandaoBrushMaterial || !WeaponTrailMesh || DebugOverrides.bOverrideEnabled)
    {
        return false;
    }
    if (!Brush)
    {
        ClearWeaponTrailImmediate();
        Brush = MakeShared<FPoyingGuandaoFx>();
        WeaponTrailMesh->SetMaterial(0, GuandaoBrushMaterial);
        WeaponTrailMesh->SetMaterial(1, GuandaoCindersMaterial);
    }
    SetComponentTickEnabled(true);
    return true;
}

void UPoyingVfxComponent::EndBrush()
{
    if (AttackGrade) AttackGrade->BlendWeight = 0.f;
    if (BladeLight) BladeLight->SetVisibility(false);
    if (RimLight) RimLight->SetVisibility(false);
    if (Brush)
    {
        Brush.Reset();
        ClearWeaponTrailImmediate();
        if (WeaponTrailMesh)
        {
            WeaponTrailMesh->SetMaterial(0, WeaponTrailMID);
        }
    }
}

void UPoyingVfxComponent::HandleGuandaoWindup(EPoyingMoveType Move)
{
    if (BeginBrush())
    {
        Brush->Windup(Move);
    }
}

void UPoyingVfxComponent::HandleGuandaoMusouBeat(int32 Phase)
{
    if (BeginBrush())
    {
        Brush->Release(EPoyingMoveType::Musou, Phase);
        return;
    }
    // Start a fresh ribbon at each change of direction. Reserve the spiral for the pivot.
    StartWeaponTrail(EPoyingMoveType::Musou);
    GuandaoMusouBeat = Phase;
    bMusouBurstPlayed = false;
}

void UPoyingVfxComponent::HandleSwingStarted(EPoyingMoveType MoveType)
{
    if (MoveType == EPoyingMoveType::Dodge || MoveType == EPoyingMoveType::Idle || MoveType == EPoyingMoveType::Guard)
    {
        CancelAllOwnerVfx();
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    World->GetTimerManager().ClearTimer(PendingVfxTimerHandle);

    if (MoveType == EPoyingMoveType::Musou && CombatComp.IsValid() && CombatComp->IsTimedGuandaoMusou())
    {
        return; // Driven by HandleGuandaoMusouBeat. The roar still plays once at startup.
    }

    const bool bIsNormalLightAttack =
        (MoveType == EPoyingMoveType::Light) ||
        (MoveType == EPoyingMoveType::Return) ||
        (MoveType == EPoyingMoveType::Chop) ||
        (MoveType == EPoyingMoveType::Light4) ||
        (MoveType == EPoyingMoveType::Light5);

    // Release is already synchronized to the combat clock for these clips.
    if (CombatComp.IsValid() && MoveType == CombatComp->GetCurrentMove() && CombatComp->IsTimedGuandaoAttack())
    {
        if (BeginBrush())
        {
            Brush->Release(MoveType);
            return;
        }
        StartWeaponTrail(MoveType);
        if (!bIsNormalLightAttack)
        {
            SpawnMoveSlashArc(MoveType);
        }
        return;
    }

    TWeakObjectPtr<UPoyingVfxComponent> WeakThis(this);

    if (bIsNormalLightAttack)
    {
        // Light attacks use ONLY the real socket-to-socket blade trail (no floating flat SlashArc plane),
        // delayed past wind-up so the trail ignites as the halberd whips forward.
        World->GetTimerManager().SetTimer(
            PendingVfxTimerHandle,
            FTimerDelegate::CreateLambda([WeakThis, MoveType]()
            {
                if (!WeakThis.IsValid())
                {
                    return;
                }
                if (const APoyingCharacterBase* CharOwner = Cast<APoyingCharacterBase>(WeakThis->GetOwner()))
                {
                    if (!CharOwner->IsAlive())
                    {
                        return;
                    }
                }
                WeakThis->StartWeaponTrail(MoveType);
            }),
            0.10f,
            false);
        return;
    }

    // Heavy / Charge / Finisher / Musou attacks: ignite blade trail and erupt SlashArc/shockwave/ground-impact
    // at the blade swing apex (0.13s wind-up delay) instead of frame 0.
    World->GetTimerManager().SetTimer(
        PendingVfxTimerHandle,
        FTimerDelegate::CreateLambda([WeakThis, MoveType]()
        {
            if (!WeakThis.IsValid())
            {
                return;
            }
            if (const APoyingCharacterBase* CharOwner = Cast<APoyingCharacterBase>(WeakThis->GetOwner()))
            {
                if (!CharOwner->IsAlive())
                {
                    return;
                }
            }
            WeakThis->StartWeaponTrail(MoveType);
            WeakThis->SpawnMoveSlashArc(MoveType);
        }),
        0.13f,
        false);
}

void UPoyingVfxComponent::HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked)
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return;
    }

    FVector ImpactLoc = FVector::ZeroVector;
    FVector ImpactNormal = -Owner->GetActorForwardVector();
    if (Target)
    {
        ImpactLoc = Target->GetActorLocation() + FVector(0.f, 0.f, 32.f);
        ImpactNormal = (Owner->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);
    }
    else
    {
        ImpactLoc = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 110.f + FVector(0.f, 0.f, 32.f);
    }

    LastImpactLocation = ImpactLoc;
    LastImpactTimeSeconds = World->GetTimeSeconds();

    if (Brush && CombatComp.IsValid() && (CombatComp->IsTimedGuandaoAttack() || CombatComp->IsTimedGuandaoMusou()))
    {
        Brush->Impact(ImpactLoc - FVector::UpVector*15, -ImpactNormal, bBlocked);
        return;
    }

    if (bBlocked && ShieldSparkFX)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShieldSparkFX.Get(), ImpactLoc, FRotator::ZeroRotator);
    }
    else if (!bBlocked && HitSparkFX)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, HitSparkFX.Get(), ImpactLoc, FRotator::ZeroRotator);
    }

    UPoyingVfxPoolSubsystem* PoolSubsystem = World->GetSubsystem<UPoyingVfxPoolSubsystem>();
    if (!PoolSubsystem)
    {
        return;
    }

    const FVector SwingDir = Owner->GetActorRightVector();

    if (bBlocked)
    {
        const FLinearColor GuardCyan(0.25f, 0.92f, 1.0f, 1.f);
        const FLinearColor IceWhite(0.92f, 0.98f, 1.0f, 1.f);
        PoolSubsystem->SpawnPooledHitSpark(
            Owner,
            ImpactLoc,
            ImpactNormal,
            SwingDir,
            GuardCyan,
            IceWhite,
            0.95f,
            CachedSlashArcMaterial.Get(),
            QualityTier);
        return;
    }

    const int32 AuraTier = CombatComp.IsValid() ? CombatComp->GetCurrentAuraTier() : 0;
    FLinearColor PrimaryColor;
    FLinearColor CoreColor;
    ResolveAuraPaletteLinear(AuraTier, PrimaryColor, CoreColor);

    const float ScaleMult = (Damage >= 2 || AuraTier >= 3) ? 1.25f : 1.0f;
    PoolSubsystem->SpawnPooledHitSpark(
        Owner,
        ImpactLoc,
        ImpactNormal,
        SwingDir,
        PrimaryColor,
        CoreColor,
        ScaleMult,
        CachedSlashArcMaterial.Get(),
        QualityTier);
}

void UPoyingVfxComponent::HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration)
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return;
    }

    UPoyingVfxPoolSubsystem* PoolSubsystem = World->GetSubsystem<UPoyingVfxPoolSubsystem>();

    if (Brush && (Callout == EPoyingCalloutType::GuardBreak || Callout == EPoyingCalloutType::Explosion))
    {
        const bool bRecent = World->GetTimeSeconds() - LastImpactTimeSeconds < .25;
        Brush->Accent(bRecent ? LastImpactLocation : Owner->GetActorLocation() + Owner->GetActorForwardVector()*140,
            Callout == EPoyingCalloutType::Explosion);
        return;
    }

    switch (Callout)
    {
    case EPoyingCalloutType::GuardBreak:
    case EPoyingCalloutType::Parry:
    {
        const FVector Center = GetOwnerFeetLocation() + FVector(0.f, 0.f, 18.f);
        if (ShockwaveFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShockwaveFX.Get(), Center, FRotator::ZeroRotator);
        }
        if (PoolSubsystem)
        {
            const FLinearColor BrightGold(1.0f, 0.86f, 0.30f, 1.f);
            PoolSubsystem->SpawnPooledShockwave(
                Owner,
                Center,
                260.f,
                0.26f,
                BrightGold,
                4.2f,
                CachedShockwaveMaterial.Get(),
                QualityTier);

            PoolSubsystem->SpawnPooledHitSpark(
                Owner,
                Center + FVector(0.f, 0.f, 28.f),
                FVector::UpVector,
                Owner->GetActorForwardVector(),
                BrightGold,
                FLinearColor::White,
                1.3f,
                CachedSlashArcMaterial.Get(),
                QualityTier);
        }
        break;
    }

    case EPoyingCalloutType::Explosion:
    {
        const bool bHasRecentImpact = (World->GetTimeSeconds() - LastImpactTimeSeconds) <= 0.35;
        const FVector BlastCenter = bHasRecentImpact
            ? LastImpactLocation
            : (Owner->GetActorLocation() + Owner->GetActorForwardVector() * 140.f);

        if (ExplosionFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ExplosionFX.Get(), BlastCenter, FRotator::ZeroRotator);
        }
        if (PoolSubsystem)
        {
            const FLinearColor CrimsonFlame(0.95f, 0.28f, 0.14f, 1.f);
            const FLinearColor MoltenGold(1.0f, 0.84f, 0.32f, 1.f);
            PoolSubsystem->SpawnPooledShockwave(
                Owner,
                BlastCenter - FVector(0.f, 0.f, 24.f),
                310.f,
                0.32f,
                CrimsonFlame,
                4.8f,
                CachedShockwaveMaterial.Get(),
                QualityTier);

            PoolSubsystem->SpawnPooledHitSpark(
                Owner,
                BlastCenter,
                FVector::UpVector,
                Owner->GetActorForwardVector(),
                CrimsonFlame,
                MoltenGold,
                1.55f,
                CachedSlashArcMaterial.Get(),
                QualityTier);
        }
        break;
    }

    default:
        break;
    }
}

void UPoyingVfxComponent::HandleBladePulseWindowChanged(bool bWindowOpen)
{
    if (!bWindowOpen)
    {
        return;
    }

    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return;
    }

    UPoyingVfxPoolSubsystem* PoolSubsystem = World->GetSubsystem<UPoyingVfxPoolSubsystem>();
    if (!PoolSubsystem)
    {
        return;
    }

    FVector GlintOrigin = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 85.f + Owner->GetActorUpVector() * 45.f;
    FVector RootPos = FVector::ZeroVector;
    FVector TipPos = FVector::ZeroVector;
    if (SampleWeaponBladeSockets(RootPos, TipPos))
    {
        GlintOrigin = TipPos;
    }

    if (Brush)
    {
        Brush->Accent(GlintOrigin, false);
        return;
    }
    const FLinearColor GoldenGlint(1.0f, 0.86f, 0.32f, 1.f);
    PoolSubsystem->SpawnPooledHitSpark(
        Owner,
        GlintOrigin,
        Owner->GetActorUpVector(),
        Owner->GetActorRightVector(),
        GoldenGlint,
        FLinearColor::White,
        0.9f,
        CachedSlashArcMaterial.Get(),
        QualityTier);
}

FVector UPoyingVfxComponent::GetOwnerFeetLocation() const
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return FVector::ZeroVector;
    }

    float HalfHeight = 88.f;
    if (const ACharacter* CharOwner = Cast<ACharacter>(Owner))
    {
        if (const UCapsuleComponent* Capsule = CharOwner->GetCapsuleComponent())
        {
            HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        }
    }

    return Owner->GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 4.f);
}

EPoyingVfxQualityTier UPoyingVfxComponent::ResolveOwnerQualityTier() const
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return EPoyingVfxQualityTier::RegularSoldier;
    }

    if (const APawn* PawnOwner = Cast<APawn>(Owner))
    {
        if (PawnOwner->IsPlayerControlled())
        {
            return EPoyingVfxQualityTier::Hero;
        }
    }

    if (Owner->GetClass()->GetName().Contains(TEXT("Hero")))
    {
        return EPoyingVfxQualityTier::Hero;
    }

    if (Owner->GetClass()->GetName().Contains(TEXT("Boss")) || Owner->GetName().Contains(TEXT("Boss")))
    {
        return EPoyingVfxQualityTier::EliteBoss;
    }

    return EPoyingVfxQualityTier::RegularSoldier;
}
