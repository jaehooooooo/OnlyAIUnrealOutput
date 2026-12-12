#pragma once
#include "PressMode.h"
#include "CornerLayout.h"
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
    void Construct(const FArguments&,APressMode* InOwner,UMaterialInstanceDynamic* InMaterial)
    {
        Owner=InOwner;Material=InMaterial;
        LoadGroup(Print,false);LoadGroup(Walls,true);Apply();
        Brush.SetResourceObject(Material);ChildSlot[SNew(SImage).Image(&Brush)];
    }
    virtual bool SupportsKeyboardFocus() const override{return true;}
    virtual FCursorReply OnCursorQuery(const FGeometry&,const FPointerEvent&) const override
    {return FCursorReply::Cursor(Align?EMouseCursor::Crosshairs:EMouseCursor::None);}
    virtual FReply OnKeyDown(const FGeometry& Geo,const FKeyEvent& E) override
    {
        const FKey k=E.GetKey();
        if(!Align&&!E.IsRepeat()){
            const FKey keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
            for(int i=0;i<7;i++)if(k==keys[i]){Owner->PlayVoice(i);return FReply::Handled();}
        }
        if(k==EKeys::SpaceBar){if(!Align&&!E.IsRepeat())Owner->Press();return FReply::Handled();}
        if(k==EKeys::Escape){Owner->Blackout();SetAlign(false);return FReply::Handled();}
        if(k==EKeys::C&&!E.IsRepeat()){if(!Owner->Playing())SetAlign(!Align);return FReply::Handled();}
        if(k==EKeys::M&&!E.IsRepeat()){Owner->ToggleMute();return FReply::Handled();}
        if(k==EKeys::LeftBracket||k==EKeys::RightBracket){
            Owner->Brightness=FMath::Clamp(Owner->Brightness+(k==EKeys::LeftBracket?-.05f:.05f),.2f,1.f);
            GConfig->SetFloat(TEXT("AfterpressCorner"),TEXT("Brightness"),Owner->Brightness,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);return FReply::Handled();
        }
        if(!Align)return FReply::Unhandled();
        if(k==EKeys::Tab&&!E.IsRepeat()){WallEdit=!WallEdit;Selected=WallEdit?1:0;return FReply::Handled();}
        if(k==EKeys::G&&!E.IsRepeat()){Detail=!Detail;SetAlign(true);return FReply::Handled();}
        if(k==EKeys::BackSpace&&!E.IsRepeat()){Points()=WallEdit?CornerLayout::Walls():CornerLayout::Print();Apply();Save();return FReply::Handled();}
        const FKey digits[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        for(int n=0;n<Points().Num();n++)if(k==digits[n]){Selected=n;return FReply::Handled();}
        if(k==EKeys::Zero||(!WallEdit&&k==EKeys::Five)){Selected=INDEX_NONE;return FReply::Handled();}
        const double pixels=E.IsControlDown()?.25:(E.IsShiftDown()?10.:1.);
        const auto size=Geo.LocalToAbsolute(Geo.GetLocalSize())-Geo.LocalToAbsolute(FVector2D::ZeroVector);
        FVector2D step((k==EKeys::Right)-(k==EKeys::Left),(k==EKeys::Down)-(k==EKeys::Up));
        if(!step.IsNearlyZero()){Change(step*pixels/size,1.);Save();return FReply::Handled();}
        if(k==EKeys::PageUp||k==EKeys::PageDown){Change(FVector2D::ZeroVector,FMath::Pow(1.01,k==EKeys::PageUp?pixels:-pixels));Save();return FReply::Handled();}
        return FReply::Unhandled();
    }
    virtual FReply OnKeyUp(const FGeometry&,const FKeyEvent& E) override
    {if(E.GetKey()==EKeys::SpaceBar){Owner->Release();return FReply::Handled();}return FReply::Unhandled();}
    virtual void OnFocusLost(const FFocusEvent& E) override{Owner->Release();SCompoundWidget::OnFocusLost(E);}
    virtual FReply OnMouseButtonDown(const FGeometry& g,const FPointerEvent& e) override
    {
        if(!Align||e.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Handled().SetUserFocus(AsShared());
        auto local=g.AbsoluteToLocal(e.GetScreenSpacePosition());Drag=local/g.GetLocalSize();
        if(Selected!=INDEX_NONE){
            double best=1.e30;
            for(int n=0;n<Points().Num();n++){double distance=(Points()[n]*g.GetLocalSize()-local).SizeSquared();if(distance<best){Selected=n;best=distance;}}
            Change(Drag-Points()[Selected],1.);
        }
        return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared());
    }
    virtual FReply OnMouseMove(const FGeometry& g,const FPointerEvent& e) override
    {
        if(!Align||!HasMouseCapture())return FReply::Unhandled();
        auto p=g.AbsoluteToLocal(e.GetScreenSpacePosition())/g.GetLocalSize();
        Change(p-Drag,1.);Drag=p;return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override
    {if(HasMouseCapture()){Save();return FReply::Handled().ReleaseMouseCapture();}return FReply::Unhandled();}
    virtual int32 OnPaint(const FPaintArgs& a,const FGeometry& g,const FSlateRect& c,FSlateWindowElementList& out,int32 layer,const FWidgetStyle& style,bool enabled) const override
    {
        layer=SCompoundWidget::OnPaint(a,g,c,out,layer,style,enabled);
        if(!Align)return layer;
        const FVector2D size=g.GetLocalSize();
        const FLinearColor amber(1,.66,.23),sea(.19,.76,.86),dim(.25,.31,.34);
        auto line=[&](const TArray<FVector2D>& points,std::initializer_list<int> order,FLinearColor ink,float width){
            TArray<FVector2f> verts;for(int n:order)verts.Add(FVector2f(points[n]*size));
            FSlateDrawElement::MakeLines(out,++layer,g.ToPaintGeometry(),verts,ESlateDrawEffect::None,ink,true,width);
        };
        line(Print,{0,1,2,3,0},WallEdit?dim:amber,1.8);
        line(Walls,{0,1,2,5,4,3,0},WallEdit?sea:dim,1.8);
        line(Walls,{1,4},WallEdit?amber:sea,2.1);
        auto label=[&](FVector2D p,const FString& s,FLinearColor ink,int font){
            FSlateDrawElement::MakeText(out,++layer,g.ToPaintGeometry(FVector2f(1050,40),FSlateLayoutTransform(FVector2f(p))),s,FCoreStyle::GetDefaultFontStyle("Regular",font),ESlateDrawEffect::None,ink);
        };
        const auto& group=WallEdit?Walls:Print;
        for(int i=0;i<group.Num();i++){
            const auto p=group[i]*size;const bool selected=Selected==i||Selected==INDEX_NONE;
            const FVector2D shift(p.X>size.X-35.?-23.:5.,p.Y>size.Y-28.?-27.:4.);
            label(p+shift,FString::FromInt(i+1),selected?amber:FLinearColor::White,17);
        }
        label({18,12},WallEdit?TEXT("WALL FOLD    2 + 5  =  SEAM"):TEXT("PRINT    1 - 4  =  INK CORNERS"),WallEdit?sea:amber,17);
        label({18,size.Y-48},TEXT("TAB  PRINT / WALL     0  ALL     ARROWS  MOVE     PGUP / PGDN  SIZE     G  GUIDE     C  SAVE"),FLinearColor::White,12);
        return layer;
    }
private:
    TArray<FVector2D> Print=CornerLayout::Print(), Walls=CornerLayout::Walls();
    TArray<FVector2D>& Points(){return WallEdit?Walls:Print;}
    static bool Valid(const TArray<FVector2D>& p,bool wall)
    {
        for(auto v:p)if(v.ContainsNaN()||v.X<0.||v.Y<0.||v.X>1.||v.Y>1.)return false;
        auto convex=[&](int a,int b,int c,int d){
            int ids[]={a,b,c,d,a,b};for(int i=0;i<4;i++)if(FVector2D::CrossProduct(p[ids[i+1]]-p[ids[i]],p[ids[i+2]]-p[ids[i+1]])<.001)return false;
            return true;
        };
        return wall?(convex(0,1,4,3)&&convex(1,2,5,4)):convex(0,1,2,3);
    }
    static FString Key(bool wall,int n){return FString::Printf(TEXT("%s%d"),wall?TEXT("Wall"):TEXT("Print"),n);}
    static void LoadGroup(TArray<FVector2D>& group,bool wall)
    {
        auto loaded=group;
        for(int n=0;n<group.Num();n++){FString data;if(!GConfig->GetString(TEXT("AfterpressCorner"),*Key(wall,n),data,GGameUserSettingsIni)||!loaded[n].InitFromString(data))return;}
        if(Valid(loaded,wall))group=MoveTemp(loaded);
    }
    void Change(FVector2D delta,double scale)
    {
        auto next=Points();FVector2D centre(0,0);
        for(auto v:next)centre+=v;centre/=next.Num();
        for(int i=0;i<next.Num();i++)if(i==Selected||Selected==INDEX_NONE||scale!=1.)next[i]=centre+(next[i]-centre)*scale+delta;
        if(Valid(next,WallEdit)){Points()=MoveTemp(next);Apply();}
    }
    void Apply(){Owner->SetCorners(Print);Owner->SetWalls(Walls);}
    void Save() const
    {
        for(bool wall:{false,true}){const auto& points=wall?Walls:Print;
            for(int i=0;i<points.Num();i++)GConfig->SetString(TEXT("AfterpressCorner"),*Key(wall,i),*FString::Printf(TEXT("X=%.9f Y=%.9f"),points[i].X,points[i].Y),GGameUserSettingsIni);
        }
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    void SetAlign(bool value)
    {
        if(Align&&!value)Save();Align=value;
        Owner->SetFrameBudget(Align?36.f:(Owner->Playing()?60.f:15.f));
        Material->SetScalarParameterValue(TEXT("Guide"),Align?(Detail?2.f:1.f):0.f);
    }
    APressMode* Owner=nullptr;UMaterialInstanceDynamic* Material=nullptr;FSlateBrush Brush;
    FVector2D Drag=FVector2D::ZeroVector;int Selected=0;bool Align=false,Detail=true,WallEdit=false;
};
