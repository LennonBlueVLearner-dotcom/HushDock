#include "DockGame.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

using namespace Dock;

namespace Dock
{
    static V Joint(V Root,V End,V Bend,double First,double Second)
    {
        const V Direction=(End-Root).GetSafeNormal();
        const double D=FMath::Max(.01,(End-Root).Size());
        const double A=FMath::Clamp((First*First-Second*Second+D*D)/(2*D),0.,First);
        const double H=FMath::Sqrt(FMath::Max(0.,First*First-A*A));
        const V Side=(Bend-Direction*Bend.Dot(Direction)).GetSafeNormal();
        return Root+A*Direction+H*Side;
    }

    static void EnginePod(FModel& M,V C,float T,int Side)
    {
        M.Tube(C-Z(9),C+Z(5),28,33,Carbon,16);
        M.Tube(C+Z(5),C+Z(11),33,31,Flame,16);
        M.Pipe(C+Z(10),C+Z(12),26,Deep,16);
        M.Pipe(C+Z(11),C+Z(16),8,Iron,10);
        M.Emission=2.5;
        M.Ring(C+Z(13),25,2,Gold,0,360,24);
        M.Emission=0;
        for(int I=0;I<4;++I)
        {
            const double A=T*Side*1175+I*90.;
            M.Beam(C+Z(13)+Dir(A)*7,C+Z(13)+Dir(A+17)*22,5,1,Steel);
        }
        M.Box(C+V(-14,0,-7),V(18,24,12),Gravel);
        M.Glow(C+V(-16,0,-14),V(16,12,6),Gold,2.4);
    }
}

void FHushGame::RenderRunner()
{
    FModel M;
    M.Material=4;
    const double C=Stance;
    const double Walk=FMath::Clamp(Speed/200.,0.,1.);
    const double Run=FMath::Clamp((Speed-300.)/180.,0.,1.);
    const double Phase=Gait*UE_DOUBLE_PI;
    const double Plant=FMath::Lerp(FMath::Lerp(.62,.43,Run),1.,C);
    const double Breath=FMath::Sin(Clock*3.1);
    const double Bounce=(1.-FMath::Cos(Phase*2))*(1.4+1.1*Run)*Walk;
    const V Hip(-5.-12*C,0,92.-44*C+Bounce-5.*Walk*(1.-C));
    const V Chest=Hip+V(6+19*C+9*Run,0,36.-10*C+.8*Breath);
    const V Head=Chest+V(4+12*C,0,35.-12*C+.4*Breath);
    constexpr uint32 Cloth=0x162F42, Cloth2=0x29495A, Shell=0xDCEEEB, Aqua=0x22C6AC, Visor=0x062933;
    M.Orb(Hip,V(16,21,13),Cloth);
    M.Tube(Hip,Chest,17,23,Cloth2,10);
    M.Bevel(Hip+Z(7),V(38,46,9),6,Carbon);
    M.Box(Hip+V(20,0,8),V(4,14,7),Silver);
    M.Tube(Chest-Z(12),Chest+Z(13),21,22,Shell,10);
    M.Box(Chest+V(19,0,2),V(10,26,21),Cloth);
    M.Glow(Chest+V(25,0,4),V(4,15,5),Mint,2.3);
    M.Pipe(Chest+Z(14),Head,10,Iron,10);
    M.Pipe(Chest+Z(12),Chest+Z(20),20,Aqua,12);
    M.Orb(Head,V(19,18,19),Shell,16,9);
    M.Orb(Head+V(10,0,0),V(12,18,12),Visor,12,7);
    M.Glow(Head+V(21,0,2),V(4,23,4),Mint,2.5);
    M.Bevel(Head+V(1,0,16),V(23,12,6),3,Aqua);
    M.Box(Head+V(14,0,-9),V(13,21,8),Cloth2);
    const V Pack=Chest+V(-24,0,-3);
    M.Bevel(Pack,V(21,36,46),5,Carbon);
    M.Bevel(Pack+V(-6,0,1),V(13,30,38),4,bIntel?Gold:Aqua);
    M.Glow(Pack+V(-13,0,7),V(3,18,5),bIntel?Gold:Mint,2.4);
    for(int I: {-1,1})
    {
        const double S=I;
        const double FootPhase=FMath::Fmod(Gait+(I==1?0.:1.),2.);
        const double Recovery=FMath::Clamp((FootPhase-Plant)/(2.-Plant),0.,1.);
        const double Wob=FootPhase<Plant?1.-2.*FootPhase/Plant:-FMath::Cos(Recovery*UE_DOUBLE_PI);
        const double Elevate=FMath::Square(FMath::Sin(Recovery*UE_DOUBLE_PI));
        const V Leg=Hip+V(0,S*12,0);
        // Match ground speed during stance. During swing the unloaded foot clears the deck.
        const double Swing=Hip.X+Wob*FMath::Min(37.,StrideCm*Plant*.5);
        const V Foot(FMath::Lerp(5+I*(8+7*C),Swing,Walk),S*(14+5*C),8+Walk*(14+Run*9)*Elevate);
        const V Knee=Joint(Leg,Foot,V(1,S*.24,.01),46,46);
        M.Tube(Leg,Knee,12,10,Cloth,9);
        M.Tube(Leg*.72+Knee*.28,Leg*.35+Knee*.65,12.4,11,Cloth2,9);
        M.Orb(Knee,V(10,10,10),Iron,8,5);
        M.Box(Knee+V(8,0,0),V(7,14,13),Steel);
        M.Tube(Knee,Foot,9,7,Cloth2,8);
        M.Tube(Knee*.41+Foot*.59,Knee*.26+Foot*.74,8.5,8.3,Aqua,9);
        M.Bevel(Foot+V(4,0,0),V(29,17,14),4,Carbon);
        M.Box(Foot+V(4,0,-6),V(28,17,3),Steel);
        const V Shoulder=Chest+V(0,S*23,7);
        const double Toss=bThrowing?FMath::Max(0.,1.-AirTime*2.)*(I==1?1.:0.):0;
        const V Hand=Chest+V(17+15*C-Wob*Walk*24+35*Toss,S*23,-41+21*C+18*Run+56*Toss);
        const V Elbow=Joint(Shoulder,Hand,V(-.95,S*.36,-.4),31,30);
        M.Pipe(Shoulder,Elbow,8.7,Cloth,9);
        M.Orb(Shoulder,V(12,11,11),Shell,10,6);
        M.Pipe(Shoulder*.6+Elbow*.4,Shoulder*.45+Elbow*.55,9.5,Aqua,9);
        M.Orb(Elbow,V(8,8,8),Carbon,8,5);
        M.Tube(Elbow,Hand,8.7,6.9,Shell,9);
        M.Orb(Hand,V(8,7,9),Visor,8,5);
        M.Pipe(Head+V(0,S*14,0),Head+V(0,S*20,0),8,Steel,10);
        M.Glow(Head+V(0,S*20,0),V(9,3,6),Mint,1.4);
        M.Box(Hip+V(-2,S*21,4),V(18,8,14),Iron);
    }
    M.Flush(Person,Alloy,true);
}

void FHushGame::RenderDrone()
{
    FModel M;
    M.Material=3;
    const double Float=3.5*FMath::Sin(Clock*2.5);
    const V C=Z(Cutoff+Float);
    const uint32 Lamp=Alert.Suspicion>.2?Rose:Gold;
    M.Bevel(C,V(91,83,54),17,Deep);
    M.Bevel(C+Z(18),V(86,86,26),16,Flame);
    M.Bevel(C+Z(32),V(61,64,9),9,Rust);
    M.Bevel(C+Z(38),V(42,42,6),8,Iron);
    M.Orb(C+V(32,0,0),V(25,36,28),Carbon,12,8);
    M.Pipe(C+V(45,0,0),C+V(58,0,0),21,Steel,14);
    M.Pipe(C+V(58,0,0),C+V(61,0,0),17,Ink,14);
    M.Emission=3.2f;
    M.Orb(C+V(62,0,0),V(4,13,13),Lamp,12,6);
    M.Emission=0;
    M.Glow(C+V(64,0,1),V(4,14,6),White,2);
    for(int I:{-1,1})
    {
        M.Box(C+V(-31,31*I,1),V(12,18,52),Rust);
        M.Beam(C+V(0,31*I,8),C+V(-14,67*I,11),21,13,Iron);
        EnginePod(M,C+V(-16,76*I,12),Clock,I);
        M.Beam(C+V(8,27*I,-14),C+V(-19,39*I,-48),8,6,Iron);
        M.Box(C+V(-15,39*I,-48),V(45,6,5),Steel);
        M.Glow(C+V(25,36*I,11),V(23,9,5),Lamp,2.6);
        M.Glow(C+V(-46,17*I,4),V(4,17,5),Rose,1.9);
    }
    M.Pipe(C+Z(42),C+Z(51),12,Deep,10);
    M.Glow(C+Z(53),V(18,18,6),Lamp,3,45);
    M.Pipe(C+V(-31,-26,21),C+V(-44,-26,64),2.4,Iron,7);
    M.Glow(C+V(-44,-26,66),V(5,5,6),Rose,1.8);
    M.Flush(Robot,Alloy,true);

    FModel Case;
    if(!bIntel)
    {
        const V At=Prize+Z(66+FMath::Sin(Clock*2.8)*6);
        Case.Push(At,Clock*38);
        Case.Bevel(V::ZeroVector,V(52,76,41),6,Iron);
        Case.Bevel(Z(4),V(48,77,30),5,Carbon);
        Case.Bevel(Z(22),V(52,76,7),5,Silver);
        for(int I:{-1,1}) Case.Glow(V(0,I*22,0),V(54,6,53),Mint,1.8);
        Case.Box(Z(26),V(21,24,6),Deep);
        Case.Glow(Z(31),V(7,14,4),Mint,2.4);
        Case.Pop();
    }
    if(bThrowing)
    {
        const double T=FMath::Clamp(AirTime/.54f,0.f,1.f);
        const V P=FMath::Lerp(TossStart,TossGoal,T)+Z(645*T*(1.-T));
        Case.Pipe(P-Z(7),P+Z(7),8,Silver,8);
        Case.Glow(P+Z(8),V(12,12,6),Gold,2);
    }
    Case.Flush(Loot,Alloy);
}

void FHushGame::Render()
{
    if(bBlind) return;
    Alloy->SetVectorParameterValue("Lamps",FLinearColor(bLights?1.f:0.f,1.f,0.f));
    Alloy->SetVectorParameterValue("Runner",FLinearColor(float(Pos.X),float(Pos.Y),Stance));
    Alloy->SetVectorParameterValue("Scout",FLinearColor(float(Bot.X),float(Bot.Y),Alert.Suspicion));
    Alloy->SetVectorParameterValue("Shutter",FLinearColor(DoorAlpha,Clock,bCloseBypass?1.f:0.f));
    RenderRunner();
    RenderDrone();
    RenderField();
    RenderSignals();
}
