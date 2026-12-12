#include "PressMode.h"
#include "PressSurface.h"
#include "CornerLayout.h"
#include "ResonanceHall.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Modules/ModuleManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,Afterpress,"Afterpress");

APressMode::APressMode()
{
    for(auto& Contact:Contacts)Contact=FLinearColor(-100,0,0,0);
    for(auto& Event:Personal)Event=FLinearColor(-100,0,-100,0);
    for(auto& Mark:Imprints)Mark=FLinearColor(-100,0,0,0);
    DefaultPawnClass=nullptr; PrimaryActorTick.bCanEverTick=true;
    Score=CreateDefaultSubobject<UAudioComponent>(TEXT("Chamber"));
    Score->bAutoActivate=false; Score->bIsUISound=true;
}
void APressMode::StartPlay()
{
    Super::StartPlay();
    auto* View=GetWorld()->GetGameViewport();
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Press/M_Exposure.M_Exposure"));
    if(!View||!ensure(Base))return;
    PreviousWorldRendering=View->bDisableWorldRendering;
    View->bDisableWorldRendering=true;
    if(GEngine&&GetWorld()->WorldType==EWorldType::Game)PreviousFrameLimit=GEngine->GetMaxFPS();
    SetFrameBudget(15.f);
    Score->SetSound(LoadObject<USoundWave>(nullptr,TEXT("/Game/Press/Chamber.Chamber")));
    Note=LoadObject<USoundWave>(nullptr,TEXT("/Game/Press/Contact.Contact"));
    for(int i=0;i<7;i++)Voices.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Press/Voice%d.Voice%d"),i,i)));
    Ink=UMaterialInstanceDynamic::Create(Base,this);
    Hall=GetWorld()->SpawnActor<AResonanceHall>();
    if(Hall){
        Hall->Build();
        Ink->SetTextureParameterValue(TEXT("StageView"),Hall->Image());
        Ink->SetTextureParameterValue(TEXT("ReliefView"),Hall->ForegroundImage());
        Ink->SetTextureParameterValue(TEXT("ExhibitView"),Hall->ExhibitImage());
    }
    GConfig->GetFloat(TEXT("AfterpressCorner"),TEXT("Brightness"),Brightness,GGameUserSettingsIni);
    GConfig->GetBool(TEXT("AfterpressCorner"),TEXT("Mute"),Muted,GGameUserSettingsIni);
    Surface=SNew(SPressSurface,this,Ink.Get());
    View->AddViewportWidgetContent(Surface.ToSharedRef(),100);
    if(auto* PC=GetWorld()->GetFirstPlayerController())
    {
        FInputModeUIOnly Input;Input.SetWidgetToFocus(Surface);Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Input);PC->bShowMouseCursor=true;
    }
    FSlateApplication::Get().SetKeyboardFocus(Surface);
    ApplyTime(-1);
    if(FParse::Value(FCommandLine::Get(),TEXT("PressProof="),ProofDir))
    {
        SetFrameBudget(60.f);
        SetCorners(CornerLayout::Print());
        SetWalls(CornerLayout::Walls());
        FullReel=FParse::Param(FCommandLine::Get(),TEXT("FullReel"));IFileManager::Get().MakeDirectory(*ProofDir,true);CaptureDelay=30;
    }
}
void APressMode::SetFrameBudget(float Rate)
{
    if(PreviousFrameLimit>=0&&GEngine)GEngine->SetMaxFPS(Rate);
}
void APressMode::SetCorners(const TArray<FVector2D>& P)
{
    // The inverse homography maps physical projector pixels to print coordinates.
    const auto D=P[1]-P[2],E=P[3]-P[2],S=P[0]-P[1]+P[2]-P[3];
    const double det=FVector2D::CrossProduct(D,E);
    if(FMath::Abs(det)<1.e-8)return;
    double u=FVector2D::CrossProduct(S,E)/det,v=FVector2D::CrossProduct(D,S)/det;
    auto X=P[1]*(1+u)-P[0],Y=P[3]*(1+v)-P[0],O=P[0];
    Ink->SetVectorParameterValue("H0",FLinearColor(Y.Y-O.Y*v,O.X*v-Y.X,Y.X*O.Y-O.X*Y.Y,0));
    Ink->SetVectorParameterValue("H1",FLinearColor(O.Y*u-X.Y,X.X-O.X*u,O.X*X.Y-X.X*O.Y,0));
    Ink->SetVectorParameterValue("H2",FLinearColor(X.Y*v-Y.Y*u,Y.X*u-X.X*v,X.X*Y.Y-Y.X*X.Y,0));
    const auto R=CornerLayout::Print();
    const auto RD=R[1]-R[2],RE=R[3]-R[2],RS=R[0]-R[1]+R[2]-R[3];
    const double rd=FVector2D::CrossProduct(RD,RE);
    const double ru=FVector2D::CrossProduct(RS,RE)/rd,rv=FVector2D::CrossProduct(RD,RS)/rd;
    const auto RX=R[1]*(1.+ru)-R[0],RY=R[3]*(1.+rv)-R[0];
    Ink->SetVectorParameterValue("ExhibitX",FLinearColor(RX.X,RY.X,R[0].X,0));
    Ink->SetVectorParameterValue("ExhibitY",FLinearColor(RX.Y,RY.Y,R[0].Y,0));
    Ink->SetVectorParameterValue("ExhibitW",FLinearColor(ru,rv,1.,0));
    const FVector2D bloom(.87,.48);
    const auto port=(X*bloom.X+Y*bloom.Y+O)/(1.+u*bloom.X+v*bloom.Y);
    Ink->SetVectorParameterValue("Bridge",FLinearColor(port.X,port.Y,0,0));
}
void APressMode::SetWalls(const TArray<FVector2D>& W)
{
    const auto reference=CornerLayout::Walls();
    const FName actual[]={TEXT("WallL"),TEXT("WallM"),TEXT("WallR")};
    const FName authored[]={TEXT("RefL"),TEXT("RefM"),TEXT("RefR")};
    for(int i=0;i<3;i++){
        Ink->SetVectorParameterValue(actual[i],FLinearColor(W[i].X,W[i].Y,W[i+3].X,W[i+3].Y));
        Ink->SetVectorParameterValue(authored[i],FLinearColor(reference[i].X,reference[i].Y,reference[i+3].X,reference[i+3].Y));
    }
}
void APressMode::Press()
{
    if(!Ink)return;
    double Now=FPlatformTime::Seconds();
    if(!Playing())
    {
        SetFrameBudget(60.f);
        Started=Held=Now;FirstPress=true;Trace=0;Strength=0;StrikeTime=-10;StrikeCount=0;
        for(auto& Mark:Imprints)Mark=FLinearColor(-100,0,0,0);
        for(auto& Contact:Contacts)Contact=FLinearColor(-100,0,0,0);
        for(auto& Event:Personal)Event=FLinearColor(-100,0,-100,0);
        Score->SetVolumeMultiplier(Muted?0.f:1.f);Score->Play();return;
    }
    if(Held<0&&Now-LastRelease>.12)Held=Now;
}
void APressMode::Release()
{
    if(Held<0||!Playing())return;
    double Now=FPlatformTime::Seconds();
    if(FirstPress){FirstPress=false;if(Now-Held<.22){Held=-1;return;}}
    Strength=FMath::Clamp(float(.25+(Now-Held)*.6),.25f,1.f);Held=-1;LastRelease=Now;
    StrikeTime=Now-Started;Trace=FMath::Min(1.f,Trace+.12f+Strength*.16f);
    const FVector2D Sites[]={{.165,.58},{.59,.715},{.87,.48}};
    int Index=StrikeTime<19?0:(StrikeTime<37?1:2);StrikeSite=Sites[Index];++StrikeCount;
    RememberContact(Index,StrikeTime,Strength,FMath::Frac(StrikeTime*.381966f+StrikeCount*.17f));
    if(Strength>.90f||StrikeTime>=46.f){for(int id=0;id<7;id++)Hit(id,StrikeTime,Strength*.68f,true);}
    else Hit((StrikeCount-1)%7,StrikeTime,Strength,true);
}
void APressMode::Hit(int32 Id,float Time,float Force,bool Audible)
{
    if(Id<0||Id>=7)return;
    auto& data=Personal[Id];data=FLinearColor(Time,Force,data.R,data.G);
    if(!Audible||Muted||!Voices.IsValidIndex(Id)||!Voices[Id])return;
    Echoes.RemoveAll([](auto& A){return !IsValid(A)||!A->IsPlaying();});
    if(auto* a=UGameplayStatics::SpawnSound2D(this,Voices[Id],.24f+.47f*Force))Echoes.Add(a);
}
void APressMode::PlayVoice(int32 Id)
{
    if(!Ink)return;
    if(!Playing()){Press();Held=-1;FirstPress=false;}
    StrikeTime=FPlatformTime::Seconds()-Started;Strength=.85f;Trace=FMath::Min(1.f,Trace+.15f);
    Hit(Id,StrikeTime,Strength,true);
}
void APressMode::RememberContact(int Chapter,float Time,float Force,float Register)
{
    Imprints[Chapter]=FLinearColor(Time,Force,Register,0);
    for(int i=3;i>0;--i)Contacts[i]=Contacts[i-1];
    Contacts[0]=FLinearColor(Time,Force,Chapter+Register*.99f,0);
}
void APressMode::ToggleMute()
{
    Muted=!Muted;Score->SetVolumeMultiplier(Muted?0.f:1.f);
    for(auto A:Echoes)if(IsValid(A))A->SetVolumeMultiplier(Muted?0.f:1.f);
    GConfig->SetBool(TEXT("AfterpressCorner"),TEXT("Mute"),Muted,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);
}
void APressMode::Blackout()
{
    Score->Stop();for(auto A:Echoes)if(IsValid(A))A->Stop();Echoes.Reset();Started=-1;Held=-1;Trace=0;ApplyTime(-1);
    SetFrameBudget(15.f);
}
void APressMode::ApplyTime(float Time,float RehearsalHold)
{
    if(!Ink)return;
    Ink->SetScalarParameterValue("Clock",Time);
    Ink->SetScalarParameterValue("Lamp",Brightness);
    static const FName keys[]={TEXT("Hand0"),TEXT("Hand1"),TEXT("Hand2"),TEXT("Hand3"),TEXT("Hand4"),TEXT("Hand5"),TEXT("Hand6")};
    for(int i=0;i<7;i++)Ink->SetVectorParameterValue(keys[i],Personal[i]);
    const float Pressure=RehearsalHold>=0.f?RehearsalHold:(Held<0?0.f:FMath::Clamp(float(FPlatformTime::Seconds()-Held),0.f,1.5f));
    Ink->SetVectorParameterValue("Gesture",FLinearColor(StrikeTime,Strength,Trace,Pressure));
    if(Hall)Hall->Perform(Time,Pressure,StrikeTime,Strength,Trace);
    Ink->SetVectorParameterValue("Origin",FLinearColor(StrikeSite.X,StrikeSite.Y,StrikeCount,0));
    const FName Names[]={TEXT("MarkA"),TEXT("MarkB"),TEXT("MarkC")};
    for(int i=0;i<3;i++)Ink->SetVectorParameterValue(Names[i],Imprints[i]);
    static const FName ContactNames[]={TEXT("TouchA"),TEXT("TouchB"),TEXT("TouchC"),TEXT("TouchD")};
    for(int i=0;i<4;i++)Ink->SetVectorParameterValue(ContactNames[i],Contacts[i]);
}
void APressMode::Tick(float Delta)
{
    Super::Tick(Delta);if(!Surface)return;
    if(!ProofDir.IsEmpty()){CaptureProof();return;}
    if(Playing()){float T=FPlatformTime::Seconds()-Started;if(T>=60.f)Blackout();else ApplyTime(T);}
    else ApplyTime(-1);
}
void APressMode::CaptureProof()
{
    static const float Times[]={1.5f,5.8f,10.8f,16.f,21.8f,27.f,33.f,39.f,44.f,50.f,54.f,58.f};
    const int Total=FullReel?60*24:UE_ARRAY_COUNT(Times);
    const float T=FullReel?ProofFrame/24.f:Times[ProofFrame];
    // Timed releases for the filmed performance. The same score is read by the rehearsal mix.
    static constexpr float Rehearsal[][2]={
        {7.40f,.42f},{18.48f,.38f},{19.34f,.33f},{19.90f,.36f},
        {20.60f,.45f},{26.80f,.61f},{44.90f,.80f}
    };
    const FVector2D Sites[]={{.165,.58},{.59,.715},{.87,.48}};
    StrikeTime=-10;Trace=0;StrikeCount=0;Strength=0;
    for(auto& Mark:Imprints)Mark=FLinearColor(-100,0,0,0);
    for(auto& Contact:Contacts)Contact=FLinearColor(-100,0,0,0);
    for(auto& Event:Personal)Event=FLinearColor(-100,0,-100,0);
    float HeldSeconds=0;
    for(const auto& Beat:Rehearsal)
    {
        if(T>=Beat[0])
        {
            int Chapter=Beat[0]<19?0:(Beat[0]<37?1:2);
            ++StrikeCount;StrikeTime=Beat[0];Strength=Beat[1];StrikeSite=Sites[Chapter];
            if(Strength>.90f||StrikeTime>=46.f){for(int id=0;id<7;id++)Hit(id,StrikeTime,Strength*.68f,false);}
            else Hit((StrikeCount-1)%7,StrikeTime,Strength,false);
            Trace=FMath::Min(1.f,Trace+.12f+Strength*.16f);
            RememberContact(Chapter,StrikeTime,Strength,FMath::Frac(StrikeTime*.381966f+StrikeCount*.17f));
        }
        else
        {
            HeldSeconds=FMath::Max(0.f,(Beat[1]-.25f)/.6f-(Beat[0]-T));
            break;
        }
    }
    ApplyTime(T,HeldSeconds);
    if(--CaptureDelay>0)return;
    TArray<FColor> Pixels;FIntVector Size;
    if(FSlateApplication::Get().TakeScreenshot(Surface.ToSharedRef(),Pixels,Size)&&Size.X>0&&Size.Y>0)
    {
        TArray64<uint8> Bytes;
        if(FImageUtils::CompressImage(Bytes,TEXT("jpg"),FImageView(Pixels.GetData(),Size.X,Size.Y),94))
            FFileHelper::SaveArrayToFile(Bytes,*FPaths::Combine(ProofDir,FString::Printf(TEXT("%04d.jpg"),ProofFrame)));
    }
    if(++ProofFrame>=Total){ProofDir.Empty();FPlatformMisc::RequestExit(false);return;}
    CaptureDelay=2;
}
void APressMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Surface&&GetWorld()->GetGameViewport())
    {
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Surface.ToSharedRef());
        GetWorld()->GetGameViewport()->bDisableWorldRendering=PreviousWorldRendering;
    }
    if(PreviousFrameLimit>=0&&GEngine)GEngine->SetMaxFPS(PreviousFrameLimit);
    Surface.Reset();Super::EndPlay(Reason);
}
