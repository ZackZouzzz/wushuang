#include "World/PoyingImpactField.h"
#include "World/PoyingStoneMesh.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // Section 1 uses the thread and fleck tiles of M_Guandao_Brush. Section 2
    // is the front plane of each depth-limited smoke volume.
    struct FImpactQuads
    {
        TArray<FVector> V;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Colors;
        TArray<int32> I;

        void Patch(FVector A, FVector B, FVector Side, FLinearColor C, int32 Tile)
        {
            if (C.A<.01f) return;
            const int32 N=V.Num();
            V.Append({A-Side,A+Side,B-Side,B+Side});
            for (int i=0;i<4;++i)
            {
                Colors.Add(C);
                UV.Emplace(2*Tile+i/2,i%2);
            }
            I.Append({N,N+2,N+3,N,N+3,N+1});
        }

        void Submit(UProceduralMeshComponent& Mesh,int32 Section)
        {
            if (V.IsEmpty())
            {
                const auto* Old=Mesh.GetProcMeshSection(Section);
                if (Old && !Old->ProcIndexBuffer.IsEmpty()) Mesh.ClearMeshSection(Section);
            }
            else Mesh.CreateMeshSection_LinearColor(Section,V,I,{},UV,Colors,{},false,false);
        }
    };
}

APoyingImpactField::APoyingImpactField()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shards"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCastShadow(true);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/Poying/VFX/Materials/M_Court_Masonry"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Poying/VFX/Materials/M_Guandao_Brush"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ash(TEXT("/Game/Poying/VFX/Materials/M_Guandao_Cinders"));
    Mesh->SetMaterial(0,Stone.Object);
    Mesh->SetMaterial(1,Glow.Object);
    Mesh->SetMaterial(2,Ash.Object);
    Bounce = CreateDefaultSubobject<UPointLightComponent>(TEXT("Firelight"));
    Bounce->SetupAttachment(Mesh);
    Bounce->SetUseInverseSquaredFalloff(false);
    Bounce->SetCastShadows(false);
    Bounce->SetSpecularScale(.07f);
    Bounce->SetLightFalloffExponent(2.2f);
    Bounce->SetLightColor(FLinearColor(1,.072f,.012f));
    Bounce->SetRelativeLocation(FVector(0,0,85));
    Bounce->SetIntensity(0);
}

void APoyingImpactField::Spawn(AActor& Source, const FVector& Position, const FVector& Direction, EPoyingRupture Event)
{
    UWorld* World = Source.GetWorld();
    if (!World || World->GetNetMode()==NM_DedicatedServer) return;

    const FVector Up=FVector::UpVector;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(PoyingRupture),false,&Source);
    // The drill court uses a movable floor. Only consider surfaces a pawn
    // can stand on, excluding overlap-only props, pickups and character meshes.
    FCollisionObjectQueryParams Types(ECC_WorldStatic);
    Types.AddObjectTypesToQuery(ECC_WorldDynamic);
    TArray<FHitResult> Surfaces;
    World->LineTraceMultiByObjectType(Surfaces,Position+Up*32,Position-Up*195,Types,Query);
    const FHitResult* Floor = Surfaces.FindByPredicate([](const FHitResult& Candidate)
    {
        return Candidate.ImpactNormal.Z >= .76 && Candidate.GetComponent()
            && Candidate.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block;
    });
    if (!Floor) return;
    const FHitResult& Hit = *Floor;
    const FVector Axis=FVector::VectorPlaneProject(Direction,Hit.ImpactNormal).GetSafeNormal(1.e-6,FVector::ForwardVector);
    const FRotator Rot=FRotationMatrix::MakeFromZX(Hit.ImpactNormal,Axis).Rotator();
    if (auto* Field=World->SpawnActor<APoyingImpactField>(Hit.ImpactPoint+Hit.ImpactNormal*.92,Rot))
    {
        Field->Kind=Event;
        Field->Seed=1199+int32(Position.X*.65+Position.Y*.29);
        Field->SetLifeSpan(Field->Duration());
        Field->Render();
    }
}

void APoyingImpactField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age+=DeltaSeconds;
    Render();
    // The last, cooling phase is almost static and can tick more slowly.
    if (Age>1.85f && PrimaryActorTick.TickInterval==0.f) SetActorTickInterval(1.f/24.f);
}

void APoyingImpactField::Render()
{
    const bool Big=Kind==EPoyingRupture::Finisher;
    const bool Wood=Kind==EPoyingRupture::Crate;
    const bool Prop=Wood || Kind==EPoyingRupture::Jar;
    const float Span=Duration();
    const float Fade=1-FMath::SmoothStep(Span-.75f,Span,Age);
    const float Heat=FMath::Exp(-Age*(Big ? 2.85f : 3.3f));
    const float Radius=Big ? 395 : Prop ? 176 : 296;
    const float Spread=Kind==EPoyingRupture::Sweep ? 1.82f : PI;
    const FVector Z=FVector::UpVector;
    FRotator ViewRot=FRotator::ZeroRotator;
    if (APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {
        FVector Location;
        PC->GetPlayerViewPoint(Location,ViewRot);
    }
    const FVector View=GetActorTransform().InverseTransformVectorNoScale(ViewRot.Vector());
    const FVector Right=FVector::CrossProduct(Z,View).GetSafeNormal(1.e-6,FVector::RightVector);
    const FVector Up=FVector::CrossProduct(View,Right);
    const float Radiance=Wood ? 0.f : Heat*(Big ? 24.f : Prop ? 27.f : 16.f);
    Bounce->SetAttenuationRadius(Radius*1.85f);
    Bounce->SetIntensity(Radiance);
    Bounce->SetVisibility(Radiance>.55f);

    FImpactQuads Marks, Smoke;
    FPoyingStoneMesh Stones;
    FRandomStream Rand(Seed);
    auto Dir=[](float A){ return FVector(FMath::Cos(A),FMath::Sin(A),0); };
    // A stable stream keeps the fissure paths fixed as the front propagates.
    const int Count=Big ? 12 : Prop ? 5 : 8;
    const float Opening=FMath::SmoothStep(0.f,.16f,Age);
    if (!Wood)
    {
        for (int j=0;j<16;++j)
        {
            const FVector D=Dir(Spread*(j/7.5f-1));
            const FVector Side=FVector::CrossProduct(Z,D);
            const FVector C=D*Radius*(.24f+.15f*FMath::Cos(3.1f*j));
            const float Width=Radius*(.22f+.18f*FMath::Sin(1.7f*j));
            Marks.Patch(C-D*Width,C+D*Width,Side*(Radius*.22),FLinearColor(.001f,.0008f,.001f,.44f*Fade*Opening),3);
        }
    }
    for (int n=0;n<Count && !Wood;++n)
    {
        float A=Spread*(2*(n+Rand.FRand())/Count-1);
        const float Reach=Radius*Rand.FRandRange(.49f,1.16f);
        FVector P=Dir(A)*Reach*Rand.FRandRange(.02f,.21f);
        const float SizeScale=Rand.FRandRange(.54f,1.41f);
        const float Energy=Rand.FRandRange(.23f,.93f);
        for (int j=1;j<=12;++j)
        {
            const float U=j/12.f;
            A+=Rand.FRandRange(-.088f,.088f);
            const FVector Q=Dir(A+Rand.FRandRange(-.071f,.071f))*Reach*(.14+.86*U);
            const FVector Width=FVector::CrossProduct(Z,Q-P).GetSafeNormal();
            const float W=(1.21f-U)*SizeScale*Rand.FRandRange(5.f,13.f);
            const float Lava=Heat*Energy*Rand.FRandRange(.22f,1.07f);
            const float Alpha=Fade*FMath::SmoothStep(0.f,.063f,Age-U*.13f);
            const FVector Along=(Q-P)*.18;
            Marks.Patch(P-Along,Q+Along,Width*W*2.38,FLinearColor(.001f,.0008f,.001f,.49f*Alpha),3);
            Marks.Patch(P-Along,Q+Along,Width*W,FLinearColor(0,0,0,.98f*Alpha),1);
            Marks.Patch(P-Along,Q+Along,Width*(W*.29),FLinearColor(Lava,.13f*Lava*Heat,.018f*Lava,Alpha),1);
            if ((j+n)%3==1)
            {
                const FVector Arm=Dir(A+((n+j)%2 ? -.66f : .66f));
                const FVector End=P+Arm*W*6;
                const FVector Edge=FVector::CrossProduct(Z,Arm)*W;
                Marks.Patch(P,End,Edge*.53,FLinearColor(.001f,0,0,Alpha),1);
                Marks.Patch(P,End,Edge*.12,FLinearColor(Lava*.35f,.015f*Lava,0,Alpha),1);
            }
            P=Q;
        }
    }

    // Each slab breaks free once, rotates in flight and makes one smaller bounce.
    const int Pieces=Big ? 86 : Prop ? 32 : 51;
    for (int n=0;n<Pieces;++n)
    {
        const FVector D=Dir(Rand.FRandRange(-Spread,Spread));
        const FVector Side=FVector::CrossProduct(Z,D);
        const float Dist=Radius*Rand.FRandRange(.24f,.86f);
        const float T=FMath::Max(0.f,Age-.15f*Dist/Radius);
        const bool Rim=n%3==0 && !Prop;
        const float Speed=Rim ? 0 : Rand.FRandRange(105.f,Big ? 576.f : 439.f);
        const float Launch=Rim ? 0 : Rand.FRandRange(48.f,230.f);
        const float S=Rand.FRandRange(2.f, Rim ? 23.f : 12.f)*Fade*FMath::SmoothStep(0.f,.079f,T);
        const FVector Twist=Rand.VRand();
        const float Angular=Rand.FRandRange(3.f,14.f);
        const float Tone=Rand.FRandRange(.34f,1.16f);
        if (S<.02f) continue;
        const float Flight=Speed/525.f;
        const float Time=FMath::Min(T,Flight*1.29f);
        const float Rise=Time<Flight ? Time*(Speed-525*Time) : (Time-Flight)*(.29f*Speed-525*(Time-Flight));
        const FVector P=D*(Dist+Launch*Time)+Z*(Rise+S*.28f);
        const FQuat Q(Twist,Rim ? .25f*FMath::Sin(n*.8f) : Time*Angular+n*.47);
        const FVector X=Q.RotateVector(D)*S*(Wood ? 2.55 : 1.13);
        const FVector Y=Q.RotateVector(Side)*S*(Wood ? .24 : .77);
        const FVector H=Q.RotateVector(Z)*S*(Rim ? .55 : .84);
        const FLinearColor C=Wood ? FLinearColor(.34f,.115f,.044f,0) :
            Prop ? FLinearColor(.29f,.056f,.026f,0) : FLinearColor(.094f,.098f,.117f,0);
        const FVector A=P-X-Y*.68,B=P-X*.6+Y,C1=P+X+Y*.51,D1=P+X*.68-Y*.78;
        const FVector E=P-X*.43+H*.88,F=P+Y*.42+X*.74+H,K=P-Y*.51+X*.35+H*.68;
        Stones.Quad(A,B,C1,D1,C*Tone);
        Stones.Quad(A,E,F,B,C*(Tone*.78f));
        Stones.Face(B,F,C1,C*Tone);
        Stones.Quad(C1,F,K,D1,C*(Tone*.55f));
        Stones.Quad(D1,K,E,A,C*(Tone*.63f));
        Stones.Face(E,K,F,C*(Tone*1.23f));
        if (n%4==1 && !Wood && T<1.f)
        {
            const FVector Spark=P+Z*T*(95+48*FMath::Sin(float(n)))+Side*FMath::Sin(T*7+n)*21;
            Marks.Patch(Spark-Up*6,Spark+Up*6,Right*1.88,FLinearColor(1,.195f,.024f,1-T),2);
        }
    }
    // Lift an uneven curtain beyond the targets and leave a low gap in front of the player.
    const float Duration=Big ? 1.82f : Prop ? 1.19f : 1.04f;
    if (Age<Duration)
    {
        const int Plumes=Big ? 21 : 13;
        for (int n=0;n<Plumes;n++)
        {
            const FVector D=Dir(Spread*(2*(n+Rand.FRand())/Plumes-1));
            const float Far=FMath::SmoothStep(-.59f,.44f,float(FVector::DotProduct(D,View)));
            const float T=FMath::Clamp((Age-Rand.FRandRange(0.f,.14f))/(Duration-.14f),0.f,1.f);
            const float Roll=1-(1-T)*(1-T);
            const float Size=(Big ? 188 : 105)*Rand.FRandRange(.67f,1.34f)*(.42f+Roll*.73f)*(.36f+.64f*Far);
            const float H=(Big ? 271 : 135)*Rand.FRandRange(.58f,1.29f)*Far;
            const FVector P=D*Radius*(.49f+.84f*Roll)+Z*(12+H*T)+Right*(T*T*69);
            const float Alpha=FMath::SmoothStep(0.f,.21f,T)*(1-FMath::SmoothStep(.34f,1.f,T));
            const FVector Front=P-View*Size*.68;
            const FVector Extent=Right*Size*1.54;
            Smoke.Patch(Front-Extent,Front+Extent,Up*Size,
                FLinearColor(.18f+.79f*T,Rand.FRand(),Size*.68f/220.f,Alpha*(.19f+.81f*Far)),0);
        }
    }
    Stones.Submit(*Mesh);
    Marks.Submit(*Mesh,1);
    Smoke.Submit(*Mesh,2);
}
