#pragma once
#include "PressMode.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Images/SImage.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

class SPressSurface final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SPressSurface) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, APressMode* InOwner, UMaterialInstanceDynamic* InInk)
    {
        Owner=InOwner; Material=InInk;
        for(int i=0;i<4;++i)
        {
            FString Data;
            if(GConfig->GetString(TEXT("Afterpress"), *FString::Printf(TEXT("Corner%d"),i), Data,GGameUserSettingsIni))
                Corners[i].InitFromString(Data);
        }
        if(!Valid(Corners)) Corners=DefaultCorners();
        Owner->SetCorners(Corners);
        Brush.SetResourceObject(InInk);
        ChildSlot[SNew(SImage).Image(&Brush)];
    }
    virtual bool SupportsKeyboardFocus() const override {return true;}
    virtual FCursorReply OnCursorQuery(const FGeometry&,const FPointerEvent&) const override
    {return FCursorReply::Cursor(Align?EMouseCursor::Crosshairs:EMouseCursor::None);}
    virtual FReply OnKeyDown(const FGeometry& Geo,const FKeyEvent& E) override
    {
        const FKey K=E.GetKey();
        if(K==EKeys::SpaceBar){if(!E.IsRepeat()&&!Align)Owner->Press();return FReply::Handled();}
        if(K==EKeys::Escape){Owner->Blackout();SetAlign(false);return FReply::Handled();}
        if(K==EKeys::C&&!E.IsRepeat()){if(!Owner->Playing())SetAlign(!Align);return FReply::Handled();}
        if(K==EKeys::G&&Align&&!E.IsRepeat()){Guide=!Guide;SetAlign(true);return FReply::Handled();}
        if(K==EKeys::M&&!E.IsRepeat()){Owner->ToggleMute();return FReply::Handled();}
        if(K==EKeys::LeftBracket||K==EKeys::RightBracket)
        {
            Owner->Brightness=FMath::Clamp(Owner->Brightness+(K==EKeys::LeftBracket?-.05f:.05f),.2f,1.f);
            GConfig->SetFloat(TEXT("Afterpress"),TEXT("Brightness"),Owner->Brightness,GGameUserSettingsIni);
            Save();return FReply::Handled();
        }
        if(Align)
        {
            const FKey Digits[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
            for(int i=0;i<4;++i)if(K==Digits[i]){Selected=i;return FReply::Handled();}
            if(K==EKeys::Five){Selected=INDEX_NONE;return FReply::Handled();}
            const double Pixels=E.IsControlDown()?.25:(E.IsShiftDown()?10.:1.);
            const FVector2D ScreenSize=Geo.LocalToAbsolute(Geo.GetLocalSize())-Geo.LocalToAbsolute(FVector2D::ZeroVector);
            FVector2D Step((K==EKeys::Right)-(K==EKeys::Left),(K==EKeys::Down)-(K==EKeys::Up));
            if(!Step.IsNearlyZero()){
                FVector2D Delta=Step*Pixels/ScreenSize;
                if(Selected==INDEX_NONE)TransformAll(Delta,1.);
                else Move(Corners[Selected]+Delta);
                Save();return FReply::Handled();
            }
            if(K==EKeys::PageUp||K==EKeys::PageDown){
                double Factor=FMath::Pow(1.01,Pixels);
                TransformAll(FVector2D::ZeroVector,K==EKeys::PageUp?Factor:1./Factor);
                Save();return FReply::Handled();
            }
        }
        return FReply::Unhandled();
    }
    virtual FReply OnKeyUp(const FGeometry&,const FKeyEvent& E) override
    {if(E.GetKey()==EKeys::SpaceBar){Owner->Release();return FReply::Handled();}return FReply::Unhandled();}
    virtual void OnFocusLost(const FFocusEvent& E) override {Owner->Release();SCompoundWidget::OnFocusLost(E);}
    virtual FReply OnMouseButtonDown(const FGeometry& Geo,const FPointerEvent& E) override
    {
        if(Align&&E.GetEffectingButton()==EKeys::LeftMouseButton)
        {
            auto Local=Geo.AbsoluteToLocal(E.GetScreenSpacePosition());double Best=1.e30;
            DragAnchor=Local/Geo.GetLocalSize();
            if(Selected!=INDEX_NONE){
                for(int i=0;i<4;++i){double Dist=(Corners[i]*Geo.GetLocalSize()-Local).SizeSquared();if(Dist<Best){Selected=i;Best=Dist;}}
                Move(DragAnchor);
            }
            return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared());
        }
        return FReply::Handled().SetUserFocus(AsShared());
    }
    virtual FReply OnMouseMove(const FGeometry& Geo,const FPointerEvent& E) override
    {
        if(!Align||!HasMouseCapture())return FReply::Unhandled();
        FVector2D Point=Geo.AbsoluteToLocal(E.GetScreenSpacePosition())/Geo.GetLocalSize();
        if(Selected==INDEX_NONE)TransformAll(Point-DragAnchor,1.);
        else Move(Point);
        DragAnchor=Point;return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override
    {if(HasMouseCapture()){Save();return FReply::Handled().ReleaseMouseCapture();}return FReply::Unhandled();}
    virtual int32 OnPaint(const FPaintArgs& A,const FGeometry& G,const FSlateRect& C,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override
    {
        Layer=SCompoundWidget::OnPaint(A,G,C,Out,Layer,Style,Enabled);
        if(!Align)return Layer;
        TArray<FVector2f> Points;
        for(const auto& P:Corners)Points.Add(FVector2f(P*G.GetLocalSize()));
        Points.Add(Points[0]);
        FSlateDrawElement::MakeLines(Out,++Layer,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.28,.72,.75),true,1.5);
        auto Label=[&](FVector2D P,const FString& S,FLinearColor Color,int Size)
        { FSlateDrawElement::MakeText(Out,Layer+1,G.ToPaintGeometry(FVector2f(900,42),FSlateLayoutTransform(FVector2f(P))),S,FCoreStyle::GetDefaultFontStyle("Regular",Size),ESlateDrawEffect::None,Color); };
        for(int i=0;i<4;++i)Label(Corners[i]*G.GetLocalSize()+FVector2D(4,2),FString::FromInt(i+1),(Selected==INDEX_NONE||i==Selected)?FLinearColor(1,.66,.21):FLinearColor::White,18);
        Label(FVector2D(24,G.GetLocalSize().Y-72),TEXT("1-4  CORNER     5  ALL     ARROWS  MOVE     PGUP / PGDN  SCALE"),FLinearColor(.82,.8,.63),14);
        Label(FVector2D(24,G.GetLocalSize().Y-44),TEXT("CTRL  FINE     SHIFT  COARSE     G  INK     C  SAVE"),FLinearColor(.82,.8,.63),14);
        return Layer+1;
    }
private:
    static TArray<FVector2D> DefaultCorners(){return {{.33,.26},{.67,.26},{.67,.74},{.33,.74}};}
    static bool Valid(const TArray<FVector2D>& P)
    {
        for(int i=0;i<4;++i)if(P[i].ContainsNaN()||FVector2D::CrossProduct(P[(i+1)%4]-P[i],P[(i+2)%4]-P[(i+1)%4])<.003)return false;
        return true;
    }
    void Move(FVector2D P)
    {
        auto Next=Corners;Next[Selected]={FMath::Clamp(P.X,.002,.998),FMath::Clamp(P.Y,.002,.998)};
        if(Valid(Next)){Corners=Next;Owner->SetCorners(Corners);}
    }
    void TransformAll(FVector2D Delta,double Scale)
    {
        const FVector2D Centre=(Corners[0]+Corners[1]+Corners[2]+Corners[3])*.25;
        auto Next=Corners;
        for(auto& Point:Next){
            Point=Centre+(Point-Centre)*Scale+Delta;
            if(Point.X<.002||Point.X>.998||Point.Y<.002||Point.Y>.998)return;
        }
        if(Valid(Next)){Corners=Next;Owner->SetCorners(Corners);}
    }
    void Save() const
    {
        for(int i=0;i<4;++i)
        {
            FString Exact=FString::Printf(TEXT("X=%.9f Y=%.9f"),Corners[i].X,Corners[i].Y);
            GConfig->SetString(TEXT("Afterpress"),*FString::Printf(TEXT("Corner%d"),i),*Exact,GGameUserSettingsIni);
        }
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    void SetAlign(bool Value)
    {
        if(Align&&!Value)Save();Align=Value;
        Owner->SetFrameBudget(Align?36.f:(Owner->Playing()?60.f:15.f));
        Material->SetScalarParameterValue(TEXT("Guide"),Align?(Guide?2.f:1.f):0.f);
    }
    APressMode* Owner=nullptr;
    UMaterialInstanceDynamic* Material=nullptr;
    FSlateBrush Brush;
    TArray<FVector2D> Corners=DefaultCorners();
    FVector2D DragAnchor=FVector2D::ZeroVector;
    int Selected=0;bool Align=false,Guide=true;
};

