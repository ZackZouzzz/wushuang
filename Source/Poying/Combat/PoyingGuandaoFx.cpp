#include "Combat/PoyingGuandaoFx.h"

#include "Combat/PoyingCombatComponent.h"
#include "Core/PoyingMoveRules.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "World/PoyingImpactField.h"

namespace
{
    const FLinearColor Ember(1.f, .14f, .023f);
    const FLinearColor Ivory(1.f, .62f, .35f);
    const FLinearColor Crimson(1.f, .009f, .014f);
    const FLinearColor Ink(.0008f, .0001f, .0003f);
    const FVector Z = FVector::UpVector;

    // UV0.x selects the brush tile in M_Guandao_Brush; y spans its width.
    enum EBrushTile { Wash, Thread, Fleck, Halo, Dust, Amber, Vortex };

    struct FStrokeBatch
    {
        TArray<FVector> V;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Colors;
        TArray<int32> I;
        FVector View, Right, Up;
        // A second section shares this basis and only exists during heat and smoke.
        FStrokeBatch(const FStrokeBatch& Basis, int32 Capacity)
            : View(Basis.View), Right(Basis.Right), Up(Basis.Up)
        {
            V.Reserve(Capacity);
            Colors.Reserve(Capacity);
            UV.Reserve(Capacity);
            I.Reserve(Capacity*3/2);
        }

        explicit FStrokeBatch(UWorld* World, const FVector& Forward)
        {
            View = Forward;
            if (APlayerController* PC = World->GetFirstPlayerController())
            {
                FVector Pos;
                FRotator Rot;
                PC->GetPlayerViewPoint(Pos, Rot);
                View = Rot.Vector();
            }
            Right = FVector::CrossProduct(Z, View).GetSafeNormal(1.e-6, FVector::RightVector);
            Up = FVector::CrossProduct(View, Right);
            V.Reserve(2048);
            Colors.Reserve(2048);
            UV.Reserve(2048);
            I.Reserve(5500);
        }

        void Pair(const FVector& A, const FVector& B, float U, int32 Layer, FLinearColor Color, float Alpha, bool bJoin)
        {
            const int32 N = V.Num();
            V.Add(A); V.Add(B);
            Color.A = FMath::Clamp(Alpha, 0.f, 1.f);
            Colors.Add(Color); Colors.Add(Color);
            UV.Emplace(U + Layer * 2.f, 0.); UV.Emplace(U + Layer * 2.f, 1.);
            if (bJoin)
            {
                I.Append({N-2, N, N+1, N-2, N+1, N-1});
            }
        }

        void Card(const FVector& P, const FVector& D, float Length, float Width, int32 Layer, FLinearColor C, float A)
        {
            if (A < .008f) return;
            const FVector Side = FVector::CrossProduct(View,D).GetSafeNormal(1.e-6,Up)*Width;
            Pair(P-D*Length-Side, P-D*Length+Side, 0, Layer, C, A, false);
            Pair(P+D*Length-Side, P+D*Length+Side, 1, Layer, C, A, true);
        }

        void Eclipse(const FVector& P, const FVector& Axis, float Radius, float Height,
            float Spin, bool bShock, float Fade, double FloorZ)
        {
            const int32 Start = V.Num();
            Card(P, Axis, Radius, Height, Vortex, FLinearColor(Spin, bShock ? 1.f : 0.f, 0), Fade);
            for (int32 i=Start; i<V.Num(); ++i)
            {
                Colors[i].B = FMath::Clamp(.5f + float(V[i].Z - FloorZ)/2400.f, 0.f, 1.f);
            }
        }

        void Glint(const FVector& P, float Size, float Opacity, const FLinearColor& Tint)
        {
            Card(P,Right,Size,Size,Halo,Tint,.5f*Opacity);
            const FVector Axis = Right*.96 + Up*.28;
            Card(P,Axis,Size*1.34f,Size*.049f,Fleck,Ivory,Opacity);
            Card(P,Up*.96-Right*.28,Size*.56f,Size*.04f,Fleck,Tint,Opacity);
        }

        // Jagged filaments are anchored to the moving focus rather than to the screen.
        void Bolt(const FVector& From, const FVector& To, float Seed, float Width, float Alpha)
        {
            const FVector Span = To-From;
            const float Len = float(Span.Size());
            const FVector Side = FVector::CrossProduct(View,Span).GetSafeNormal(1.e-6,Right);
            FRandomStream R(int32(Seed*12737));
            FVector P[19];
            for (int32 j=0;j<=18;++j)
            {
                const float U = j/18.f;
                const float Shift = (FMath::Sin(9*U+Seed)*.063f + R.FRandRange(-.044,.044))*FMath::Sin(PI*U);
                P[j] = From + Span*U + Side*Len*Shift;
            }
            for (int32 L=0;L<3;++L)
            {
                for (int32 j=0;j<=18;++j)
                {
                    const float U = j/18.f;
                    const float W = Width*(.15f+.85f*U)*(L==0?13.f:L==1?3.7f:1.f);
                    Pair(P[j]-Side*W,P[j]+Side*W,U,Thread,L<2?Crimson:Ivory,
                        Alpha*(L==0?.19f:L==1?.72f:1.f),j!=0);
                }
            }
        }

        void Smoke(const FVector& P, const FVector& Direction, float Radius, float Aspect,
            float T, float Seed, float Opacity)
        {
            const float Depth = Radius*.68f;
            Card(P-View*Depth, Direction, Radius*Aspect, Radius, 0,
                FLinearColor(T, FMath::Frac(Seed), Depth/220.f), Opacity);
        }

        void Submit(UProceduralMeshComponent& Mesh, int32 Section = 0)
        {
            if (I.IsEmpty())
            {
                const FProcMeshSection* Previous = Mesh.GetProcMeshSection(Section);
                if (Previous && !Previous->ProcIndexBuffer.IsEmpty()) Mesh.ClearMeshSection(Section);
                return;
            }
            Mesh.CreateMeshSection_LinearColor(Section,V,I,{},UV,Colors,{},false,false);
        }
    };
}

void FPoyingGuandaoFx::Windup(EPoyingMoveType Move)
{
    Current = Move;
    Phase = INDEX_NONE;
    bCharging = true;
    bLight = false;
    bDrawing = bBurstPending = false;
    Samples.Reset();
}

void FPoyingGuandaoFx::Release(EPoyingMoveType Move, int32 Beat)
{
    Current = Move;
    Phase = Beat;
    bCharging = false;
    bDrawing = true;
    bLight = Move == EPoyingMoveType::Light || Move == EPoyingMoveType::Return || Move == EPoyingMoveType::Chop
        || Move == EPoyingMoveType::Light4 || Move == EPoyingMoveType::Light5;
    bBurstPending = !bLight && (Beat == INDEX_NONE || Beat == camp::musouPhaseCount(camp::HeroStyle::Guandao)-1);
    FallingTime = EmberDistance = 0.f;
    Samples.Reset();
}

void FPoyingGuandaoFx::Emit(FMote Mote)
{
    if (Motes.Num() < 220) Motes.Add(Mote);
}

void FPoyingGuandaoFx::Impact(const FVector& Point, const FVector& Direction, bool bBlocked)
{
    const FLinearColor Hue = bBlocked ? FLinearColor(.36f,.72f,1.f) : Ember;
    const float Scale = bLight ? .71f : 1.24f;
    Emit({Point,{},Hue,0,.115f,46*Scale,0,Halo});
    for (int32 i=0; i<(bLight ? 9 : 16); ++i)
    {
        const FVector Ray = (Random.VRand() + Direction*.48 + Z*.24).GetSafeNormal();
        const float Speed = float(Random.FRandRange(230,710))*Scale;
        Emit({Point,Ray*Speed,i%4 ? Hue : Ivory,0,float(Random.FRandRange(.12f,.35f)),float(Random.FRandRange(.7f,1.85f)),840,Fleck});
    }
    // Dark swarf behind a bright, short-lived contact flash keeps it visible in sunlight.
    for (int32 i=0;i<5;++i)
    {
        Emit({Point,(Random.VRand()+Z*.32)*345,Ink,0,.32f,float(Random.FRandRange(1,3)),920,Fleck});
    }
}

void FPoyingGuandaoFx::Accent(const FVector& Point, bool bExplosion)
{
    Emit({Point,{},bExplosion ? Ember : Ivory,0,.16f,bExplosion ? 96.f : 60.f,0,Halo});
    for (int32 i=0;i<22;++i)
    {
        const FVector D = Random.VRand()+Z*.48;
        const bool bAsh = i%3==0;
        Emit({Point,D*Random.FRandRange(215.,610.),bAsh ? Ink : Ember,0,
            float(Random.FRandRange(.14,.47)),bAsh ? 3.8f : 1.4f,940,Fleck});
    }
}

void FPoyingGuandaoFx::Burst(const FVector& Feet, const FVector& Forward, bool bFinal)
{
    Flash = bFinal ? 1.f : .69f;
    if (Waves.Num() < 3) Waves.Add({Feet,Forward,0,bFinal});
    const FVector Side = FVector::CrossProduct(Z,Forward);
    const float Spread = bFinal ? PI : 1.75f;
    for (int32 i=0;i<(bFinal ? 56 : 32);++i)
    {
        const float A = float(Random.FRandRange(-Spread,Spread));
        const FVector D = Forward*FMath::Cos(A) + Side*FMath::Sin(A);
        const FVector P = Feet + D*float(Random.FRandRange(82,155)) + Z*9;
        const FVector Velocity = D*float(Random.FRandRange(160,490)) + Z*float(Random.FRandRange(65,325));
        Emit({P,Velocity,i%4 ? Ember : Ink,0,float(Random.FRandRange(.25f,.57f)),float(Random.FRandRange(1,2.6f)),850,Fleck});
        if (i%2==0)
        {
            Emit({P,Velocity*.47,FLinearColor(.028f,.008f,.01f),0,float(Random.FRandRange(.33f,.56f)),float(Random.FRandRange(35,77)),55,Dust});
        }
    }
}

bool FPoyingGuandaoFx::Draw(UProceduralMeshComponent& Mesh, const UPoyingCombatComponent& Combat, float Dt,
    const FVector& Root, const FVector& Tip, const FVector& Feet, const FVector& Forward)
{
    FStrokeBatch B(Mesh.GetWorld(),Forward);
    FStrokeBatch Vapor(B,256);
    const bool bVolume = Mesh.GetMaterial(1) != nullptr;
    const bool bMusou = Current == EPoyingMoveType::Musou;
    const bool bFinal = bMusou && Phase == camp::musouPhaseCount(camp::HeroStyle::Guandao)-1;
    const bool bHeavy = Current == EPoyingMoveType::Sweep;
    Flash *= FMath::Exp(-Dt*16.f);
    const float Elapsed = Combat.GetMoveElapsedSeconds();
    const bool bSame = Combat.GetCurrentMove()==Current;
    const float Start = bMusou ? camp::warlordMusouBeats[FMath::Max(Phase,0)+1].time : Combat.GetActivePhaseStartSeconds();
    const float End = bMusou ? camp::warlordMusouBeats[FMath::Max(Phase,0)+2].time : Combat.GetActivePhaseEndSeconds();
    if (!bSame) bCharging = bDrawing = bBurstPending = false;
    const FVector Axis = (Tip-Root).GetSafeNormal(1.e-6,Z);
    const float FocusTime = bMusou ? camp::warlordMusouImpactTime : .5f*(Start+End);
    const float TimeToBurst = FocusTime-Elapsed;
    const bool bBuilding = bSame && (bHeavy || bMusou) && TimeToBurst>0;
    const float Build = bBuilding ? FMath::SmoothStep(0.f,bMusou?.23f:.34f,Elapsed) : 0.f;
    const float DarkTarget = bBuilding ? (bMusou?.794f:.68f)*Build : (bSame && !bLight && bDrawing ? .55f : 0.f);
    Shade = FMath::Max(DarkTarget,Shade-Dt*1.57f);
    Glow = FMath::Max(bCharging || bDrawing ? (bLight?.18f:.4f+.6f*Build) : 0.f,Glow-Dt*2.9f);
    LightPosition = Tip - Axis*28;
    RimPosition = Feet + Z*126 - Forward*74;
    if (bBuilding)
    {
        // The eclipse contracts just before contact. It sits behind the combatants
        // in world space, so players can still read the foreground silhouettes.
        const float Gate = FMath::SmoothStep(.005f,bMusou?.24f:.13f,TimeToBurst);
        const float Strength = Gate*Build;
        const float Radius = (bMusou ? 438.f : 125.f)*FMath::Sqrt(Strength);
        const FVector Focus = bMusou
            ? Feet + B.View*365 + B.Up*315 - B.Right*(226-Elapsed*40)
            : LightPosition + B.View*42;
        if (Radius>2.f)
        {
            const float Spin = bMusou ? Elapsed*.42f : Elapsed*1.57f;
            B.Eclipse(Focus,B.Right,Radius,Radius,Spin,false,FMath::Min(1.f,Strength*2),Feet.Z);
            if (bVolume)
            {
                // A low-strength lens around the hot edge, clear in the centre.
                Vapor.Card(Focus,B.Right,Radius,Radius,1,
                    FLinearColor(Spin,.48f+.035f*FMath::Sin(Elapsed*14),0),Strength*.42f);
                if (bMusou)
                {
                    for (int32 n=0;n<12;++n)
                    {
                        const float A = n*2.4f - Elapsed*.93f;
                        const FVector Radial = B.Right*FMath::Cos(A) + B.Up*FMath::Sin(A);
                        const FVector P = Focus + Radial*Radius*(.62+.1*FMath::Sin(A*4));
                        const float Size = Radius*(.29f+.077f*FMath::Sin(5.f*n+Elapsed*5));
                        Vapor.Smoke(P,FVector::CrossProduct(B.View,Radial),Size,1.63f,
                            .39f+Elapsed*.33f,n*.618f,Strength*.87f);
                    }
                }
            }
            for (int32 k=0;k<4;++k)
            {
                const float A = k*1.63f + Spin*3;
                const FVector Outer = Focus+(B.Right*FMath::Cos(A)+B.Up*FMath::Sin(A))*Radius*(.99+.084*k);
                const FVector Inner = Focus+(Outer-Focus)*.18;
                const float Pulse = .45f+.55f*FMath::Sin(Elapsed*24.f+k*3.47f);
                if (Pulse>.14f) B.Bolt(Outer,Inner,float(k+1)+FMath::FloorToFloat(Elapsed*12)*.37f,
                    bMusou ? 4.6f : 1.85f,Strength*Pulse);
            }
            if (bMusou)
            {
                // Cinders skim the perimeter and spiral inward, retaining a clear core.
                for (int32 n=0;n<62;++n)
                {
                    const float T = FMath::Frac(n*.618034f+Elapsed*(.62f+.04f*(n%9)));
                    const float A = n*2.4f - T*(1.6f+T*1.8f);
                    const FVector Radial = B.Right*FMath::Cos(A)+B.Up*FMath::Sin(A);
                    const FVector P = Focus + Radial*Radius*(1.04f-.71f*T);
                    const FVector Tangent = FVector::CrossProduct(B.View,Radial);
                    B.Card(P,Tangent+Radial*.25,3+11*T,1.1f+.44f*(n%3),Fleck,
                        n%4 ? Ember : Ivory,Strength*.78f*FMath::Sin(PI*T));
                }
                B.Bolt(Focus+Z*12,Tip,FMath::FloorToFloat(Elapsed*12)+.63f,2.4f,Strength*.69f);
            }
        }
    }
    if (bCharging)
    {
        const float T = FMath::Clamp(Elapsed/FMath::Max(Start,.001f),0.f,1.f);
        const FVector Focus = Tip - Axis*17;
        B.Glint(Focus, 12 + 47*T*T, T, bMusou ? Ember : Crimson);
        B.Card(Focus-Axis*14, Axis, 46*T, 4*T, Thread,Ivory,T);
        for (int32 i=0;i<32;++i)
        {
            const float F = FMath::Frac(T*1.6f + i*.618f);
            const float A = i*2.4f + T*1.3f;
            const FVector Dir = B.Right*FMath::Cos(A) + B.Up*FMath::Sin(A);
            const FVector P = Focus + Dir*(9+82*(1-F)*(1-F));
            B.Card(P,Dir,11*(1-F)+2,1.45f,Fleck,i%3 ? Ember : Crimson,T*FMath::Sin(PI*F));
        }
    }

    if (bBurstPending && Elapsed >= (bFinal ? camp::warlordMusouImpactTime : (Start+End)*.5f))
    {
        bBurstPending = false;
        const bool bLarge = bFinal || Current==EPoyingMoveType::C6_Finisher || Current==EPoyingMoveType::Whirl;
        Burst(Feet,Forward,bLarge);
        if (AActor* Owner=Mesh.GetOwner(); Owner && (bHeavy || bLarge))
        {
            APoyingImpactField::Spawn(*Owner,Feet+Forward*(bLarge ? 0 : 58),Forward,
                bLarge ? EPoyingRupture::Finisher : EPoyingRupture::Sweep);
        }
    }

    // Use age in seconds, not a fixed number of rendered frames, to bound the trail.
    const float Lifetime = bLight ? .131f : (bFinal ? .235f : .188f);
    for (FSample& S : Samples) S.Age += Dt;
    while (!Samples.IsEmpty() && Samples[0].Age > Lifetime) Samples.RemoveAt(0,1,EAllowShrinking::No);
    if (bDrawing && Elapsed > End) bDrawing = false;
    if (bDrawing)
    {
        const float Gap = Samples.IsEmpty() ? 0.f : float(FVector::Dist(Samples.Last().Tip,Tip));
        if (Gap > 280) Samples.Reset();
        if (Samples.IsEmpty() || Samples.Last().Age >= .006f)
        {
            if (!Samples.IsEmpty())
            {
                EmberDistance += Gap;
                const FVector Travel = (Tip-Samples.Last().Tip).GetSafeNormal();
                const float Spacing = bLight ? 23.f : 12.f;
                while (EmberDistance >= Spacing)
                {
                    EmberDistance -= Spacing;
                    const FVector P = Tip - Travel*EmberDistance - Axis*float(Random.FRandRange(0,36));
                    Emit({P,Travel*105+Random.VRand()*125,Random.FRand()>.33f ? Ember : Crimson,
                        0,float(Random.FRandRange(.12f,.33f)),float(Random.FRandRange(.6f,1.6f)),390,Fleck});
                }
            }
            Samples.Add({Root,Tip,0});
        }
        B.Glint(Tip-Axis*5,bLight ? 17 : 35,.85f,Ivory);
    }
    else FallingTime += Dt;

    if (Samples.Num()>=2)
    {
        const int32 N = Samples.Num()-1;
        const float Fade = FMath::Clamp(1-FallingTime/Lifetime,0.f,1.f);
        const bool bGilded = bMusou && (Phase==1 || Phase==3);
        // Orthogonal strips are smoothed in world space. Secondary hairs lead away from the ink edge.
        for (int32 Layer=0;Layer<(bLight?3:6);++Layer)
        {
            const int32 Steps = FMath::Max(N,28);
            for (int32 j=0;j<=Steps;++j)
            {
                const float U = float(j)/Steps;
                const float X = N*U;
                const int32 k = FMath::Min(int32(X),N-1);
                const FSample& P = Samples[FMath::Max(k-1,0)];
                const FSample& A = Samples[k];
                const FSample& C = Samples[k+1];
                const FSample& Q = Samples[FMath::Min(k+2,N)];
                const FVector Head = FMath::CubicInterp(A.Tip,(C.Tip-P.Tip)*.5,C.Tip,(Q.Tip-A.Tip)*.5,double(X-k));
                const FVector Base = FMath::CubicInterp(A.Root,(C.Root-P.Root)*.5,C.Root,(Q.Root-A.Root)*.5,double(X-k));
                const FVector D = (Head-Base).GetSafeNormal(1.e-6,Z);
                const float Pressure = FMath::Pow(FMath::Max(0.f,FMath::Sin(U*PI)),.6f);
                const float W = (bLight ? 56 : (bFinal ? 139 : 108)) * (.15f + .85f*Pressure);
                const FVector Edge = Head + D*(W*.36f);
                if (Layer==0)
                {
                    B.Pair(Edge-D*W,Edge,U,bGilded ? Amber : Wash,Crimson,Fade,j!=0);
                }
                else
                {
                    const float Offset = Layer==1 ? -.1f : Layer==2 ? .06f : Layer==3 ? -.71f : Layer==4 ? .15f : -.53f;
                    const FVector Line = Edge + D*(Offset*W) + Z*(Pressure*FMath::Sin(6*U+Layer)*Layer*1.1);
                    const float R = (Layer==1 ? 3.8f : 1.9f)*Pressure;
                    B.Pair(Line-D*R, Line+D*R, U, Thread, Layer%2 ? Ivory : Ember, Fade*.94f,j!=0);
                }
            }
        }
    }

    // Broken pressure fronts hug the ground. The finisher sends two rising strokes
    // around the outside of the silhouette, leaving the landing visible.
    for (int32 i=Waves.Num()-1;i>=0;--i)
    {
        FWave& W = Waves[i];
        W.Age += Dt;
        const float T = W.Age / (W.bFinal ? .60f : .43f);
        if (T>=1) { Waves.RemoveAtSwap(i); continue; }
        const float Ease = 1-FMath::Square(1-T);
        const float Fade = 1-FMath::SmoothStep(.15f,1.f,T);
        const FVector Core = W.Origin + W.Forward*93 + Z*98;
        if (bVolume && T<.76f)
        {
            const float R = W.bFinal ? 472.f : 344.f;
            Vapor.Card(Core-B.View*202,B.Right,R,R*.79f,1,FLinearColor(T,.14f+.79f*Ease,0),
                (W.bFinal ? 1.f : .76f)*(1-FMath::SmoothStep(.15f,.76f,T)));
        }
        const float Hot = FMath::Square(FMath::Max(0.f,1.f-T*2.35f));
        if (Hot>.002f)
        {
            B.Card(Core,B.Right,235,157,Halo,Crimson,Hot*.93f);
            B.Card(Core,B.Right,173,111,Halo,Ivory,Hot);
            const FVector FlashOrigin = Core-B.View*162;
            B.Card(FlashOrigin,B.Right,W.bFinal ? 304 : 192,130,Halo,FLinearColor(1,.098f,.054f),Hot*.68f);
            B.Card(FlashOrigin,B.Right,W.bFinal ? 119 : 82,68,Halo,FLinearColor(1,.86f,.76f),Hot*Hot);
            B.Card(FlashOrigin,B.Right*.976+B.Up*.218,369,8,Fleck,FLinearColor(1,.31f,.27f),Hot);
            B.Glint(Core,121,Hot,Ivory);
        }
        if (W.bFinal)
        {
            // Tilted shock front, dark ink returning through its incandescent rim.
            Shade = FMath::Max(Shade,.81f*(1-FMath::SmoothStep(.22f,.95f,T)));
            const FVector Tilt = B.Right*.895 - B.Up*.446;
            const FVector Origin = W.Origin+B.View*265+B.Up*231-B.Right*54;
            const float Extent = 218+Ease*676;
            B.Eclipse(Origin,Tilt,Extent,Extent*.43f,T*.61f,true,Fade,W.Origin.Z);
            // Ragged lobes break up the backlit front and drift clear of the player.
            for (int32 j=0;j<40;++j)
            {
                const float U = j*2.4f;
                const float Offset = .46f + .19f*FMath::Cos(13.1f*j);
                const FVector Drift = (Tilt*FMath::Cos(U) + (B.Up*.89+B.Right*.45)*(.45*FMath::Sin(U)))*Offset;
                const FVector P = Origin + Drift*Extent + Z*(T*T*110);
                const float Size = Extent*(.125f+.056f*FMath::Sin(17.f*j));
                if (bVolume)
                {
                    if (j%2==0) Vapor.Smoke(P,Tilt,Size*1.72f,1.55f,T,j*.618f,Fade*Ease);
                }
                else B.Card(P,Tilt,Size*1.36f,Size,Dust,Ink,Fade*.87f*Ease);
                B.Card(P,Tilt,Size*.51f,2.5f,Fleck,Ember,Fade*.68f);
            }
            for (int32 j=0;j<5;++j)
            {
                const float A = j*1.26f+.19f+T*.54f;
                const FVector Dir = B.Right*FMath::Cos(A)+B.Up*FMath::Sin(A);
                B.Bolt(Origin+Dir*(Extent*.71),Origin+Dir*(Extent*.255),j*.93f+FMath::FloorToFloat(T*8),2.8f,Fade*.71f);
            }
        }
        const float R = 105 + (W.bFinal?270:205)*Ease;
        const FVector Side = FVector::CrossProduct(Z,W.Forward);

        const int32 Count = W.bFinal ? 7 : 4;
        for (int32 L=0;L<Count;++L)
        {
            const float Sector = W.bFinal ? TWO_PI/Count : 3.6f/Count;
            const float A0 = (L-Count*.5f)*Sector - T*.33f;
            for (int32 j=0;j<=18;++j)
            {
                const float U = j/18.f;
                const float A = A0 + U*Sector*(.86f+.22f*FMath::Sin(5.f*L));
                const FVector D = W.Forward*FMath::Cos(A)+Side*FMath::Sin(A);
                const FVector P = W.Origin + Z*6 + D*(R+11*FMath::Sin(5*A+T*8)+L*3);
                const float Width = FMath::Sin(U*PI)*(47-34*T);
                B.Pair(P-D*Width,P+D*Width,U,L%3==0 ? Amber : Wash,Ember,Fade*.76f,j!=0);
            }
        }
        if (W.bFinal)
        {
            for (int32 L=0;L<6;++L)
            {
                const bool bHair = L%3!=0;
                for (int32 j=0;j<=44;++j)
                {
                    const float U = j/44.f;
                    const float A = L/3*PI + Ease*3.3f + U*3.85f + .065f*L;
                    const FVector D = W.Forward*FMath::Cos(A)+Side*FMath::Sin(A);
                    const FVector P = W.Origin + D*(131+94*Ease + U*26+9*(L%3))
                        + Z*(10+U*(135+Ease*78)+26*FMath::Sin(U*6+T*7)+L%3*9);
                    const FVector Wide = (Z*.87 + D*.49)*(FMath::Sin(U*PI)*(bHair?2.4f:39.f));
                    const float Visible = .86f + .48f*float(FVector::DotProduct(D,B.View));
                    B.Pair(P-Wide,P+Wide,U,bHair?Thread:Wash,L%2?Ember:Crimson,Fade*Visible,j!=0);
                }
            }
        }
    }

    for (int32 i=Motes.Num()-1;i>=0;--i)
    {
        FMote& M = Motes[i];
        const float T = M.Age/M.Life;
        if (T>=1) { Motes.RemoveAtSwap(i); continue; }
        const FVector P = M.P + M.V*M.Age - Z*(.5*M.Gravity*M.Age*M.Age);
        const FVector Vel = M.V - Z*(M.Gravity*M.Age);
        if (M.Layer==Halo)
        {
            B.Glint(P,M.Size*(1-.4f*T),1-T,M.Color);
        }
        else if (M.Layer==Dust)
        {
            const float Size = M.Size*(.28f+T);
            const float Opacity = FMath::Sin(T*PI);
            if (bVolume)
            {
                const FVector Drift = Z*(T*T*48) + B.Right*(T*FMath::Sin(M.Size)*22);
                Vapor.Smoke(P+Drift,B.Right,Size*1.18f,1.27f,T,M.Size*.49f,.91f*Opacity);
            }
            else B.Card(P,B.Right,Size*1.6f,Size,Dust,M.Color,.78f*Opacity);
        }
        else
        {
            const FVector Dir = (Vel-B.View*FVector::DotProduct(Vel,B.View)).GetSafeNormal(1.e-6,B.Right);
            const float Len = M.Size+float(Vel.Size())*.024f*(1-T);
            B.Card(P,Dir,Len,M.Size*(1-.48f*T),Fleck,M.Color,1-T*T);
        }
        M.Age += Dt;
    }
    B.Submit(Mesh);
    Vapor.Submit(Mesh,1);
    Mesh.SetVisibility(!B.I.IsEmpty() || !Vapor.I.IsEmpty());
    return Shade>.001f || Glow>.001f || bCharging || bDrawing || !Waves.IsEmpty() || !Motes.IsEmpty() || Samples.Num()>=2;
}

void FPoyingGuandaoFx::BuildAura(UProceduralMeshComponent& Mesh, int32 Tier)
{
    // Local vertices, rebuilt only when the combo tier changes.
    FStrokeBatch B(Mesh.GetWorld(), FVector::ForwardVector);
    const FLinearColor Hue = Tier >= 4 ? FLinearColor(.52f,.079f,.96f)
        : Tier == 2 ? FLinearColor(.04f,.42f,.67f) : Crimson;
    for (int32 k=0; k<3; ++k)
    {
        for (int32 j=0; j<=32; ++j)
        {
            const float U = j/32.f;
            const float A = k*TWO_PI/3.f + 1.98f*U;
            const FVector D(FMath::Cos(A), FMath::Sin(A), 0);
            const FVector P = D*(58+18*U) + Z*(1+9*U*U);
            const FVector W = (D*9 + Z*4)*FMath::Sin(PI*U);
            B.Pair(P-W, P+W, U, Thread, Hue, .72f, j>0);
        }
        for (int32 j=0; j<=18; ++j)
        {
            const float U = j/18.f;
            const float A = k*TWO_PI/3.f + 1.44f*U + .53f;
            const FVector D(FMath::Cos(A), FMath::Sin(A), 0);
            const FVector P = D*(45+8*U) + Z*2;
            B.Pair(P-D*3,P+D*3,U,Thread,Ember,.65f,j>0);
        }
    }
    B.Submit(Mesh);
}
