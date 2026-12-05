#include "CampGameMode.h"
#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/Canvas.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ACampGameMode::ACampGameMode()
{
    DefaultPawnClass = ACampPawn::StaticClass();
    HUDClass = ACampHUD::StaticClass();
}

ACampPawn::ACampPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Arena"));
    Terrain = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TrainingGround"));
    Fighters = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Warriors"));
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    Terrain->SetupAttachment(RootComponent);
    Fighters->SetupAttachment(RootComponent);
    Fighters->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Terrain->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Terrain->SetCollisionResponseToAllChannels(ECR_Ignore);
    Terrain->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
    FollowCamera->SetupAttachment(RootComponent);
    FollowCamera->FieldOfView = 78;
    auto* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(RootComponent);
    Sun->SetRelativeRotation(FRotator(-56, -28, 0));
    Sun->SetIntensity(3.5f);
    auto* Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SkyFill"));
    Fill->SetupAttachment(RootComponent);
    Fill->SetRelativeRotation(FRotator(-32, 150, 0));
    Fill->SetIntensity(1.8f);
    Fill->SetCastShadows(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Surface = Basic.Object;
}

void ACampPawn::DrawMesh(UProceduralMeshComponent* Target, const camp::Mesh& Mesh)
{
    struct FBatch
    {
        TArray<FVector> Positions, Normals;
        TArray<int32> Indices;
    };
    TMap<int32, FBatch> Batches;
    for (const auto& V : Mesh.vertices)
    {
        // Quantize baked lighting to keep the number of material sections bounded.
        const FColor Color(uint8(V.c.r * 15) * 17, uint8(V.c.g * 15) * 17, uint8(V.c.b * 15) * 17);
        const int32 Key = (int32(Color.R) << 16) | (int32(Color.G) << 8) | Color.B;
        FBatch& Batch = Batches.FindOrAdd(Key);
        Batch.Indices.Add(Batch.Positions.Num());
        Batch.Positions.Add(FVector(V.p.y, V.p.x, V.p.z) * 100);
        Batch.Normals.Add(FVector(V.n.y, V.n.x, V.n.z));
        if (!Palette.Contains(Key) && Surface)
        {
            auto* Material = UMaterialInstanceDynamic::Create(Surface, this);
            Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
            Palette.Add(Key, Material);
        }
    }
    int32 Section = 0;
    Target->ClearAllMeshSections();
    for (auto& Pair : Batches)
    {
        FBatch& Batch = Pair.Value;
        // The quick-built scenery includes cloth and other open surfaces.
        const int32 Count = Batch.Indices.Num();
        for (int32 Index = 0; Index < Count; Index += 3)
        {
            Batch.Indices.Add(Index + 2);
            Batch.Indices.Add(Index + 1);
            Batch.Indices.Add(Index);
        }
        Target->CreateMeshSection(Section, Batch.Positions, Batch.Indices, Batch.Normals, {}, {}, {}, Target == Terrain);
        if (Palette.Contains(Pair.Key)) Target->SetMaterial(Section, Palette[Pair.Key]);
        ++Section;
    }
}

void ACampPawn::BeginPlay()
{
    Super::BeginPlay();
    camp::Mesh Scenery;
    camp::landscape(Scenery);
    DrawMesh(Terrain, Scenery);
    ResetDrill();
    UpdateCamera();
}

void ACampPawn::PlayFeedback(int Kind)
{
    if (bMuted) return;
    auto* Wave = NewObject<USoundWaveProcedural>(this);
    constexpr int32 Rate = 22050;
    const int32 Count = (Kind == 4 || Kind == 5) ? 8800 : (Kind == 2 || Kind == 3) ? 6100 : 3350;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        const float T = float(I) / Rate;
        const float Noise = FMath::FRandRange(-.45f,.45f);
        float Signal = 0.f;
        float Decay = 21.f;
        if (Kind == 0) { Signal = Noise * FMath::Sin(PI*I/Count); Decay = 13.f; }
        else if (Kind == 1) { Signal = FMath::Sin(770*T + 8*(1-FMath::Exp(-35*T))) + .3f*Noise; Decay = 23.f; }
        else if (Kind == 2) { Signal = FMath::Sin(3900*T) + .36f*FMath::Sin(9600*T); Decay = 17.f; }
        else if (Kind == 3) { Signal = FMath::Sin(260*T + 12*(1-FMath::Exp(-28*T)))*.75f + FMath::Sin(520*T)*.35f + .35f*Noise; Decay = 13.f; }
        else if (Kind == 4) { Signal = FMath::Sin(520*T)*.45f + FMath::Sin(780*T)*.35f + FMath::Sin(195*T)*.55f + .2f*Noise; Decay = 6.8f; }
        else { Signal = (FMath::Sin(293.6f*2*PI*T)*.55f + FMath::Sin(440.f*2*PI*T)*.35f) * FMath::Min(1.f, T*18.f); Decay = 4.8f; }
        Samples[I] = int16(FMath::Clamp(Signal*FMath::Exp(-Decay*T), -1.f, 1.f) * 9800);
    }
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = float(Count) / Rate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Count*sizeof(int16));
    // Explicit stop handles procedural streams that keep requesting samples after drain.
    if (auto* Audio = UGameplayStatics::SpawnSound2D(this, Wave))
        Audio->FadeOut(Wave->Duration + .01f, 0.f);
}

void ACampPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC) return;
    const int OldHit=Game.serial, OldGuard=Game.guardSerial, OldSwing=Game.swingSerial;
    const int OldHeavy=Game.heavySerial, OldMusou=Game.musouSerial, OldEvent=Game.eventSerial;
    if (!bTrainingPaused)
    {
        const auto* Enhanced = Cast<UEnhancedInputComponent>(InputComponent);
        const FVector2D Axes = Enhanced && MoveAction ? Enhanced->GetBoundActionValue(MoveAction).Get<FVector2D>() : FVector2D::ZeroVector;
        const camp::Vec Input{float(Axes.X),float(Axes.Y)};
        Accumulator += FMath::Min(DeltaSeconds,.08f);
        while (Accumulator >= 1./120)
        {
            Game.step(1.f/120,Input);
            Accumulator -= 1./120;
        }
    }
    if (OldMusou != Game.musouSerial) PlayFeedback(4);
    else if (OldEvent != Game.eventSerial) PlayFeedback(5);
    else if (OldGuard != Game.guardSerial) PlayFeedback(2);
    else if (OldHeavy != Game.heavySerial) PlayFeedback(3);
    else if (OldHit != Game.serial) PlayFeedback(1);
    else if (OldSwing != Game.swingSerial) PlayFeedback(0);
    camp::dynamicMesh(Characters,Game,bShowBlade);
    DrawMesh(Fighters,Characters);
    UpdateCamera();
    if (bShowBlade) DrawBladeWindow();
}

void ACampPawn::UpdateCamera()
{
    const FTransform Arena = GetActorTransform();
    const FVector Center(Game.pos.y*100, Game.pos.x*100, 0);
    const FVector Pivot = Arena.TransformPosition(Center + FVector(0,0,138));
    const float Pull = (Game.mode == camp::GameMode::Siege || (Game.mode == camp::GameMode::Campaign && Game.stage == 3)) ? 105.f : 0.f;
    FVector FocusTarget = Center + FVector(195,0,115);
    if (const camp::Soldier* Locked = Game.getLockedEnemy())
    {
        FocusTarget = FMath::Lerp(FocusTarget, FVector(Locked->pos.y*100, Locked->pos.x*100, 125), .38f);
    }
    else if (const camp::Soldier* Boss = Game.findBoss())
    {
        if ((Boss->pos - Game.pos).length() < 8.5f)
            FocusTarget = FMath::Lerp(FocusTarget, FVector(Boss->pos.y*100, Boss->pos.x*100, 130), .28f);
    }
    const FVector Focus = Arena.TransformPosition(FocusTarget);
    const float Offset = 100 * CameraShakeScale * Game.shake * FMath::Sin(Game.time*160);
    FVector Eye = Arena.TransformPosition(Center + FVector(-670-Pull,Offset,470+Pull*.75f));
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TrainingCamera), true);
    if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Eye, FQuat::Identity, ECC_Camera,
        FCollisionShape::MakeSphere(16), Query))
        Eye = Hit.Location;
    FollowCamera->SetWorldLocationAndRotation(Eye, (Focus-Eye).Rotation());
}

void ACampPawn::DrawBladeWindow() const
{
    if (Game.move == camp::Move::Idle || Game.move == camp::Move::Dodge) return;
    const camp::Swing Swing = Game.heroSwing(Game.move);
    const float Phase = FMath::Clamp((Game.elapsed-Swing.prep)/Swing.active, 0.f, 1.f);
    const auto Point = [&](float Angle, float Radius)
    {
        const camp::Vec P = Game.pos + camp::forward(Game.yaw + Angle)*Radius;
        return GetActorTransform().TransformPosition(FVector(P.y*100,P.x*100,138));
    };
    const float Radius = Swing.reach+.25f;
    FVector Previous = Point(Swing.start,Radius);
    for (int32 I = 1; I <= 24; ++I)
    {
        const FVector Next = Point(FMath::Lerp(Swing.start,Swing.end,I/24.f),Radius);
        DrawDebugLine(GetWorld(),Previous,Next,FColor::Silver,false,0,0,1.5f);
        Previous = Next;
    }
    const bool bActive = Game.elapsed >= Swing.prep && Game.elapsed <= Swing.prep+Swing.active;
    DrawDebugLine(GetWorld(),Point(0,0),Point(FMath::Lerp(Swing.start,Swing.end,Phase),Radius),
        bActive ? FColor::Green : FColor::Orange,false,0,0,3);
}

void ACampHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* PC = GetOwningPlayerController();
    auto* Pawn = PC ? Cast<ACampPawn>(PC->GetPawn()) : nullptr;
    if (!Pawn || !Canvas) return;
    const auto& G = Pawn->Game;
    const TCHAR* ModeLabel = G.mode == camp::GameMode::Drill ? TEXT("Gate Drill") :
        G.mode == camp::GameMode::Siege ? TEXT("30-Enemy Siege") :
        G.stage == 1 ? TEXT("Stage 1: Outer Gate") :
        G.stage == 2 ? TEXT("Stage 2: Camp Banner") : TEXT("Stage 3: Command Tent");
    const TCHAR* StyleLabel = G.heroStyle == camp::HeroStyle::TwinHalberd ? TEXT("Twin Halberds") : TEXT("Guandao");
    DrawRect(FLinearColor(.045f,.07f,.06f,.94f),0,0,Canvas->SizeX,72);
    DrawText(FString::Printf(TEXT("POYING  |  %s  |  %s    HP %d / %d    Musou %d%%    KO %d    Combo %d    Time %.1fs"),
             ModeLabel,StyleLabel,G.hp,G.maxHp,int(G.musou),G.kills,G.comboHits,G.victory?G.clearTime:G.time),
             FLinearColor(1,.84f,.59f),22,10,nullptr,1.25f);
    DrawText(TEXT("WASD move   J combo   K sweep   J->K break   J->J->K whirl   L musou   Space dodge   Q weapon   Tab mode   Enter retry"),
             FLinearColor::White,22,42);
    if (const camp::Soldier* Boss = G.findBoss(); Boss && !G.done() && (G.mode != camp::GameMode::Campaign || Boss->stageTag == G.stage))
    {
        const TCHAR* Name = Boss->kind == camp::UnitKind::General ? TEXT("Camp General") : TEXT("Banner Captain");
        const TCHAR* State = (Boss->warning > 0 || Boss->attackTimer > 0) ?
            (Boss->bossMove == camp::BossAttack::Charge ? TEXT("[CHARGE!]") : TEXT("[WIND-UP!]")) :
            (Boss->vulnerable > 0 ? TEXT("[OPENING!]") : TEXT(""));
        DrawText(FString::Printf(TEXT("%s   HP %d / %d %s"), Name, Boss->hp, Boss->maxHp, State),
                 FLinearColor(1.f,.58f,.45f), 22, 82, nullptr, 1.35f);
    }
    const TCHAR* RankStr = G.rankGrade() >= 3 ? TEXT("S") : (G.rankGrade() == 2 ? TEXT("A") : TEXT("B"));
    const FString Notice = Pawn->bTrainingPaused ? TEXT("Paused  -  P to resume") : G.done() ?
        (G.hp>0 ? FString::Printf(TEXT("Victory [Rank %s]! Clear %.1fs, KO %d, MaxCombo %d, Dodges %d  -  R/Enter to replay"),
                  RankStr, G.victory?G.clearTime:G.time, G.kills, G.maxCombo, G.perfectDodges)
                : (G.mode==camp::GameMode::Campaign ? TEXT("Defeated  -  Enter to retry stage  |  R to restart campaign") : TEXT("Defeated  -  R to retry"))) :
        G.perfectTimer > 0 ? TEXT("JUST DODGE! Next attack triggers armor-piercing Surge!") :
        G.musou >= camp::Training::maxMusou ? TEXT("Musou FULL  -  Press L to unleash!") :
        !G.engaged ? TEXT("Press K to sweep the front rank, Q to switch weapons") : TEXT("");
    DrawText(Notice,FLinearColor(1,.87f,.63f),22,114,nullptr,1.4f);
}

