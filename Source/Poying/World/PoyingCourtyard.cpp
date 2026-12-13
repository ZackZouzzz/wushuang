#include "World/PoyingDrillArenaDirector.h"
#include "World/PoyingStoneMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

void APoyingDrillArenaDirector::DressCourtyard()
{
    UWorld* World = GetWorld();
    if (!World || !Slate || !Masonry || GetNetMode()==NM_DedicatedServer) return;
    // Limit the lighting treatment to the drill map, leaving campaign levels intact.
    if (!World->GetMapName().EndsWith(TEXT("L_DrillArena"))) return;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        UStaticMeshComponent* Floor = It->GetStaticMeshComponent();
        if (Floor && Floor->Bounds.BoxExtent.X >= 1999 && Floor->Bounds.BoxExtent.Y >= 1999
            && Floor->Bounds.BoxExtent.Z < 60)
        {
            Floor->SetMaterial(0,Slate);
        }
    }
    for (TActorIterator<ADirectionalLight> It(World); It; ++It)
    {
        It->SetActorRotation(FRotator(-27,151,0));
        It->GetLightComponent()->SetLightColor(FLinearColor(.72f,.83f,1));
        It->GetLightComponent()->SetIntensity(4.35f);
        It->GetLightComponent()->SetSpecularScale(.17f);
    }
    for (TActorIterator<ASkyLight> It(World); It; ++It)
    {
        It->GetLightComponent()->SetIntensity(1.64f);
        It->GetLightComponent()->SetLightColor(FLinearColor(.85f,.9f,1));
    }
    for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
    {
        auto* Fog = It->GetComponent();
        Fog->SetFogInscatteringColor(FLinearColor(.081f,.116f,.173f));
        Fog->SetFogHeightFalloff(.085f);
        Fog->SetStartDistance(980);
        Fog->SetFogDensity(.36f);
        Fog->SetFogMaxOpacity(.93f);
        Fog->SetDirectionalInscatteringColor(FLinearColor(.38f,.27f,.24f));
    }

    // Diffuse, warm fill on the side facing away from the moon.
    UPointLightComponent* Fill=NewObject<UPointLightComponent>(this);
    Fill->SetWorldLocation(FVector(-455,368,412));
    Fill->SetCastShadows(false);
    Fill->SetUseInverseSquaredFalloff(false);
    Fill->SetLightFalloffExponent(2.f);
    Fill->SetAttenuationRadius(1700);
    Fill->SetLightColor(FLinearColor(1,.63f,.4f));
    Fill->SetSpecularScale(.24f);
    Fill->SetIntensity(4.6f);
    Fill->RegisterComponent();

    // The skyline is one non-colliding mesh outside the 40 m play area.
    UProceduralMeshComponent* Skyline = NewObject<UProceduralMeshComponent>(this);
    Skyline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skyline->SetGenerateOverlapEvents(false);
    Skyline->SetCanEverAffectNavigation(false);
    Skyline->SetCastShadow(false);
    Skyline->SetMaterial(0,Masonry);
    Skyline->RegisterComponent();
    FPoyingStoneMesh G;
    FRandomStream R(71821);
    const FVector Z = FVector::UpVector;
    const FLinearColor Stone(.062f,.079f,.108f,0), Tile(.019f,.026f,.04f,0);
    const FLinearColor Wood(.086f,.031f,.019f,0), Flame(1,.145f,.022f,.56f);
    const FLinearColor Silk(.38f,.011f,.012f,.076f);
    for (int32 Side=0; Side<4; ++Side)
    {
        const FVector X = FRotator(0,Side*90,0).Vector();
        const FVector Y = FVector::CrossProduct(Z,X);
        auto Box = [&](FVector P, double D, double W, double H, FLinearColor C)
        {
            const FVector A=X*D, B=Y*W, U=Z*H;
            G.Quad(P-A-B,P-A+B,P-A+B+U,P-A-B+U,C);
            G.Quad(P+A+B,P+A-B,P+A-B+U,P+A+B+U,C);
            G.Quad(P-A+B,P+A+B,P+A+B+U,P-A+B+U,C);
            G.Quad(P+A-B,P-A-B,P-A-B+U,P+A-B+U,C);
            G.Quad(P-A-B+U,P-A+B+U,P+A+B+U,P+A-B+U,C);
        };
        for (int32 Layer=0;Layer<3;++Layer)
        {
            const double Range = 3800+Layer*2300;
            auto Peak = [&](int32 j)
            {
                const float H=.14f+.089f*Layer+.08f*FMath::Sin(j*.26f+Side+Layer*5)
                    +.047f*FMath::Sin(j*.72f+Side*4)+R.FRandRange(-.035f,.035f);
                return X*Range+Y*((j-48)*Range/45)+Z*(H*Range);
            };
            FVector P = Peak(0);
            for (int32 i=1;i<=96;++i)
            {
                const FVector Q=Peak(i);
                const FLinearColor Shade=Tile*R.FRandRange(.59f,1.38f);
                G.Quad(P,Q,FVector(Q.X,Q.Y,-180),FVector(P.X,P.Y,-180),Shade);
                P=Q;
            }
        }
        const FVector Base=X*2230;
        Box(Base-Z*130,134,2270,324,Stone);
        Box(Base+Z*194,146,2270,20,Tile);
        for (int Row=0;Row<6;++Row)
        {
            for (int i=-20;i<=20;++i)
            {
                const FVector Corner=Base-X*136+Y*(i*110+Row%2*55)+Z*(Row*32);
                G.Quad(Corner,Corner+Y*108,Corner+Y*108+Z*30,Corner+Z*30,Stone*R.FRandRange(.38f,1.14f));
            }
        }
        for (int i=-16;i<=16;++i)
        {
            const FVector P=Base+Y*(i*135);
            Box(P-X*100+Z*214,32,42,51,Stone);
            if (i%3!=0) continue;
            Box(P-X*142,12,14,243,Wood);
            for (int j=0;j<3;++j) Box(P-X*157+Z*(134+j*14),6,8,12,Flame);
            if (FMath::Abs(i)==3)
            {
                auto* Lamp=NewObject<UPointLightComponent>(this);
                Lamp->SetWorldLocation(P-X*225+Z*152);
                Lamp->SetCastShadows(false);
                Lamp->SetUseInverseSquaredFalloff(false);
                Lamp->SetAttenuationRadius(386);
                Lamp->SetLightColor(FLinearColor(1,.184f,.043f));
                Lamp->SetIntensity(8.1f);
                Lamp->RegisterComponent();
            }
            const FVector Pole=P-X*97+Z*213;
            Box(Pole,3,3,226,Wood);
            auto Flag = [&](double U, double V)
            {
                return Pole+Y*(U*118+V*12)+Z*(213-85*V+U*11+FMath::Sin(U*5)*7)
                    +X*(FMath::Sin(U*7+V*.73)*18);
            };
            for (int j=0;j<10;++j)
            {
                const double U=j*.1, V=U+.1;
                G.Quad(Flag(U,0),Flag(V,0),Flag(V,1),Flag(U,1),Silk);
                G.Quad(Flag(U,.87)-X,Flag(V,.87)-X,Flag(V,.91)-X,Flag(U,.91)-X,FLinearColor(.62f,.28f,.042f,.12f));
            }
        }
        // Two curved eaves, a central gatehouse and smaller watch towers.
        for (int k=-1;k<=1;++k)
        {
            const FVector P=Base+Y*(k*1430);
            const double W=k==0 ? 314 : 164;
            Box(P-X*66,129,W,272,Stone);
            const FVector Front=P-X*201;
            Box(Front,7,W+16,251,Stone*.67f);
            for (int j=-2;j<=2;++j)
            {
                Box(Front-X*8+Y*(j*W*.45),9,10,252,Tile);
            }
            if (!k)
            {
                Box(Front-X*16,5,146,218,Tile);
                for (int j=-8;j<=8;++j)
                {
                    const FVector Board=Front-X*24+Y*(j*15);
                    Box(Board,4,6.8,186,Wood);
                    for (int h=0;h<4;++h)
                        Box(Board-X*5+Z*(23+45*h),2,2.5,5,FLinearColor(.52f,.184f,.041f,.18f));
                }
                Box(Front-X*24+Z*196,12,168,14,Wood);
            }
            for (int L=0;L<2;++L)
            {
                const double Half=W*(1-L*.22);
                const FVector Foot=P-X*66+Z*(272+L*152);
                Box(Foot,105,Half,114,Wood);
                for (int j=-5;j<=5;++j)
                {
                    const FVector Slit=Foot-X*107+Y*(j*Half*.17)+Z*37;
                    Box(Slit,4,Half*.054,58,Tile);
                    if (R.FRand()>.33f)
                    {
                        const FLinearColor Paper=Flame*R.FRandRange(.34f,.87f);
                        Box(Slit-X*5,2,Half*.032,48,Paper);
                        Box(Slit-X*8+Z*31,2,Half*.04,3,Wood);
                        Box(Slit-X*8,2,1.3,48,Wood);
                    }
                }
                auto Eave=[&](double U,double V)
                {
                    return Foot+Y*(U*(Half+74-108*V))+X*(-174+174*V)
                        +Z*(107+FMath::Pow(FMath::Abs(U),6.)*(47-37*V)+V*V*99);
                };
                for (int j=-12;j<12;++j)
                {
                    const double U=j/12., V=(j+1)/12.;
                    for (int n=0;n<4;++n)
                    {
                        G.Quad(Eave(U,n*.25),Eave(V,n*.25),Eave(V,(n+1)*.25),Eave(U,(n+1)*.25),Tile);
                    }
                    G.Quad(Eave(U,0),Eave(V,0),Eave(V,0)-Z*13,Eave(U,0)-Z*13,Tile);
                }
                Box(Foot+Z*204,13,Half-21,12,Tile);
            }
        }
    }
    G.Submit(*Skyline);
}
