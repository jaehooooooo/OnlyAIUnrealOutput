#include "ResonanceHall.h"
#include "CornerLayout.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Misc/CommandLine.h"

namespace {
enum EFinish { Timber, Brass, Stone, Pearl, Blue, Wick, Patina, Oak, Wenge, Count };
enum EShape { Block, Rod, Globe };
const FVector Rotor(2970.,0.,374.);
const FVector Studio(0.,15000.,0.), Socket=Studio+FVector(1650.,573.,18.);
const FQuat ReliefSpindleRotation=FRotator(-4.,35.,0.).Quaternion();
float Ramp(float a,float b,float t){return FMath::SmoothStep(a,b,t);}
}

AResonanceHall::AResonanceHall(){
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("HallRoot"));
    Camera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("TravellingCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->bCaptureEveryFrame=false;Camera->bCaptureOnMovement=false;
    Camera->bAlwaysPersistRenderingState=true;
    ReliefCamera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ReliefCamera"));
    ReliefCamera->SetupAttachment(RootComponent);
    ReliefCamera->bCaptureEveryFrame=false;ReliefCamera->bCaptureOnMovement=false;
    ReliefCamera->bAlwaysPersistRenderingState=true;
    ExhibitCamera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ExhibitCamera"));
    ExhibitCamera->SetupAttachment(RootComponent);
    ExhibitCamera->bCaptureEveryFrame=false;ExhibitCamera->bCaptureOnMovement=false;
}

void AResonanceHall::Build(){
    FParse::Value(FCommandLine::Get(),TEXT("HallLight="),LightScale);
    LightScale=FMath::Clamp(LightScale,.0001f,1.f);
    Target=NewObject<UTextureRenderTarget2D>(this);
    Target->ClearColor=FLinearColor::Black;
    Target->InitCustomFormat(1440,810,PF_FloatRGBA,true);
    Target->UpdateResourceImmediate(true);
    Camera->TextureTarget=Target;
    Camera->CaptureSource=SCS_SceneColorHDR;
    Camera->ShowFlags.SetMotionBlur(false);
    Camera->ShowFlags.SetEyeAdaptation(false);
    Camera->ShowFlags.SetScreenSpaceReflections(true);
    Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
    Camera->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
    Camera->PostProcessSettings.AutoExposureMinBrightness=1.f;
    Camera->PostProcessSettings.AutoExposureMaxBrightness=1.f;
    UMaterialInterface* Master=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Press/M_Hall.M_Hall"));
    if(!Master)return;
    struct Surface{FLinearColor Color;float Metal,Rough,Glow;};
    const Surface Palette[]={
        {{.165f,.067f,.034f},.19f,.41f,.017f},{{.79f,.39f,.112f},.91f,.23f,.018f},
        {{.019f,.039f,.055f},.51f,.31f,.035f},{{.78f,.61f,.38f},.67f,.23f,.03f},
        {{.016f,.145f,.32f},.84f,.23f,.028f},{{1.f,.56f,.18f},.30f,.27f,1.18f},
        {{.043f,.109f,.102f},.69f,.36f,.024f},
        {{.161f,.088f,.046f},.14f,.48f,.015f},{{.088f,.045f,.029f},.17f,.43f,.013f}};
    for(const Surface& S:Palette){
        auto* M=UMaterialInstanceDynamic::Create(Master,this);
        M->SetVectorParameterValue(TEXT("Tint"),S.Color);
        M->SetScalarParameterValue(TEXT("Metal"),S.Metal);
        M->SetScalarParameterValue(TEXT("Rough"),S.Rough);
        M->SetScalarParameterValue(TEXT("Glow"),S.Glow);
        Finishes.Add(M);
    }
    const TCHAR* Paths[]={TEXT("/Engine/BasicShapes/Cube.Cube"),TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),TEXT("/Engine/BasicShapes/Sphere.Sphere")};
    for(const TCHAR* Path:Paths){
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path);
        for(auto M:Finishes){
            auto* C=NewObject<UInstancedStaticMeshComponent>(this);
            C->SetupAttachment(RootComponent);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetStaticMesh(Mesh);C->SetMaterial(0,M);C->SetMobility(EComponentMobility::Movable);
            C->RegisterComponent();Batches.Add(C);
        }
    }
    ReliefTarget=NewObject<UTextureRenderTarget2D>(this);
    ReliefTarget->ClearColor=FLinearColor(0,0,0,65504);
    ReliefTarget->InitCustomFormat(1440,810,PF_FloatRGBA,true);ReliefTarget->UpdateResourceImmediate(true);
    ReliefCamera->TextureTarget=ReliefTarget;ReliefCamera->CaptureSource=SCS_SceneColorSceneDepth;
    ReliefCamera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    ReliefCamera->ShowFlags.SetFog(false);ReliefCamera->ShowFlags.SetAtmosphere(false);
    ReliefCamera->ShowFlags.SetMotionBlur(false);ReliefCamera->ShowFlags.SetEyeAdaptation(false);
    ReliefCamera->FOVAngle=66.f;
    ExhibitTarget=NewObject<UTextureRenderTarget2D>(this);
    ExhibitTarget->ClearColor=FLinearColor(0,0,0,65504);
    ExhibitTarget->InitCustomFormat(1440,810,PF_FloatRGBA,true);ExhibitTarget->UpdateResourceImmediate(true);
    ExhibitCamera->SetRelativeLocation(Studio);ExhibitCamera->FOVAngle=66.f;
    ExhibitCamera->TextureTarget=ExhibitTarget;ExhibitCamera->CaptureSource=SCS_SceneColorSceneDepth;
    ExhibitCamera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    ExhibitCamera->ShowFlags.SetFog(false);ExhibitCamera->ShowFlags.SetAtmosphere(false);
    ExhibitCamera->ShowFlags.SetMotionBlur(false);ExhibitCamera->ShowFlags.SetEyeAdaptation(false);
    AssembleArchitecture();MakeVault();MakeReeds();MakeRelief();MakeSoundboards();MakeExhibit();
    auto lamp=[&](FVector P,FLinearColor Color,float Power,float Radius,bool Shadow){
        auto* L=NewObject<UPointLightComponent>(this);L->SetupAttachment(RootComponent);
        L->SetMobility(EComponentMobility::Movable);L->SetRelativeLocation(P);L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetLightColor(Color);L->SetIntensity(Power*LightScale);L->SetAttenuationRadius(Radius);
        L->SetSourceRadius(22.f);L->SetCastShadows(Shadow);L->RegisterComponent();Lamps.Add(L);
    };
    lamp({2510,-278,640},{1.f,.61f,.31f},18500,1550,true);
    lamp({3020,301,471},{.13f,.53f,1.f},22500,1350,true);
    lamp(Rotor+FVector(-207.,-226.,174.),{1.f,.72f,.36f},16300,620,true);
    lamp(Rotor+FVector(-104.,151.,-115.),{.14f,.57f,.94f},5900,495,false);
    lamp(Studio+FVector(570,-150,530),{1.f,.77f,.45f},62800,2150,true);
    lamp(Studio+FVector(980,815,210),{.21f,.67f,1.f},42500,1730,true);
    lamp(Studio+FVector(1520,100,-270),{1.f,.36f,.09f},25500,1400,false);
    lamp(Studio+FVector(450,-560,130),{.34f,.67f,1.f},10500,850,false);
    lamp({-350,-220,305},{1.f,.68f,.39f},34500,1550,true);
    lamp({380,210,190},{.29f,.65f,1.f},25300,1420,true);
    lamp({720,-25,530},{1.f,.70f,.38f},28500,1300,false);
    for(int i=0;i<7;i++){
        const int side=i%2?1:-1;
        lamp({-740.+i*558.,side*320.,195.},side>0?FLinearColor(.11f,.54f,.89f):FLinearColor(1.f,.44f,.13f),6400,910,false);
    }
    for(int i=0;i<3;i++){
        FVector P(140.+i*1110.,i%2?340.:-340.,670.);
        auto* S=NewObject<USpotLightComponent>(this);S->SetupAttachment(RootComponent);S->SetMobility(EComponentMobility::Movable);
        S->SetRelativeLocation(P);S->SetRelativeRotation((FVector(P.X+350,-P.Y*.6,25)-P).Rotation());
        S->SetIntensityUnits(ELightUnits::Candelas);S->SetIntensity(44000.f*LightScale);S->SetInnerConeAngle(9.f);
        S->SetOuterConeAngle(29.f);S->SetAttenuationRadius(1600.f);S->SetVolumetricScatteringIntensity(1.55f);
        S->SetLightColor(i%2?FLinearColor(1.f,.61f,.27f):FLinearColor(.32f,.68f,1.f));S->SetCastShadows(true);S->RegisterComponent();
        auto* Haze=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Press/M_Shaft.M_Shaft"));
        if(Haze){
            auto* Trace=NewObject<UStaticMeshComponent>(this);
            Trace->SetupAttachment(RootComponent);Trace->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Trace->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone")));
            auto* Air=UMaterialInstanceDynamic::Create(Haze,this);
            const FVector End(P.X+350.,-P.Y*.6,15.);
            Air->SetVectorParameterValue(TEXT("Source"),FLinearColor(P.X,P.Y,P.Z));
            Air->SetScalarParameterValue(TEXT("LengthCm"),(End-P).Length());
            Air->SetVectorParameterValue(TEXT("Tint"),i%2?FLinearColor(1.f,.54f,.16f):FLinearColor(.15f,.52f,.86f));
            Trace->SetMaterial(0,Air);Trace->SetCastShadow(false);
            Trace->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(P-End).ToQuat(),(P+End)*.5,FVector(1.95,1.95,(P-End).Length()/100.)));
            Trace->RegisterComponent();
        }
    }
    auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
    Fog->SetupAttachment(RootComponent);Fog->SetRelativeLocation({0,0,-90});
    Fog->SetFogDensity(.009f);Fog->SetFogHeightFalloff(.17f);Fog->SetFogMaxOpacity(.34f);
    Fog->SetFogInscatteringColor({.055f,.11f,.16f});Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogDistance(6200.f);Fog->SetVolumetricFogExtinctionScale(.46f);
    Fog->RegisterComponent();
}

void AResonanceHall::Box(int F,FVector P,FVector D,FQuat R){
    Batches[F]->AddInstance(FTransform(R,P,D/100.));
}
void AResonanceHall::Beam(int F,FVector A,FVector B,float W,float D,bool Round){
    FVector Axis=B-A;
    FVector Ref=FMath::Abs(Axis.GetSafeNormal().X)<.94?FVector::ForwardVector:FVector::RightVector;
    FQuat R=FRotationMatrix::MakeFromZX(Axis,Ref).ToQuat();
    Batches[(Round?Rod:Block)*Count+F]->AddInstance(FTransform(R,(A+B)*.5,FVector(W,D,Axis.Length())/100.));
}
void AResonanceHall::Ball(int F,FVector P,FVector Diameters){
    Batches[Globe*Count+F]->AddInstance(FTransform(FQuat::Identity,P,Diameters/100.));
}

void AResonanceHall::AssembleArchitecture(){
    // Two perforated music stands hinge apart at the first arch. The camera subsequently passes between them.
    for(int side:{-1,1}){
        auto* hinge=NewObject<USceneComponent>(this);
        hinge->SetupAttachment(RootComponent);hinge->SetMobility(EComponentMobility::Movable);
        hinge->SetRelativeLocation({665.,side*249.,37.});hinge->RegisterComponent();Gates.Add(hinge);
        auto ribs=[&](int finish){
            auto* mesh=NewObject<UInstancedStaticMeshComponent>(this);
            mesh->SetupAttachment(hinge);mesh->SetMobility(EComponentMobility::Movable);
            mesh->SetStaticMesh(Batches[Rod*Count+finish]->GetStaticMesh());mesh->SetMaterial(0,Finishes[finish]);
            mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);mesh->RegisterComponent();return mesh;
        };
        auto* gold=ribs(Brass);auto* enamel=ribs(side==1?Blue:Patina);auto* edge=ribs(Pearl);
        auto slat=[](UInstancedStaticMeshComponent* mesh,FVector a,FVector b,double width,double depth){
            mesh->AddInstance(FTransform(FRotationMatrix::MakeFromZX(b-a,FVector::ForwardVector).ToQuat(),(a+b)*.5,FVector(depth,width,(b-a).Length())/100.));
        };
        for(int n=0;n<17;n++){
            const double f=n/16.,y=-side*(5.+239.*f);
            const double h=210.+155.*FMath::Sin(2.65*f+.09);
            slat(enamel,{0,y,12.+40.*f},{0,y,h},8.,10.);
            slat(gold,{-6.,y,12.+40.*f},{-6.,y,h},2.3,2.3);
            slat(edge,{0,y,h-3.},{0,y,h+2.},9.2,11.);
            if(n<16){
                const double lift=17.*FMath::Sin(f*2.7);
                for(double z:{72.,164.})slat(gold,{0,y,z+lift},{0,y-side*15.,z+lift+1.8},3.,3.);
            }
        }
        slat(gold,{0,0,0},{0,0,339.},12.,12.);
    }
    Box(Stone,{990,0,-23},{5090,1370,42});
    for(int k=-2;k<=15;k++){
        double x=-690.+k*277.;
        for(int side:{-1,1}){
            for(int row=0;row<4;row++){
                double y=side*(270.+row*95.),z=20.+row*42.;
                Box(row%2?Stone:Timber,{x,y,z*.5},{273.,93.,z});
                Box(Brass,{x,y-side*43.,z+1.},{272.,2.4,2.});
                // Rows of rounded sound boxes double as seats and reflection baffles.
                for(int seat=0;seat<3;seat++){
                    const double sx=x-83.+seat*82.;
                    Ball(row%2?Patina:Timber,{sx,y,z+8.},{65.,36.,13.});
                    Box(Timber,{sx+20.,y,z+25.},{7.,44.,39.},FQuat(FVector::RightVector,-.14));
                    Beam(Brass,{sx-18.,y-side*19.,z},{sx+17.,y-side*19.,z+21.},2.4,2.4,true);
                }
            }
            for(int p=0;p<4;p++){
                double z=176.+135.*(.5+.5*FMath::Cos(k*.7+p*.41));
                FVector foot(x+p*34.-50.,side*(568.+p*8.),138.);
                Beam(p%2?Patina:Brass,foot,foot+FVector(0,0,z),12.f,12.f,true);
                Beam(Pearl,foot+FVector(0,0,z-4.),foot+FVector(0,0,z+2.),14.f,14.f,true);
            }
        }
        for(int j=-2;j<=2;j++)Box(j%2?Stone:Patina,{x,j*86.,-.4},{271.,84.,2.});
        Box(Brass,{x,0,1.},{1.4,440,1.});
    }
    // The ribs have a second, offset inner lip. Camera travel exposes the depth between them.
    for(int i=0;i<15;i++){
        const double x=-790.+i*285.;
        const double wide=446.+42.*FMath::Sin(i*.37),high=521.+51.*FMath::Sin(i*.43);
        auto arch=[&](double a,double inset,double dx){return FVector(x+dx+21.*FMath::Sin(2.*a+i*.21),wide*inset*FMath::Cos(a),151.+high*inset*FMath::Sin(a));};
        for(int j=0;j<24;j++){
            const double a=PI*j/24.,z=PI*(j+1)/24.;
            Beam(Timber,arch(a,1.,0.),arch(z,1.,0.),37.,31.);
            Beam(Brass,arch(a,.964,-19.),arch(z,.964,-19.),5.2f,5.2f,true);
            Beam(Patina,arch(a,1.08,16.),arch(z,1.08,16.),13.,8.);
            if(j%3==0)Beam(Pearl,arch(a,.961,-18.),arch(a,1.09,16.),4.,4.,true);
        }
        for(int side:{-1,1}){
            Box(Timber,{x,side*wide,76.},{38.,39.,152.});
            Box(Brass,{x-20.,side*(wide-17.),76.},{4.,6.,152.});
            Ball(Wick,{x-22.,side*(wide-14.),153.},FVector(9.));
            Beam(Brass,{x,side*wide,414.},{x+266.,side*(wide-60.),575.},3.,3.,true);
            auto* Louver=NewObject<UStaticMeshComponent>(this);
            Louver->SetupAttachment(RootComponent);Louver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Louver->SetStaticMesh(Batches[Block*Count+Timber]->GetStaticMesh());
            Louver->SetRelativeLocation({x+100.,side*(wide-38.),414.+47.*FMath::Cos(i*.65)});
            Louver->SetRelativeScale3D({1.88,.062,1.03});
            Louver->SetMaterial(0,Finishes[i%3?Patina:Timber]);Louver->RegisterComponent();Shutters.Add(Louver);
        }
    }
    // Continuous strings converge towards the suspended soundboard.
    for(int j=-9;j<=9;j++){
        double y=j*29.;
        Beam(j%4?Brass:Pearl,{-1400.,y*1.52,555.+.0015*y*y},{3440.,y*.77,560.+.002*y*y},1.9f,1.9f,true);
    }
    Box(Stone,{3480,0,350},{68.,1390.,850.});
    for(int i=-17;i<=17;i++){
        double y=i*27.,height=217.+358.*FMath::Pow(FMath::Abs(i)/17.,.68)+51.*FMath::Cos(i*.71);
        Beam(i%3?Brass:Patina,{3360,y,35.},{3360,y,height},17.,17.,true);
        Ball(Pearl,{3360,y,height},{17.,17.,10.});
    }
    for(int j=0;j<4;j++){
        const double r=126.+j*43.;
        for(int i=0;i<96;i++){
            double a=2.*PI*i/96.,c=2.*PI*(i+1)/96.;
            FVector O(3220.+j*8.,0.,Rotor.Z);
            Beam(j==2?Wick:Brass,O+FVector(0,r*FMath::Cos(a),r*FMath::Sin(a)),O+FVector(0,r*FMath::Cos(c),r*FMath::Sin(c)),j==2?2.8:5.,j==2?2.8:5.,true);
        }
    }
    Beam(Patina,Rotor-FVector(32,0,0),Rotor-FVector(57,0,0),75.,75.,true);
    Beam(Brass,Rotor-FVector(57,0,0),Rotor-FVector(62,0,0),65.,65.,true);
    Beam(Stone,Rotor-FVector(62,0,0),Rotor-FVector(65,0,0),56.,56.,true);
    Ball(Blue,Rotor-FVector(65,0,0),FVector(23.,36.,36.));
    for(int pin=0;pin<18;pin++){
        const double a=2.*UE_DOUBLE_PI*pin/18.;
        Ball(pin%3?Pearl:Wick,Rotor+FVector(-62.,29.8*FMath::Cos(a),29.8*FMath::Sin(a)),FVector(3.4));
    }
    for(int j=0;j<3;j++){
        const FQuat turn(FVector::UpVector,.45+j*.35);
        for(int i=0;i<64;i++){
            auto rim=[&](double a){return Rotor+turn.RotateVector(FVector(0,(56.+j*8.)*FMath::Cos(a),(56.+j*8.)*FMath::Sin(a)));};
            Beam(j==1?Wick:Brass,rim(2*PI*i/64.),rim(2*PI*(i+1)/64.),2.8,2.8,true);
        }
    }
    // Fixed motes are spatial references: the moving camera gives them real parallax.
    FRandomStream rng(29199);
    for(int i=0;i<380;i++){
        const FVector P(rng.FRandRange(-850,3300),rng.FRandRange(-475,475),rng.FRandRange(50,660));
        const float size=rng.FRandRange(.55f,2.55f);Ball(i%5?Pearl:Wick,P,FVector(size));
    }
}

void AResonanceHall::MakeReeds(){
    // A closed, rolled cross section with a tapered spine and ribbed shoulders.
    constexpr int Rows=35,Sides=18;
    TArray<FVector> vertices,normals;TArray<int32> indices;TArray<FVector2D> uv;
    for(int r=0;r<=Rows;r++){
        const double t=double(r)/Rows;
        const double width=2.+46.*FMath::Pow(FMath::Max(0.,FMath::Sin(UE_DOUBLE_PI*t)),.76);
        for(int j=0;j<Sides;j++){
            double a=2.*PI*j/Sides, c=FMath::Cos(a),s=FMath::Sin(a);
            double x=70.*t*t-40.*FMath::Sin(PI*t)+width*(.34*c*c+.16*s+.035*FMath::Cos(5.*a+3.*t));
            double y=28.*FMath::Sin(PI*t)+36.*t*t+width*c;
            vertices.Add({x,y,20.+217.*t});uv.Add({double(j)/Sides,t});
        }
    }
    normals.Init(FVector::ZeroVector,vertices.Num());
    auto triangle=[&](int a,int b,int c){
        indices.Append({a,b,c});
        FVector n=FVector::CrossProduct(vertices[c]-vertices[a],vertices[b]-vertices[a]);
        normals[a]+=n;normals[b]+=n;normals[c]+=n;
    };
    for(int r=0;r<Rows;r++)for(int j=0;j<Sides;j++){
        int a=r*Sides+j,b=r*Sides+(j+1)%Sides,c=a+Sides,d=b+Sides;
        triangle(a,b,c);triangle(b,d,c);
    }
    for(auto& n:normals)n.Normalize();
    for(int i=0;i<32;i++){
        auto* blade=NewObject<UProceduralMeshComponent>(this);
        blade->SetupAttachment(RootComponent);blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        blade->SetMobility(EComponentMobility::Movable);
        blade->CreateMeshSection_LinearColor(0,vertices,indices,normals,uv,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);
        blade->SetMaterial(0,Finishes[i<19?(i%4==0?Pearl:Brass):(i%3==0?Patina:Blue)]);
        blade->SetCastShadow(true);blade->RegisterComponent();Reeds.Add(blade);
        ReliefCamera->ShowOnlyComponent(blade);Camera->HideComponent(blade);
        // Three soldered wires stand proud of the rolled sheet and catch the light at grazing angles.
        auto* wires=NewObject<UInstancedStaticMeshComponent>(this);
        wires->SetupAttachment(blade);wires->SetMobility(EComponentMobility::Movable);
        wires->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        wires->SetStaticMesh(Batches[Rod*Count+Brass]->GetStaticMesh());
        wires->SetMaterial(0,Finishes[i<19?Pearl:Brass]);wires->RegisterComponent();
        ReliefCamera->ShowOnlyComponent(wires);Camera->HideComponent(wires);
        auto wirePoint=[](double t,double u){
            const double arch=FMath::Max(0.,FMath::Sin(UE_DOUBLE_PI*t));
            const double w=2.+46.*FMath::Pow(arch,.76);
            return FVector(70.*t*t-40.*arch+w*(.34*u*u-.16*FMath::Sqrt(1.-u*u))-1.,
                           28.*arch+36.*t*t+w*u,20.+217.*t);
        };
        for(double u:{-.81,0.,.81}){
            for(int segment=0;segment<14;segment++){
                FVector a=wirePoint(segment/14.,u),b=wirePoint((segment+1)/14.,u);
                const double diameter=u==0.?2.65:1.55;
                wires->AddInstance(FTransform(FRotationMatrix::MakeFromZ(b-a).ToQuat(),(a+b)*.5,
                                               FVector(diameter,diameter,(b-a).Length()+.5)/100.));
            }
        }
    }
    for(int i=0;i<10;i++){
        auto* leaf=NewObject<UProceduralMeshComponent>(this);leaf->SetupAttachment(RootComponent);
        leaf->SetMobility(EComponentMobility::Movable);leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        leaf->CreateMeshSection_LinearColor(0,vertices,indices,normals,uv,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);
        leaf->SetMaterial(0,Finishes[i%4==0?Blue:(i%3?Pearl:Brass)]);leaf->RegisterComponent();
        FlyingLeaves.Add(leaf);ReliefCamera->ShowOnlyComponent(leaf);Camera->HideComponent(leaf);
    }
}

void AResonanceHall::MakeRelief(){
    // Six brass stations open along an oblique physical axis. The mounts, piston rods and corolla
    // are rendered together, supplying self-occlusion as the head clears the wall.
    for(int k=0;k<6;k++){
        auto* station=NewObject<USceneComponent>(this);station->SetupAttachment(RootComponent);
        station->SetMobility(EComponentMobility::Movable);station->RegisterComponent();Collars.Add(station);
        const double radius=k==0?136.:(k==5?61.:103.-k*8.);
        auto group=[&](int finish,int shape){
            auto* m=NewObject<UInstancedStaticMeshComponent>(this);m->SetupAttachment(station);
            m->SetMobility(EComponentMobility::Movable);m->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            m->SetStaticMesh(Batches[shape*Count+finish]->GetStaticMesh());m->SetMaterial(0,Finishes[finish]);m->RegisterComponent();
            ReliefCamera->ShowOnlyComponent(m);Camera->HideComponent(m);return m;
        };
        auto* brass=group(Brass,Rod);auto* blue=group(k==5?Blue:Patina,Rod);auto* pins=group(Pearl,Globe);
        auto cylinder=[](UInstancedStaticMeshComponent* m,FVector a,FVector b,double d){
            m->AddInstance(FTransform(FRotationMatrix::MakeFromZ(b-a).ToQuat(),(a+b)*.5,FVector(d,d,(b-a).Length())/100.));
        };
        for(int n=0;n<64;n++){
            auto rim=[&](int i,double r,double x){double a=UE_DOUBLE_PI*2*i/64.;return FVector(x,r*FMath::Cos(a),r*FMath::Sin(a));};
            cylinder(brass,rim(n,radius,0),rim(n+1,radius,0),k==0?10.:7.);
            cylinder(blue,rim(n,radius*.91,-5),rim(n+1,radius*.91,-5),5.);
            if(n%8==0){
                cylinder(brass,rim(n,radius*.29,7),rim(n,radius*.93,0),6.);
                pins->AddInstance(FTransform(FQuat::Identity,rim(n,radius,-4),FVector(.085)));
            }
        }
        cylinder(blue,{7,0,0},{-8,0,0},radius*.71);
        if(k==5){
            cylinder(brass,{-8,0,0},{-16,0,0},43.);
            pins->AddInstance(FTransform(FQuat::Identity,{-16,0,0},{.23,.33,.33}));
        }
    }
    for(int n=0;n<6;n++){
        auto* rod=NewObject<UStaticMeshComponent>(this);rod->SetupAttachment(RootComponent);
        rod->SetMobility(EComponentMobility::Movable);rod->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        rod->SetStaticMesh(Batches[Rod*Count+Brass]->GetStaticMesh());rod->SetMaterial(0,Finishes[n%2?Brass:Pearl]);
        rod->RegisterComponent();Pistons.Add(rod);ReliefCamera->ShowOnlyComponent(rod);Camera->HideComponent(rod);
    }
}

void AResonanceHall::MakeVault(){
    // The room has a continuous shell even where no arch, exhibit or instrument crosses the view.
    constexpr int Sectors=22;
    for(int bay=0;bay<15;bay++){
        const double x=-1250.+bay*321.;
        for(int j=0;j<Sectors;j++){
            auto arc=[](double angle){return FVector(0,638.*FMath::Cos(angle),145.+616.*FMath::Sin(angle));};
            const FVector a=arc(UE_DOUBLE_PI*j/Sectors),b=arc(UE_DOUBLE_PI*(j+1)/Sectors);
            const FQuat orient=FRotationMatrix::MakeFromXY(FVector::ForwardVector,b-a).ToQuat();
            const FVector centre=FVector(x,0,0)+(a+b)*.5;
            Box((j>7&&j<15)?Timber:((j+bay)%5?Stone:Patina),centre,{323.,(b-a).Length()+2.,13.},orient);
            Box(Brass,centre+orient.RotateVector({0.,0.,8.}),{317.,2.8,4.},orient);
            for(double end:{-145.,145.}){
                Box(Timber,centre+orient.RotateVector({end,0.,10.}),{16.,(b-a).Length(),13.},orient);
            }
        }
        for(int side:{-1,1}){
            Box(Timber,{x,side*636.,68.},{323.,19.,154.});
            Box(Brass,{x,side*626.,101.},{313.,3.,5.});
            Box(Brass,{x,side*242.,1.5},{320.,3.,1.7});
            Box(Pearl,{x,side*251.,1.7},{238.,1.4,1.3});
        }
        // Alternate the orientation of small groups of staves in a basket-weave parquet.
        for(int xi=0;xi<4;xi++)for(int yi=0;yi<6;yi++)for(int slat=0;slat<4;slat++){
            const bool turn=((xi+yi+bay)%2)!=0;
            const double shift=(slat-1.5)*20.;
            const int woods[]={Timber,Oak,Timber,Wenge,Oak,Timber,Oak};
            const int wood=woods[(xi*5+yi*3+slat+bay*2)%7];
            const FVector p(x+(xi-1.5)*80.25+(turn?shift:0.),(yi-2.5)*80.+(turn?0.:shift),-.5);
            Box(wood,p,turn?FVector(19.4,79.3,2.6):FVector(79.7,19.4,2.6));
        }
    }
    Box(Stone,{3490.,0.,358.},{40.,1290.,720.});
    for(int i=-8;i<=8;i++){
        const double z=330.+110.*FMath::Cos(i*.33);
        Beam(i%3?Brass:Patina,{3460.,i*67.,21.},{3460.,i*67.,z+198.},18.,24.,true);
    }
}

void AResonanceHall::MakeExhibit(){
    // Lift the measured quadrilateral into a single physical plane. Linear combinations of these
    // three 3D points give exactly the projective registration of the real print at all four corners.
    const auto pts=CornerLayout::Print();
    const auto d=pts[1]-pts[2],e=pts[3]-pts[2],s=pts[0]-pts[1]+pts[2]-pts[3];
    const double det=FVector2D::CrossProduct(d,e),u=FVector2D::CrossProduct(s,e)/det,v=FVector2D::CrossProduct(d,s)/det;
    const double tanHalf=FMath::Tan(FMath::DegreesToRadians(33.));
    auto project=[&](FVector2D p,double z){return Studio+FVector(z,(p.X-.5)*2.*tanHalf*z,(.5-p.Y)*2.*tanHalf*z*9./16.);};
    const FVector a=project(pts[0],1210.),across=project(pts[1],1210.*(1.+u))-a,down=project(pts[3],1210.*(1.+v))-a;
    const FVector normal=FVector::CrossProduct(across,down).GetSafeNormal();
    auto point=[&](double x,double y,double proud){return a+x*across+y*down+normal*proud;};
    auto* mesh=NewObject<UProceduralMeshComponent>(this);mesh->SetupAttachment(RootComponent);
    mesh->SetMobility(EComponentMobility::Movable);mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    struct FFace{TArray<FVector>P,N;TArray<int32>I;TArray<FVector2D>Tex;};
    FFace skins[Count];
    auto face=[&](int kind,FVector p,FVector q,FVector r,FVector f){
        auto& m=skins[kind];int k=m.P.Num();m.P.Append({p,q,r,f});m.I.Append({k,k+1,k+2,k,k+2,k+3});
        FVector n=FVector::CrossProduct(q-p,f-p).GetSafeNormal();
        for(int i=0;i<4;i++)m.N.Add(n);
        m.Tex.Append({{0,0},{1,0},{1,1},{0,1}});
    };
    auto loop=[&](double l,double t,double r,double b,double depth){
        return TArray<FVector>{point(l,t,depth),point(r,t,depth),point(r,b,depth),point(l,b,depth)};
    };
    auto connect=[&](int k,const TArray<FVector>& outer,const TArray<FVector>& inner){
        for(int i=0;i<4;i++){int j=(i+1)%4;face(k,outer[i],outer[j],inner[j],inner[i]);}
    };
    auto block=[&](int k,double l,double t,double r,double b,double front,double back){
        auto p=loop(l,t,r,b,front),q=loop(l,t,r,b,back);
        face(k,p[0],p[1],p[2],p[3]);connect(k,p,q);face(k,q[3],q[2],q[1],q[0]);
    };
    block(Stone,-.108,-.104,1.108,1.108,0.,-17.);
    auto last=loop(-.108,-.104,1.108,1.108,0.);
    auto step=[&](int kind,double margin,double depth){
        auto in=loop(-margin,-margin,1.+margin,1.+margin,depth);connect(kind,last,in);last=in;
    };
    step(Brass,.100,4.6);step(Timber,.086,8.4);step(Timber,.064,3.7);step(Brass,.059,4.8);
    step(Stone,.018,2.1);step(Pearl,.013,3.2);step(Timber,0.,0.);
    for(double leg:{.05,.87}){
        block(Timber,leg,1.080,leg+.075,1.275,-9.,-24.);
        block(Brass,leg+.009,1.085,leg+.019,1.260,-6.,-9.);
    }
    block(Timber,-.089,1.238,1.092,1.285,4.,-38.);
    block(Brass,-.092,1.234,1.095,1.246,6.,-36.);
    block(Stone,-.116,1.281,1.123,1.311,11.,-43.);
    for(int k=0;k<Count;k++)if(!skins[k].P.IsEmpty()){
        auto& m=skins[k];mesh->CreateMeshSection_LinearColor(k,m.P,m.I,m.N,m.Tex,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);mesh->SetMaterial(k,Finishes[k]);
    }
    mesh->RegisterComponent();ExhibitCamera->ShowOnlyComponent(mesh);ReliefCamera->HideComponent(mesh);Camera->HideComponent(mesh);
}

void AResonanceHall::MakeSoundboards(){
    // A carved, slatted reflector. The spaces between ribs are actual openings; the sidewalls
    // expose both the thickness of the timber and the blue enamel set into its reverse.
    auto face=[](double s,double v,double back){
        const double bow=FMath::Sqrt(FMath::Max(0.,1.-s*s));
        const double width=5.+30.*bow;
        return FVector(55.*s-41.*bow*bow+width*(.72*v*v+.19*v)+back,
                       100.*s+8.*v*bow,22.*bow-26.*s+width*v);
    };
    struct FSkin {
        TArray<FVector> P,N;
        TArray<int32> I;
        TArray<FVector2D> UV;
        void Quad(FVector a,FVector b,FVector c,FVector d){
            int base=P.Num();P.Append({a,b,c,d});I.Append({base,base+1,base+2,base,base+2,base+3});
            FVector normal=FVector::CrossProduct(d-a,b-a).GetSafeNormal();
            for(int i=0;i<4;i++)N.Add(normal);
            UV.Append({{0,0},{1,0},{1,1},{0,1}});
        }
    } wood,edge,enamel;
    auto panel=[&](double s0,double s1,double v0,double v1,bool trim){
        // Curve each broad surface in both directions, then close its four cut edges.
        const int ns=FMath::Max(2,FMath::CeilToInt((s1-s0)*18.)),nv=6;
        for(int i=0;i<ns;i++)for(int j=0;j<nv;j++){
            double s=FMath::Lerp(s0,s1,double(i)/ns),z=FMath::Lerp(s0,s1,double(i+1)/ns);
            double v=FMath::Lerp(v0,v1,double(j)/nv),w=FMath::Lerp(v0,v1,double(j+1)/nv);
            FVector a=face(s,v,0),b=face(z,v,0),c=face(z,w,0),d=face(s,w,0);
            const FVector thickness(5.4,0,-1.);
            (trim?edge:wood).Quad(a,b,c,d);
            enamel.Quad(d+thickness,c+thickness,b+thickness,a+thickness);
            if(i==0)edge.Quad(a,d,d+thickness,a+thickness);
            if(i==ns-1)edge.Quad(c,b,b+thickness,c+thickness);
            if(j==0)edge.Quad(b,a,a+thickness,b+thickness);
            if(j==nv-1)edge.Quad(d,c,c+thickness,d+thickness);
        }
    };
    panel(-1.,1.,-.99,-.91,true);panel(-1.,1.,.91,.99,true);
    for(int k=0;k<13;k++){
        const double s=-1.+k*2./13.;
        panel(s+.012,s+2./13.-.010,-.91,.91,false);
    }
    for(int i=0;i<8;i++){
        auto* m=NewObject<UProceduralMeshComponent>(this);m->SetupAttachment(RootComponent);
        m->SetMobility(EComponentMobility::Movable);m->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FSkin* sections[]={&wood,&edge,&enamel};int finish[]={i%3==1?Patina:Timber,Brass,Blue};
        for(int j=0;j<3;j++){
            auto& s=*sections[j];m->CreateMeshSection_LinearColor(j,s.P,s.I,s.N,s.UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);
            m->SetMaterial(j,Finishes[finish[j]]);
        }
        m->RegisterComponent();Soundboards.Add(m);ReliefCamera->ShowOnlyComponent(m);Camera->HideComponent(m);
    }
}

void AResonanceHall::Perform(float t,float held,float release,float force,float memory){
    if(!Target||Reeds.IsEmpty()||t<.3f||t>=59.95f)return;
    float travel=Ramp(10.f,51.f,t),open=Ramp(29.f,48.f,t);
    const float separation=Ramp(39.f,48.f,t)*(1.f-Ramp(51.f,56.7f,t));
    float age=t-release;
    float wave=(release>=0 && age>=0 && age<5)?force:0;
    float ring=wave*FMath::Exp(-age*1.1f)*FMath::Sin(6.3f*age);
    double camX=-615.+198.*travel+16.*separation;
    double camY=54.+29.*FMath::Sin(travel*PI*1.63)-15.*separation;
    double camZ=166.+18.*travel-7.*separation;
    FVector eye(camX,camY,camZ);
    FRotator framing(6.1-.7*travel,-15.6+1.2*travel,0.);
    Camera->SetRelativeLocation(eye);Camera->SetRelativeRotation(framing);
    Camera->FOVAngle=78.f-.45f*held;
    const double emerge=Ramp(9.,44.,t)*(1.-Ramp(53.,59.,t));
    const double reach=38.+emerge*(710.+held*65.+64.*ring+25.*FMath::Sin(t*.53));
    const FVector head=Socket+ReliefSpindleRotation.RotateVector(FVector(-reach,0,0));
    const double sway=FMath::Sin(t*.165)*emerge;
    ReliefCamera->SetRelativeLocation(Studio+FVector(0,26.*sway,9.*FMath::Sin(t*.21)*emerge));
    ReliefCamera->SetRelativeRotation(FRotator(0.,-.55*sway,0.));
    for(int i=0;i<Soundboards.Num();i++){
        const bool lower=i>=6;
        const int n=lower?i-6:i;
        const double depth=lower?480.+n*350.:520.+n*153.;
        const double x=lower?-.003+.158*n:.028+.125*n-.0053*n*n;
        const double y=lower?.959+.040*n:.069+.016*n;
        const double span=lower?.255-.065*n:.255-.025*n;
        const double fold=Ramp(11.+n*1.26,27.+n*.94,t)*(1.-Ramp(52.7,59.2,t));
        const double dip=(lower?-1.:1.)*(.105*fold+.008*FMath::Sin(t*.22+n)*fold);
        const FVector mount=Studio+FVector(depth,(x-.5)*depth*1.2988,(.5-y-dip)*depth*.7306);
        const double size=span*depth*1.2988/200.*fold+.00001;
        const double tilt=(lower?-1.:1.)*(71.-54.*fold+n*2.1+held*6.+ring*6.);
        Soundboards[i]->SetRelativeTransform(FTransform(FRotator(tilt,3.+n*1.9,lower?156.+4.*n:-10.+n*2.6).Quaternion(),mount,FVector(size)));
    }
    for(int k=0;k<Collars.Num();k++){
        const double f=k/5.;
        Collars[k]->SetRelativeTransform(FTransform(ReliefSpindleRotation*FQuat(FVector::ForwardVector,.20*FMath::Sin(t*.41+f)*f),
            Socket+ReliefSpindleRotation.RotateVector(FVector(-reach*f,0,0))));
    }
    for(int i=0;i<Pistons.Num();i++){
        const double a=i*UE_DOUBLE_PI/3., c=FMath::Cos(a),s=FMath::Sin(a);
        const auto start=Socket+ReliefSpindleRotation.RotateVector(FVector(-5,88*c,88*s));
        const auto end=head+ReliefSpindleRotation.RotateVector(FVector(9,45*c,45*s));
        Pistons[i]->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(end-start).ToQuat(),(start+end)*.5,FVector(8,8,(end-start).Length())/100.));
    }
    // Foreground seed hulls drift at three distinct physical distances; camera sway gives them real parallax.
    for(int i=0;i<FlyingLeaves.Num();i++){
        const double offset=i*.61803398875;
        const double phase=FMath::Frac(.033*t+offset);
        const double dep=430.+(i%3)*155.+95.*FMath::Cos(phase*2.*UE_DOUBLE_PI);
        const double x=FMath::Frac(offset+.10)+.052*FMath::Sin(phase*2.*UE_DOUBLE_PI+i);
        const double y=-.16+1.37*phase;
        const double launch=Ramp(23.+i*.83,31.+i*.83,t)*(1.-Ramp(52.,58.6,t));
        const double size=(.16+.043*(i%3))*launch+1.e-4;
        const FVector pos=Studio+FVector(dep,(x-.5)*dep*1.2988,(.5-y)*dep*.7306);
        FlyingLeaves[i]->SetRelativeTransform(FTransform(FRotator(37.+i*17.+phase*210.,i*31.+t*2.3,i*67.+phase*140.).Quaternion(),pos,FVector(size)));
    }
    for(int i=0;i<Gates.Num();i++){
        const double opening=Ramp(10.f+i*.82f,22.f+i*.65f,t);
        Gates[i]->SetRelativeRotation(FRotator(0.,(i?1.:-1.)*(4.+opening*83.+held*2.),0.));
    }
    for(int i=0;i<Reeds.Num();i++){
        bool inner=i>=19;int n=inner?13:19,j=inner?i-19:i;
        double angle=2.*PI*j/n+(inner?-.31:.19)+t*(inner?-.029:.016);
        double tilt=(inner?-1.14:-1.0)+(inner?.85:1.0)*open+
                    .39*held+.16*ring+.11*FMath::Sin(angle*3.+t*.36);
        tilt+=separation*(inner?-.30:.65)*(.72+.28*FMath::Sin(angle*2.+t*.13));
        FQuat radial(FVector::ForwardVector,angle),lean(FVector::RightVector,tilt);
        const double setback=(inner?-20.:9.)+separation*(inner?-112.:60.);
        const double unfurl=.35+.65*Ramp(9.,31.,t);
        FVector base=head+ReliefSpindleRotation.RotateVector(FVector(setback*unfurl,0,0)+radial.RotateVector(FVector(0,0,(inner?23.:36.)+separation*(inner?6.:25.)))*unfurl);
        double scale=(inner?.68:1.)*unfurl;
        Reeds[i]->SetRelativeTransform(FTransform(ReliefSpindleRotation*radial*lean,base,FVector(scale,scale*(1.+.10*memory),scale)));
    }
    for(auto M:Finishes){
        M->SetScalarParameterValue(TEXT("Beat"),wave);
        M->SetScalarParameterValue(TEXT("Front"),float(camX-150.+age*1300.));
    }
    for(int i=0;i<Shutters.Num();i++){
        const double side=i%2?1.:-1.;
        const double pulse=wave*FMath::Exp(-FMath::Abs(Shutters[i]->GetRelativeLocation().X-(camX-150.+age*1300.))*.004);
        Shutters[i]->SetRelativeRotation(FRotator(-8.+10.*FMath::Sin(i*.17),side*(8.+9.*FMath::Sin(i*.39)),side*(13.+held*33.+pulse*25.)));
    }
    Lamps[0]->SetIntensity((15500.f+11500.f*open+8000.f*held)*LightScale);
    Lamps[1]->SetIntensity((21000.f+12500.f*open+6000.f*FMath::Abs(ring))*LightScale);
    // A chord passes through the side bays. The fixed picture and the moving mobile
    // share a room whose sidelights answer at different distances down the aisle.
    constexpr float Chords[]={46.2f,49.25f,52.35f,55.40f,58.0f};
    for(int i=0;i<7;i++){
        float echo=0.;
        for(float beat:Chords){
            const float since=t-beat-i*.105f;
            if(since>=0.f)echo=FMath::Max(echo,FMath::Exp(-since*2.2f));
        }
        const float contact=t-release-i*.13f;
        if(release>=0.f&&contact>=0.f)echo=FMath::Max(echo,force*FMath::Exp(-contact*1.5f));
        Lamps[11+i]->SetIntensity((3800.f+1450.f*(1.f+FMath::Sin(t*.31f-i*.89f))+9000.f*echo)*LightScale);
    }
    Camera->CaptureScene();
    ReliefCamera->CaptureScene();
    if(!ExhibitCaptured){ExhibitCamera->CaptureScene();ExhibitCaptured=true;}
}
