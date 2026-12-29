#include "DockGame.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Dock
{
    // Every object used here is modeled in code. These routines build static geometry once.
    static void Case(FModel& M,V C,V Half,bool bOrange,int Number)
    {
        const double A=Half.X,B=Half.Y,H=Half.Z;
        const uint32 Main=bOrange?0xCA6036:0x357680;
        const uint32 Light=bOrange?0xF29954:0x609FAA;
        const uint32 Face=bOrange?0x99422A:0x26525F;
        M.Bevel(C,V(A*2-5,B*2-5,H*2-10),9,Main);
        for(int I : {-1,1})
        {
            M.Bevel(C+Z((H-7)*I),V(2*A,2*B,12),9,Iron);
            M.Box(C+V(0,I*(B-1),0),V(2*A-24,3,2*H-39),Face);
            M.Box(C+V(I*(A-1),0,0),V(3,2*B-24,2*H-39),Face);
            for(int J : {-1,1})
            {
                M.Bevel(C+V(I*(A-11),J*(B-11),0),V(21,21,H*2-4),4,Gravel);
                M.Box(C+V(I*(A-8),J*(B-9),H),V(13,11,3),Silver);
                M.Box(C+V(I*(A-9),J*(B-9),H+2),V(6,5,1),Ink);
            }
        }
        for(double X=-A+26;X<A-19;X+=22)
            for(int I:{-1,1}) M.Box(C+V(X,I*B,0),V(7,4,2*H-40),Main);
        for(double Y=-B+27;Y<B-18;Y+=23)
            for(int I:{-1,1}) M.Box(C+V(I*A,Y,0),V(4,7,2*H-40),Main);
        M.Bevel(C+Z(H-2),V(2*A-23,2*B-24,5),7,Light);
        M.Bevel(C+Z(H+1),V(2*A-34,2*B-34,3),5,Main);
        for(int I:{-1,1})
        {
            const V P=C+V((A-30)*I,0,0);
            M.Box(P+Z(H+3),V(12,2*B-9,5),Carbon);
            M.Box(P+Z(H+6),V(4,2*B-12,1),Steel);
            for(int J:{-1,1})
            {
                M.Box(P+V(0,J*(B+1),0),V(12,4,2*H),Carbon);
                M.Box(P+V(0,J*(B+4),-H*.35),V(15,4,19),Silver);
            }
        }
        M.Plate(C+Z(H+3),FMath::Min(88.,2*A-74),90,Face);
        M.Word(Number%2?"07":"04",C+Z(H+4),V::RightVector,V::ForwardVector,34,Snow);
        M.Plate(C+V(2,-B+13,H+3),A*.55,7,Snow);
        for(int I=0; I<5; ++I)
            M.Box(C+V(-A-3,-B+20+10*I,0),V(4,4,15),I%2?Gold:Snow);
        M.Box(C+V(-A-2,0,-H*.55),V(6,2*B-26,7),Iron);
        M.Box(C+V(-A-5,B*.46,5),V(4,36,29),Carbon);
        M.Glow(C+V(-A-8,B*.46,8),V(2,20,3),Gold,1.1);
    }

    static void Partition(FModel& M,const FSolid& S,int Index)
    {
        const bool Lateral=Index>=2;
        const double Span=Lateral?S.Half.Y:S.Half.X;
        const double D=Lateral?S.Half.X:S.Half.Y;
        const double H=S.Half.Z;
        M.Push(S.Center,Lateral?90:0);
        M.Bevel(V::ZeroVector,V(2*Span-4,2*D-9,2*H),8,Iron);
        M.Box(Z(-H+15),V(2*Span,2*D+12,30),Carbon);
        M.Box(Z(H-12),V(2*Span,2*D+5,20),Carbon);
        M.Bevel(Z(H),V(2*Span-7,2*D,11),6,Steel);
        M.Box(Z(H+6),V(2*Span-20,2*D-16,2),Gravel);
        const int N=FMath::Max(1,FMath::RoundToInt(Span/84));
        const double Bay=2*Span/N;
        for(int I=0;I<N;++I)
        {
            const double X=-Span+Bay*(I+.5);
            for(int Side : {-1,1})
            {
                M.Box(V(X,Side*(D-2),3),V(Bay-9,5,2*H-57),I%2?0x405F72:0x38566C);
                M.Box(V(X,Side*(D+2),H-49),V(Bay-17,5,44),Deep);
                M.Box(V(X,Side*(D+4),H-49),V(Bay-24,4,32),0x32697C);
                M.Glow(V(X,Side*(D+6),H-36),V(Bay-23,2,5),Sky,.65);
                M.Box(V(X,Side*(D+5),-H+42),V(Bay-10,5,9),Rust);
                M.Box(V(X-Bay*.5+6,Side*D,0),V(10,13,2*H-18),Steel);
                if(I%2==1)
                {
                    for(int J=0;J<4;++J) M.Box(V(X,Side*(D+6),-39+9*J),V(.47*Bay,3,4),Carbon);
                }
                else
                {
                    M.Box(V(X,Side*(D+6),-18),V(56,4,44),Iron);
                    M.Word("07",V(X,Side*(D+9),-19),V(-Side,0,0),V::UpVector,18,Silver);
                }
            }
            M.Plate(V(X,0,H+8),Bay-12,D*1.43,Carbon);
            if(I%2==0)
                for(int J=0;J<7;++J) M.Box(V(X+(J-3)*10,0,H+9),V(6,D*1.19,3),Steel);
            else
                M.Glow(V(X,0,H+9),V(Bay*.61,6,2),Mint,1.2);
        }
        for(int Side : {-1,1})
        {
            const V P(Side*(Span-15),0,0);
            M.Bevel(P,V(30,D*2+15,H*2+10),6,Carbon);
            M.Box(P+V(Side*14,0,0),V(6,D*2,2*H-7),Flame);
            M.Glow(P+V(Side*18,0,5),V(3,10,H*1.5),Gold,1.8);
            M.Box(P+Z(H+7),V(25,D*2+4,8),Flame);
        }
        M.Pop();
    }

    static void Rail(FModel& M,V A,V B,int Count,double Height,bool Lights)
    {
        const V D=(B-A).GetSafeNormal();
        M.Beam(A+Z(10),B+Z(10),19,19,Carbon);
        M.Beam(A+Z(Height),B+Z(Height),8,8,Silver);
        M.Beam(A+Z(Height*.58),B+Z(Height*.58),5,5,Iron);
        for(int I=0;I<=Count;++I)
        {
            const V P=FMath::Lerp(A,B,double(I)/Count);
            M.Box(P+Z(Height*.5),V(12,12,Height),Steel);
            M.Box(P+Z(Height*.8),V(14,14,12),Flame);
            if(Lights && I%2==0) M.Glow(P+Z(Height+5),V(13,13,10),Mint,2);
            if(I<Count && I%2==0) M.Beam(P+Z(20),P+D*95+Z(Height-10),3,4,Steel);
        }
    }

    static void Crane(FModel& M,V P,double Scale,double Yaw)
    {
        M.Push(P,Yaw);
        auto Beam=[&](V A,V B,double Width,uint32 Color)
        {
            M.Beam(A*Scale,B*Scale,Width*Scale,Width*Scale,Color);
        };
        for(int I : {-1,1})
        {
            Beam(V(-180,215*I,0),V(0,105*I,830),49,Rust);
            Beam(V(180,215*I,0),V(0,105*I,830),49,Flame);
            Beam(V(0,105*I,825),V(0,0,1320),26,Rust);
            Beam(V(0,0,1320),V(0,780,870),5,Carbon);
            Beam(V(0,0,1320),V(0,-406,872),7,Carbon);
        }
        Beam(V(0,-540,820),V(0,975,820),61,Rust);
        Beam(V(0,-540,920),V(0,975,920),24,Flame);
        for(int I=0;I<15;++I)
        {
            const double Y=I*100.-530;
            Beam(V(0,Y,I%2?920:830),V(0,Y+100,I%2?830:920),13,Rust);
        }
        M.Box(V(0,-350,775)*Scale,V(180,205,138)*Scale,Iron);
        M.Box(V(-95,-180,806)*Scale,V(70,142,84)*Scale,Gold);
        for(int J:{-1,1}) Beam(V(0,412+J*41,830),V(0,412+J*41,370),5,Carbon);
        M.Box(V(0,412,365)*Scale,V(124,155,42)*Scale,Flame);
        M.Glow(Z(1326*Scale),V(28,28,27)*Scale,Rose,3);
        M.Pop();
    }

    static void Harbor(FModel& M)
    {
        M.Material=2;
        M.Plate(V(0,0,-157),25000,25000,0x154677);
        M.Material=0;
        FRandomStream RNG(71);
        for(int I=0; I<23; ++I)
        {
            const double Y=(I-11)*347.;
            const double H=RNG.FRandRange(540,1620);
            const double X=RNG.FRandRange(3800,4900);
            M.Box(V(X,Y,H*.5-160),V(490,348,H),Iron);
            M.Box(V(X,Y,H-159),V(315,323,149),Steel);
            for(int J=0;J<7;++J)
            {
                M.Glow(V(X-247,Y,H-250-J*60),V(4,232,14),RNG.FRand()>.5?Gold:Sky,.6);
            }
        }
        for(int I:{-1,1})
        {
            M.Box(V(1770,1360*I,-131),V(485,1270,105),Deep);
            for(int J=0;J<5;++J)
            {
                const V P(1740,1360.*I+(J-2)*235.,5);
                const int N=RNG.RandRange(1,3);
                for(int K=0;K<N;++K)
                {
                    const uint32 Color=RNG.FRand()>.6?Rust:0x224B5B;
                    M.Box(P+Z(85+182*K),V(370,216,180),Color);
                    for(int L=-3;L<=3;++L) M.Box(P+V(-187,L*28,85+182*K),V(7,9,168),Iron);
                }
            }
        }
        Crane(M,V(1920,-2070,-66),1.01,8);
        Crane(M,V(2690,1930,-120),.96,176);
        for(int I=0;I<18;++I)
        {
            const double Y=RNG.FRandRange(-3100,3100);
            const double X=RNG.FRandRange(1120,1570);
            M.Pipe(V(X,Y,-160),V(X,Y,-45),19,Iron,8);
            M.Glow(V(X,Y,-42),V(22,22,12),Gold,1.7);
        }
    }

    static void Pads(FModel& M,V At,bool bLift)
    {
        const uint32 Color=bLift?Sky:Mint;
        M.Bevel(At+Z(2),V(271,271,4),54,Carbon);
        M.Bevel(At+Z(4),V(236,236,4),54,Iron);
        M.Ring(At+Z(6.5),98,13,Ink);
        M.Emission=1.4f;
        for(int I=0;I<4;++I)
            M.Ring(At+Z(7),95,5,Color,90*I+8,90*I+82,14);
        M.Emission=0;
        for(int I:{-1,1}) for(int J:{-1,1})
        {
            const V P=At+V(I*91,J*91,7);
            M.Box(P+Z(5),V(29,23,9),Steel,45);
            M.Glow(P+Z(11),V(18,5,3),Color,1.8,45);
        }
        M.Word(bLift?"OUT":"ID",At+Z(7),V::RightVector,V::ForwardVector,30,Silver);
    }
}

using namespace Dock;
void FHushGame::BuildScene()
{
    FModel M;
    Harbor(M);
    M.Box(V(0,0,-69),V(2030,3570,133),Deep);
    M.Material=1;
    M.Plate(V(0,0,0),1980,3490,0x465B6B);
    M.Material=0;
    for(int I : {-1,1})
    {
        const double Y=I*1710.;
        M.Box(V(0,Y,1),V(1990,72,3),Iron);
        M.Glow(V(0,I*1664,2),V(1930,5,3),Mint,1.3);
        M.Box(V(0,I*1740,-56),V(2000,46,115),Steel);
        M.Box(V(I*995,0,-37),V(55,3533,86),Gravel);
        M.Box(V(I*953,0,1),V(48,3448,3),Steel);
        for(int J=-13;J<=13;++J)
        {
            M.Plate(V(I*951,J*125,3),36,77,Iron);
            M.Plate(V(I*951,J*125,3.5),21,4,Silver);
        }
        for(int J=-7;J<=7;++J)
        {
            M.Box(V(J*133,Y,-23),V(109,24,56),Carbon);
            M.Plate(V(J*133,Y,6),87,12,J%3?Silver:Gold);
            if(J%3==0)
            {
                const V P(J*133,I*1709,0);
                M.Bevel(P+Z(19),V(73,44,36),8,Carbon);
                M.Pipe(P+Z(33),P+Z(51),16,Flame,10);
                M.Pipe(P+Z(50),P+Z(57),23,Iron,10);
            }
        }
        Rail(M,V(-955,Y,0),V(923,Y,0),14,85,true);
    }
    Rail(M,V(965,-1680,0),V(965,1680,0),24,82,true);
    Rail(M,V(-989,-1680,-9),V(-989,1680,-9),24,38,false);
    // Walk lanes, drainage grilles and the service bridge above the two rooms.
    M.Plate(V(772,0,.8),294,3260,0x354A58);
    for(int I=-22;I<=22;++I)
    {
        M.Plate(V(772,I*73,1.5),270,3,Steel);
        M.Plate(V(774,I*73-18,1.5),9,16,Silver);
        for(int Sign:{-1,1}) M.Plate(V(774+Sign*126,I*73,2),8,52,Gold);
    }
    M.Word("B R I D G E",V(775,0,3.5),V::RightVector,V::ForwardVector,44,Silver);
    for(int S : {-1,1})
    {
        for(int X : {-488,8})
        {
            M.Plate(V(X,S*811,1),6,1480,0x7A9195);
            for(int I=0;I<18;++I) M.Plate(V(X+17,S*(125+82*I),1.2),9,19,Steel);
        }
        M.Plate(V(-240,S*148,1.2),386,7,Gold);
        for(int I=-6;I<=6;++I) M.Plate(V(-240+I*28,S*105,1.5),11,52,Gold,23);
        for(int I=-4;I<=4;++I) M.Plate(V(501,S*550+I*36,1.7),53,13,Gold,-24);
        for(int X:{-740,374}) M.Plate(V(X,S*870,1),4,1430,Gravel);
    }
    for(int I=0; I<5; ++I) Partition(M,Obstacles[I],I);
    M.Material=3;
    for(int I=5;I<12;++I) Case(M,Obstacles[I].Center,Obstacles[I].Half,(I==5 || I==7 || I==10),I);
    M.Material=0;
    Pads(M,Prize,false); Pads(M,Exit,true);
    M.Word("A1",V(159,-550,2),V::RightVector,V::ForwardVector,124,0x89A1A7);
    M.Word("B2",V(130,495,2),V::RightVector,V::ForwardVector,107,0x9FAAA7);
    M.Word("07",V(-654,314,2),V::RightVector,V::ForwardVector,91,Steel);
    M.Word("IN",V(-760,-1410,2),V::RightVector,V::ForwardVector,51,Silver);
    M.Emission=1.25;
    M.Ring(Spawn+Z(2),97,5,Mint,14,164,21);
    M.Ring(Spawn+Z(2),97,5,Mint,194,344,21);
    M.Emission=0;
    for(int I=0; I<5; ++I)
        for(int J:{-1,1})
        {
            const V P(-615,-1194+I*81,1);
            M.Beam(P+V(34*J,-18,0),P+V(0,11,0),8,1,Mint);
        }
    // Shutter rails and switch boxes.
    for(int I:{-1,1})
    {
        const V P=GateAt+V(228*I,0,-130);
        M.Bevel(P+Z(147),V(39,115,294),6,Deep);
        M.Box(P+Z(293),V(41,118,10),Flame);
        for(int J:{-1,1})
        {
            const V Hub=P+V(0,J*59,120);
            M.Box(Hub,V(36,17,68),Iron);
            M.Box(Hub+V(0,J*8,4),V(25,7,46),Carbon);
            M.Glow(Hub+V(0,J*13,13),V(14,4,13),Mint,1.9);
        }
    }
    M.Plate(V(-240,0,1.7),418,49,Deep);
    for(int J:{-1,1}) M.Box(V(-240,J*28,2),V(418,4,4),Steel);
    for(int I=0;I<3;++I)
    {
        // Curving insulated service cables on the outer deck.
        V P(-940,-1640+I*14,4);
        for(int K=1; K<=24; ++K)
        {
            const double U=K/24.;
            const V Q(-938+U*724+67*FMath::Sin(5*U),-1640+I*14+33*FMath::Sin(9*U),5);
            M.Pipe(P,Q,4,I==1?Flame:Carbon,6);
            P=Q;
        }
    }
    M.Flush(Building,Alloy);
    UE_LOG(LogTemp,Display,TEXT("HUSH_SCENE vertices=%d triangles=%d"),M.Pos.Num(),M.Index.Num()/3);
}
