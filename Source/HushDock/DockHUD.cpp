#include "DockGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Sound/SoundBase.h"

namespace Dock
{
    static FLinearColor Color(uint32 RGBValue,float Alpha=1.f)
    {
        auto R=FLinearColor::FromSRGBColor(RGB(RGBValue));
        R.A=Alpha;
        return R;
    }

    struct FOverlay
    {
        UCanvas* C;
        UFont* Font;
        double Scale,Width,Height,FontSize;
        explicit FOverlay(UCanvas* In): C(In)
        {
            Font=GEngine->GetMediumFont();
            Scale=FMath::Max(.35,FMath::Min(C->SizeX/1600.,C->SizeY/900.));
            Width=C->SizeX/Scale; Height=C->SizeY/Scale;
            FontSize=FMath::Max(1.,C->K2_TextSize(Font,TEXT("Hj"),FVector2D(1,1)).Y);
        }
        UV Project(V P) const
        {
            const V Q=C->Project(P);
            return UV(Q.X,Q.Y)/Scale;
        }
        void Rect(double X,double Y,double W,double H,uint32 Tint,float Alpha=1)
        {
            if(W<=0 || H<=0) return;
            FCanvasTileItem Tile(UV(X,Y)*Scale,UV(W,H)*Scale,Color(Tint,Alpha));
            Tile.BlendMode=SE_BLEND_Translucent;
            C->DrawItem(Tile);
        }
        double Measure(const FString& Text,double Size) const
        {
            return C->K2_TextSize(Font,Text,UV(1,1)).X*Size/FontSize;
        }
        void Label(const FString& Text,double X,double Y,double Size,uint32 Tint,bool Center=false,bool Shadow=false)
        {
            FSlateFontInfo Info=Font->GetLegacySlateFontInfo();
            Info.Size=FMath::Max(7.f,FMath::RoundToFloat(float(Info.Size*Size/FontSize*Scale)));
            const UV Screen(FMath::RoundToDouble(X*Scale),FMath::RoundToDouble(Y*Scale));
            FCanvasTextItem TextItem(Screen,FText::FromString(Text),Info,Color(Tint));
            TextItem.bCentreX=Center;
            if(Shadow) TextItem.EnableShadow(Color(0x020A12),UV(1,1));
            C->DrawItem(TextItem);
        }
        void Line(UV A,UV B,uint32 Tint,float Thick=2,float Alpha=1)
        {
            C->K2_DrawLine(A*Scale,B*Scale,FMath::Max(float(Scale)*Thick,1.f),Color(Tint,Alpha));
        }
        void Tag(const FString& Text,UV P,uint32 Tint,int Offset=-49)
        {
            const double W=Measure(Text,18)+25;
            if(P.X<W/2 || P.X>Width-W/2 || P.Y+Offset<115 || P.Y+Offset>Height-106) return;
            Line(P,P+UV(0,Offset),Tint,1.5f);
            Rect(P.X-3,P.Y-3,6,6,Tint);
            Rect(P.X-W*.5,P.Y+Offset-14,W,28,0x04121D,.93f);
            Rect(P.X-W*.5,P.Y+Offset-14,3,28,Tint);
            Label(Text,P.X,P.Y+Offset-9,18,Tint,true);
        }
        void Meter(double X,double Y,double Width0,double F,uint32 Tint)
        {
            Rect(X,Y,Width0,7,0x456170,.7f);
            Rect(X,Y,Width0*FMath::Clamp(F,0.,1.),7,Tint);
            for(int I=1;I<10;++I) Rect(X+Width0*I*.1,Y,1.4,7,Ink,.8f);
        }
        void Key(double& X,double Y,const FString& Name,const FString& What,bool Active=false)
        {
            const double Bw=FMath::Max(26.,Measure(Name,17)+16);
            Rect(X,Y,Bw,27,Active?Mint:0x28414F,.98f);
            Label(Name,X+Bw*.5,Y+4,17,Active?Deep:White,true);
            X+=Bw+8;
            Label(What,X,Y+3,18,Active?Mint:Snow);
            X+=Measure(What,18)+23;
        }
    };
}

using namespace Dock;
void FHushGame::Draw(UCanvas* Canvas)
{
    if(!Canvas || !GEngine || Canvas->SizeX<=0) return;
    FOverlay H(Canvas);
    const double Wd=H.Width,Ht=H.Height;
    const uint32 Accent=bBaseline?Gold:Mint;
    constexpr uint32 Panel=0x07131F,Soft=0xB3CBD2,Mut=0x89ADB9;
    const bool IsEcho=Screen==EScreen::Echo, IsShade=Screen==EScreen::Shade;
    auto Pct=[](double F){return FString::Printf(TEXT("%.0f%%"),100.*F);};
    auto RouteText=[&]()->FString
    {
        if(!Route.Found())return (DoorAlpha>.001f && DoorAlpha<.999f)?TEXT("舱门切换中"):TEXT("无连通路径");
        if(bBaseline)return TEXT("直线距离");
        if(Route.ArrivalGate=="East")return TEXT("北侧连廊");
        if(Route.ArrivalGate=="D07")return bLeak && DoorAlpha<.001f?TEXT("07 号门漏声"):TEXT("07 号舱门");
        return TEXT("同一房间");
    };

    if((bDebug || IsEcho) && Route.Found() && (IsEcho || Clock-LastPing<1.3f))
    {
        const uint32 Hue=bBaseline?Rose:Mint;
        for(int I=1;I<Route.Points.Num();++I)
        {
            const UV A=H.Project(Route.Points[I-1]),B=H.Project(Route.Points[I]);
            H.Line(A,B,Deep,7,.7f);
            H.Line(A,B,Hue,3.6f);
            const int N=FMath::Max(1,FMath::RoundToInt((A-B).Size()/72.));
            for(int T=0;T<N;++T)
            {
                const double U=FMath::Frac(double(T)/N+Clock*.57);
                const UV Q=A*U+B*(1.-U);
                H.Rect(Q.X-3,Q.Y-3,7,7,White);
            }
            H.Rect(A.X-5,A.Y-5,10,10,Hue);
        }
        if(!Route.ArrivalGate.IsNone()) H.Tag(TEXT("声音入口"),H.Project(Route.ApparentOrigin),Mint,-67);
    }
    if((IsShade || (bDebug && !IsEcho)) && !bBaseline)
    {
        const UV A=H.Project(Eye->GetComponentLocation()+Eye->GetForwardVector()*60.);
        for(const auto& D:Sight.Details)
        {
            if(D.Status==EShadeProbeStatus::Outside || D.Status==EShadeProbeStatus::Missing)continue;
            const UV B=H.Project(D.Point);
            const bool bSeen=D.Status==EShadeProbeStatus::Visible;
            const uint32 Tint=bSeen?(D.Brightness>.21f?Gold:Sky):Rose;
            if(bSeen) H.Line(A,B,Tint,2.1f,.92f);
            else
            {
                const UV End=H.Project(D.OcclusionPoint);
                H.Line(A,End,Rose,1.5f,.78f);
                H.Rect(End.X-3,End.Y-3,6,6,Rose);
            }
            H.Rect(B.X-5,B.Y-5,10,10,Ink);
            H.Rect(B.X-3,B.Y-3,6,6,Tint);
        }
    }
    if(IsShade && bBaseline)
    {
        const V P=Pos+Z(90*Hero->HeightScale);
        FHitResult Hit;
        const bool bHit=W->LineTraceSingleByChannel(Hit,Eye->GetComponentLocation(),P,ECC_Visibility);
        H.Line(H.Project(Eye->GetComponentLocation()),H.Project(bHit?Hit.ImpactPoint:P),bHit?Rose:Gold,3);
        const UV T=H.Project(P);
        H.Rect(T.X-4,T.Y-4,9,9,bHit?Rose:Gold);
    }
    if(!bLab)
    {
        H.Tag(bIntel?TEXT("撤离"):TEXT("数据匣"),H.Project(bIntel?Exit+Z(8):Prize+Z(93)),bIntel?Sky:Mint,-60);
        if(Clock<5 || bDebug) H.Tag(TEXT("潜入者"),H.Project(Pos+Z(177)),Mint,-48);
        if(bHasClue) H.Tag(TEXT("调查目标"),H.Project(Known.Investigate),Gold,64);
    }
    else
    {
        H.Tag(IsEcho?TEXT("测试声源"):bCrouch?TEXT("蹲姿"):TEXT("站姿"),H.Project(Pos+Z(bCrouch?127:194)),Mint,-61);
    }
    const uint32 State=Alert.bDetected?Rose:Alert.bHasEvidence?Gold:bHasClue?Gold:Sky;
    const FString Status=IsEcho?(bHasClue?TEXT("听见"):TEXT("未听见")):
        Alert.bDetected?TEXT("已识别"):Alert.bHasEvidence?TEXT("警觉"):bHasClue?TEXT("调查中"):TEXT("巡逻");
    H.Tag(Status,H.Project(Bot+Z(215)),State,-46);

    // A single top rail with the current experiment and the live game decision.
    H.Rect(27,22,530,84,Panel,.95f);
    H.Rect(27,22,5,84,Accent);
    H.Label(TEXT("H U S H   /   D O C K     +     0 7"),49,33,16,Accent);
    H.Label(IsEcho?TEXT("听觉实验  /  门与绕行"):IsShade?TEXT("视觉实验  /  掩体与照明"):
        bIntel?TEXT("02   抵达东南升降台"):TEXT("01   取得东侧数据匣"),48,58,30,White);
    const double Right=Wd-455;
    H.Rect(Right,22,428,84,Panel,.95f);
    H.Rect(Wd-32,22,5,84,State);
    H.Label(IsEcho?TEXT("守卫收到的声级"):TEXT("守卫警觉度"),Right+21,32,19,Soft);
    H.Label(IsEcho?(Route.Found()?FString::Printf(TEXT("%.1f dB"),NoiseDb-Route.LossDb):TEXT("—")):Pct(Alert.Suspicion),
        Right+21,58,31,White);
    H.Label(Status,Right+156,35,22,State);
    H.Label(IsEcho?TEXT("阈值 27 dB"):bCrouch?TEXT("蹲姿"):TEXT("站姿"),Right+289,36,19,Soft);
    H.Meter(Right+158,75,240,IsEcho?(Route.Found()?(NoiseDb-Route.LossDb)/82.:0.):Alert.Suspicion,State);
    if(bLab || bBaseline)
    {
        H.Rect(Wd*.5-134,28,268,40,Panel,.94f);
        H.Label(bBaseline?(IsEcho?TEXT("对照   /   直线距离"):TEXT("对照   /   单点视线")):
            IsEcho?TEXT("PortEcho   /   启用"):TEXT("ShadeWatch   /   启用"),Wd*.5,38,20,Accent,true);
    }

    const double Band=Ht-139;
    if(IsEcho || IsShade || bDebug)
    {
        H.Rect(27,Band,Wd-54,64,Panel,.94f);
        auto FieldItem=[&](int Index,const FString& Key,const FString& Value,uint32 Tint)
        {
            const double X=52+Index*(Wd-90)/5.;
            if(Index>0) H.Rect(X-24,Band+12,1.5,40,Iron);
            H.Label(Key,X,Band+6,16,Mut);
            H.Label(Value,X,Band+29,23,Tint);
        };
        if(IsEcho)
        {
            FieldItem(0,TEXT("舱门开度"),Pct(DoorAlpha),DoorAlpha>.5?Mint:Gold);
            FieldItem(1,TEXT("传播路径"),RouteText(),Accent);
            FieldItem(2,TEXT("路径长度"),Route.Found()?FString::Printf(TEXT("%.2f m"),Route.DistanceCm*.01):TEXT("—"),White);
            FieldItem(3,TEXT("衰减 / 低通"),Route.Found()?FString::Printf(TEXT("%.1f dB   %.1f kHz"),Route.LossDb,Route.CutoffHz*.001):TEXT("静音"),White);
            FieldItem(4,TEXT("调查目标"),bHasClue?(Known.bSameRoom?TEXT("声源本身"):Known.ArrivalGate=="East"?TEXT("连廊东口"):TEXT("舱门内侧")):TEXT("未触发"),State);
        }
        else
        {
            FieldItem(0,TEXT("目标原点"),bOriginVisible?TEXT("可见"):TEXT("不可见"),bOriginVisible?Gold:Rose);
            FieldItem(1,TEXT("可见权重"),Pct(Sight.VisibleFraction),Mint);
            FieldItem(2,TEXT("可见部位亮度"),Pct(Sight.VisibleBrightness),bLights?Gold:Sky);
            FieldItem(3,TEXT("有效证据 / 阈值"),FString::Printf(TEXT("%.1f%%   /   11.5%%"),100*(bBaseline?(bOriginVisible?1.:0.):Sight.Evidence)),White);
            FieldItem(4,bBaseline?TEXT("后台多点 / 受光射线"):TEXT("视线 / 受光射线"),FString::Printf(TEXT("%d   /   %d"),Sight.SightRays,Sight.LightRays),White);
        }
    }
    else
    {
        H.Rect(27,Ht-126,443,46,Panel,.93f);
        H.Label(bLights?TEXT("工作灯开"):TEXT("工作灯关"),46,Ht-114,18,bLights?Gold:Sky);
        H.Label(DoorAlpha>.99f?TEXT("舱门开"):DoorAlpha<.01f?TEXT("舱门关"):TEXT("切换中"),173,Ht-114,18,Soft);
        H.Label(Cooldown<=0?TEXT("诱饵就绪"):FString::Printf(TEXT("诱饵 %.1f s"),Cooldown),305,Ht-114,18,Mint);
    }
    H.Rect(27,Ht-66,Wd-54,45,Panel,.96f);
    double X=46;
    const double Y=Ht-57;
    H.Key(X,Y,TEXT("1"),TEXT("潜入"),!bLab);
    H.Key(X,Y,TEXT("2"),TEXT("听觉"),IsEcho);
    H.Key(X,Y,TEXT("3"),TEXT("视觉"),IsShade);
    H.Rect(X-8,Y+2,1.5,23,Steel);X+=13;
    if(!IsEcho) H.Key(X,Y,TEXT("WASD"),TEXT("移动"));
    if(!bLab) H.Key(X,Y,TEXT("Shift"),TEXT("跑"));
    if(!IsEcho) H.Key(X,Y,TEXT("C"),TEXT("蹲下"),bCrouch);
    if(!IsShade) H.Key(X,Y,TEXT("E"),TEXT("舱门"));
    if(!IsEcho) H.Key(X,Y,TEXT("F"),TEXT("灯光"));
    if(IsEcho)
    {
        H.Key(X,Y,TEXT("X"),TEXT("密封"),bCloseBypass);
        H.Key(X,Y,TEXT("V"),TEXT("漏声"),bLeak);
        H.Key(X,Y,TEXT("Space"),TEXT("发声"));
    }
    if(!bLab) H.Key(X,Y,TEXT("LMB"),TEXT("投诱饵"));
    if(bLab) H.Key(X,Y,TEXT("B"),TEXT("对照"),bBaseline);
    H.Key(X,Y,TEXT("Q"),TEXT("视角"));
    if(!bLab) H.Key(X,Y,TEXT("Tab"),TEXT("诊断"),bDebug);
    H.Key(X,Y,TEXT("R"),TEXT("重置"));
    if(ChangeMessage>0)
    {
        const double MW=H.Measure(Message,22)+46;
        H.Rect((Wd-MW)/2,121,MW,45,Panel,.95f);
        H.Label(Message,Wd*.5,132,22,Accent,true);
    }
    if(Outcome!=EOutcome::Playing)
    {
        const bool Win=Outcome==EOutcome::Recovered;
        H.Rect(0,0,Wd,Ht,Ink,.52f);
        H.Rect(Wd*.5-270,Ht*.5-92,540,184,Panel,.97f);
        H.Rect(Wd*.5-270,Ht*.5-92,540,4,Win?Mint:Rose);
        H.Label(Win?TEXT("数据匣已撤出"):TEXT("巡逻机已锁定你"),Wd*.5,Ht*.5-55,41,Win?Mint:Rose,true);
        H.Label(FString::Printf(TEXT("%.1f s     /     守卫听见 %d 次     /     R 重新开始"),Clock,HeardEvents),Wd*.5,Ht*.5+24,22,Snow,true);
    }
}
