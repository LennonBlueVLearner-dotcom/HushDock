#include "DockGame.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

using namespace Dock;
namespace Dock
{
    static void Pool(FModel& M,V At,double X,double Y,uint32 Color,int Alpha,int N=40)
    {
        const FColor Inner=Linear(Color,uint8(Alpha)), Outer=Linear(Color,0);
        for(int I=0;I<N;++I)
        {
            const V A=At+Dir(360.*I/N)*V(X,Y,0);
            const V B=At+Dir(360.*(I+1)/N)*V(X,Y,0);
            M.Tri(At,A,B,Inner,Outer,Outer);
        }
    }
    static void Wave(FModel& M,V P,double R,double Stroke,uint32 C,int Alpha,int N=70)
    {
        const FColor Tint=Linear(C,uint8(Alpha));
        for(int I=0;I<N;++I)
        {
            const V A=Dir(360.*I/N),B=Dir(360.*(I+1)/N);
            M.Face(P+A*(R-Stroke),P+A*R,P+B*R,P+B*(R-Stroke),Tint,Tint,Tint,Tint);
        }
    }
}

void FHushGame::RenderField()
{
    FModel M;
    Pool(M,Pos+Z(7),42,47,Ink,142);
    Pool(M,Bot+Z(8),70,97,Ink,142);
    Pool(M,Prize+Z(7),158,158,Mint,bIntel?9:72);
    Pool(M,Exit+Z(7),172,172,Sky,bIntel?120:32);
    if(Shot!=EShot::Beauty && Screen!=EScreen::Echo)
    {
        const V Origin=Bot+Z(8);
        const uint32 Hue=Alert.Suspicion>.23f || Alert.bDetected ? Rose : 0xffa349;
        constexpr int Segments=112;
        const double Angle=Eye->HalfAngle;
        auto Bound=[&](int I)
        {
            const V End=Origin+Dir(BotYaw-Angle+2.*Angle*I/Segments)*Eye->RangeCm;
            const double T=Ray(Origin,End,0,Cutoff);
            return FMath::Lerp(Origin,End,T);
        };
        const double Coverage=Screen==EScreen::Shade?(bLights?.46:.16):.76;
        auto Color=[&](V P)
        {
            const float T=FMath::Clamp(float(V::Dist2D(P,Origin))/Eye->RangeCm,0.f,1.f);
            return Linear(Hue,uint8((70-50*T)*Coverage));
        };
        V A=Bound(0);
        for(int I=0;I<Segments;++I)
        {
            const V B=Bound(I+1);
            M.Tri(Origin,A,B,Linear(Hue,uint8(78*Coverage)),Color(A),Color(B));
            const FColor Rim=Linear(Hue,162);
            if(V::Dist2D(A,B)<110)
                M.Face(A,B,B+.004*(Origin-B),A+.004*(Origin-A),Rim,Rim,Rim,Rim);
            if(I==0 || I==Segments-1)
            {
                const V End=I==0?A:B;
                const V Side=V::CrossProduct((End-Origin).GetSafeNormal(),V::UpVector)*2.4;
                M.Face(Origin-Side,End-Side,End+Side,Origin+Side,Rim,Rim,Rim,Rim);
            }
            A=B;
        }
        if(bLights) Pool(M,V(LampAt.X,LampAt.Y,8),400,400,Gold,25);
    }
    M.Flush(Field,Glass,false);
    FModel Wv;
    for(const FMark& Mark:Marks)
    {
        const double T=FMath::Clamp(Mark.Age/Mark.Limit,0.f,1.f);
        const double R=18.+T*(Mark.Power*3.6);
        const V P(Mark.P.X,Mark.P.Y,9);
        const uint32 Tint=Mark.bHeard?Gold:Mint;
        Wave(Wv,P,R,6,Tint,int(205*(1-T)));
        if(Mark.Power>65)
        {
            Wave(Wv,P,R*.77,3,Tint,int(135*(1-T)));
            Pool(Wv,P,77,77,Tint,int(126*(1-T)));
        }
    }
    if(!bLab && bCanThrow && !bAuto && Outcome==EOutcome::Playing)
    {
        Wave(Wv,AimPoint+Z(9),22,4,Cooldown<=0?Mint:Silver,192,20);
        if(Cooldown==0)
        {
            const FColor C=Linear(Mint,132);
            for(int I=2; I<=18; ++I)
            {
                const double T=I/18.;
                V P=FMath::Lerp(Pos+Z(120),AimPoint+Z(6),T)+Z(645*T*(1.-T));
                Wv.Tri(P+V(-4,-4,0),P+V(3,0,0),P+V(-4,4,0),C,C,C);
            }
        }
    }
    Wv.Flush(Effects,Glass);
}

void FHushGame::RenderSignals()
{
    FModel M;
    for(int I : {PanelIndex,PanelIndex2})
    {
        const FSolid& S=Obstacles[I];
        if(!S.Enabled || S.Half.X<1) continue;
        const V D=S.Half;
        M.Box(S.Center,D*2,Gravel);
        M.Box(S.Center+Z(D.Z),V(2*D.X,D.Y*2+2,9),Flame);
        for(int Sign:{-1,1})
        {
            const V R=S.Center+V(0,Sign*(D.Y+1),0);
            M.Box(R,V(2*D.X,4,2*D.Z-32),Iron);
            for(int K=-4;K<=4;++K) M.Box(R+Z(25*K),V(2*D.X,7,3),Carbon);
            M.Glow(R+V(0,Sign*3,51),V(2*D.X,5,6),Rose,2.);
            M.Box(R+V(0,Sign*3,14),V(2*D.X,4,29),Rust);
        }
        M.Box(S.Center+V(I==PanelIndex?D.X:-D.X,0,0),V(6,59,258),Deep);
        M.Glow(S.Center+Z(D.Z+6),V(2*D.X,7,3),Rose,2);
    }
    // A physical switching light next to the cover also indicates which lighting state is active.
    const V Socket(32,92,201);
    M.Box(Socket,V(17,55,19),Carbon);
    M.Glow(Socket+V(-10,0,2),V(4,42,9),bLights?Gold:Steel,bLights?2.3:.09);
    M.Box(Socket+Z(10),V(17,58,3),Silver);
    M.Flush(GateMesh,Alloy,true);
    FModel Fx;
    const uint32 Accent=Alert.bDetected?Rose:Mint;
    Fx.Ring(Pos+Z(9),55,5,Accent,Yaw+20,Yaw+340,32);
    const V A=Pos+Dir(Yaw)*62+Z(9), R=Dir(Yaw+90);
    Fx.Tri(A+Dir(Yaw)*18,A+R*11,A-R*11,RGB(Accent),RGB(Accent),RGB(Accent));
    if(Screen!=EScreen::Shade)
    {
        const V Goal=bIntel?Exit:Prize;
        for(int I=0;I<3;++I)
            Fx.Ring(Goal+Z(9),122,4,bIntel?Sky:Mint,Clock*22+I*120,Clock*22+I*120+84,22);
        if(bCloseBypass || bLeak)
        {
            for(const V P : {GateTopL,GateTopR})
                for(int I:{-1,1}) Fx.Beam(P+V(-43,73*I,-102),P+V(43,-73*I,-102),8,6,Rose);
        }
    }
    if(ResponseLeft>0 && Screen!=EScreen::Shade)
    {
        const V At(Known.Investigate.X,Known.Investigate.Y,11);
        Fx.Ring(At,35+6*FMath::Sin(Clock*9),5,Gold);
        Fx.Ring(At,20,3,Gold);
    }
    Fx.Flush(Signs,Signal);
}
