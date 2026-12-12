#include "ResonanceHall.h"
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
enum EFinish { Timber, Brass, Stone, Pearl, Blue, Wick, Patina, Count };
enum EShape { Block, Rod, Globe };
const FVector Rotor(2970.,0.,374.);
float Ramp(float a,float b,float t){return FMath::SmoothStep(a,b,t);}
}

AResonanceHall::AResonanceHall(){
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("HallRoot"));
    Camera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("TravellingCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->bCaptureEveryFrame=false;Camera->bCaptureOnMovement=false;
    Camera->bAlwaysPersistRenderingState=true;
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
        {{.235f,.064f,.024f},.19f,.33f,.017f},{{.79f,.39f,.112f},.91f,.23f,.018f},
        {{.022f,.057f,.076f},.51f,.24f,.035f},{{.78f,.61f,.38f},.67f,.23f,.03f},
        {{.016f,.145f,.32f},.84f,.23f,.028f},{{1.f,.56f,.18f},.30f,.27f,1.18f},
        {{.07f,.24f,.207f},.69f,.36f,.024f}};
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
    AssembleArchitecture();MakeReeds();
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
        hinge->SetRelativeLocation({-710.,side*249.,37.});hinge->RegisterComponent();Gates.Add(hinge);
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
        // Three soldered wires stand proud of the rolled sheet and catch the light at grazing angles.
        auto* wires=NewObject<UInstancedStaticMeshComponent>(this);
        wires->SetupAttachment(blade);wires->SetMobility(EComponentMobility::Movable);
        wires->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        wires->SetStaticMesh(Batches[Rod*Count+Brass]->GetStaticMesh());
        wires->SetMaterial(0,Finishes[i<19?Pearl:Brass]);wires->RegisterComponent();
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
}

void AResonanceHall::Perform(float t,float held,float release,float force,float memory){
    if(!Target||Reeds.IsEmpty()||t<.3f||t>=59.95f)return;
    float travel=Ramp(10.f,51.f,t),open=Ramp(29.f,48.f,t);
    const float separation=Ramp(39.f,48.f,t)*(1.f-Ramp(51.f,56.7f,t));
    float age=t-release;
    float wave=(release>=0 && age>=0 && age<5)?force:0;
    float ring=wave*FMath::Exp(-age*1.1f)*FMath::Sin(6.3f*age);
    double camX=FMath::Lerp(-1470.,1990.,travel)+97.*Ramp(45.f,54.f,t)+280.*separation;
    double camY=146.*FMath::Sin(travel*PI*1.63)-45.*open-184.*separation;
    double camZ=153.+229.*travel+25.*FMath::Sin(travel*PI*1.6)-74.*separation;
    FVector eye(camX,camY,camZ);
    FVector look=FMath::Lerp(FVector(2740,6,348),Rotor,double(travel));
    look.X-=99.*separation;
    FRotator framing=(look-eye).Rotation();framing.Roll=3.4*separation;
    Camera->SetRelativeLocation(eye);Camera->SetRelativeRotation(framing);
    Camera->FOVAngle=FMath::Lerp(78.f,65.f,travel)-2.f*held+7.f*separation;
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
        FVector base=Rotor+FVector(setback,0,0)+radial.RotateVector(FVector(0,0,(inner?23.:36.)+separation*(inner?6.:25.)));
        double scale=inner?.68:1.;
        Reeds[i]->SetRelativeTransform(FTransform(radial*lean,base,FVector(scale,scale*(1.+.10*memory),scale)));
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
    Camera->CaptureScene();
}
