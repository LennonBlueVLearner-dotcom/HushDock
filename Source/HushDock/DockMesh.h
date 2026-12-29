#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

// The sample is built from original 3D geometry. All measurements are centimetres.
// In Alloy, vertex RGB encodes sRGB paint, UV.x emission, UV.y the surface family.
namespace Dock
{
    using V = FVector;
    using UV = FVector2D;
    inline constexpr uint32 Carbon=0x152636, Iron=0x30495A, Steel=0x5B788C, Silver=0x91AAB6;
    inline constexpr uint32 Snow=0xD4E6E3, White=0xF0F8F8, Mint=0x54FADB, Sky=0x58CEF8;
    inline constexpr uint32 Rust=0xBB4B29, Flame=0xF47931, Gold=0xFFC15B, Rose=0xFE4357;
    inline constexpr uint32 Ink=0x091627, Deep=0x101E2B, Gravel=0x425B69;
    inline FColor RGB(uint32 C, uint8 Alpha=255)
    {
        return FColor(uint8(C>>16),uint8(C>>8),uint8(C),Alpha);
    }
    inline FColor Linear(uint32 C, uint8 Alpha=255)
    {
        FColor R=FLinearColor::FromSRGBColor(RGB(C)).ToFColor(false);
        R.A=Alpha;
        return R;
    }
    inline V Dir(double Yaw)
    {
        const double T=FMath::DegreesToRadians(Yaw);
        return V(FMath::Cos(T),FMath::Sin(T),0);
    }
    inline V Z(double H) { return V(0,0,H); }

    struct FModel
    {
        TArray<V> Pos, Normal;
        TArray<UV> Coords;
        TArray<int32> Index;
        TArray<FColor> Paint;
        TArray<FProcMeshTangent> Tangents;
        FTransform Local = FTransform::Identity;
        float Material = 0;
        float Emission = 0;
        bool bTransform = false;

        void Push(V P, double Yaw)
        {
            Local=FTransform(FRotator(0,Yaw,0),P);
            bTransform=true;
        }
        void Pop() { bTransform=false; Local=FTransform::Identity; }

        void Flush(UProceduralMeshComponent* Mesh, UMaterialInterface* Mat, bool bAllowUpdate=false, int32 Section=0)
        {
            if (!Mesh) return;
            if (Index.IsEmpty()) { Mesh->ClearMeshSection(Section); return; }
            FProcMeshSection* Old=Mesh->GetProcMeshSection(Section);
            if (bAllowUpdate && Old && Old->ProcVertexBuffer.Num()==Pos.Num() && Old->ProcIndexBuffer.Num()==Index.Num())
                Mesh->UpdateMeshSection(Section, Pos,Normal,Coords,Paint,Tangents);
            else
                Mesh->CreateMeshSection(Section, Pos,Index,Normal,Coords,Paint,Tangents,false);
            if (Mesh->GetMaterial(Section)!=Mat) Mesh->SetMaterial(Section,Mat);
        }

        int32 Add(V P, V N, FColor C)
        {
            if(bTransform){P=Local.TransformPosition(P); N=Local.TransformVector(N);}
            Normal.Add(N);
            Paint.Add(C);
            Coords.Add(UV(Emission,Material));
            const V Tan=FMath::Abs(N.Z)>.99 ? V::ForwardVector : V::CrossProduct(V::UpVector,N).GetSafeNormal();
            Tangents.Add(FProcMeshTangent(Tan,false));
            return Pos.Add(P);
        }
        // CCW input in math coordinates, converted to UE winding.
        void Tri(V A,V B,V C,FColor Ca,FColor Cb,FColor Cc)
        {
            const V N=V::CrossProduct(B-A,C-A).GetSafeNormal();
            const int32 I=Add(A,N,Ca);
            Add(B,N,Cb);Add(C,N,Cc);
            Index.Append({I,I+2,I+1});
        }
        void Face(V A,V B,V C,V D, FColor Ca,FColor Cb,FColor Cc,FColor Cd)
        {
            const V N=V::CrossProduct(B-A,D-A).GetSafeNormal();
            const int32 I=Add(A,N,Ca);
            Add(B,N,Cb);Add(C,N,Cc);Add(D,N,Cd);
            Index.Append({I,I+2,I+1,I,I+3,I+2});
        }
        void Quad(V A,V B,V C,V D,uint32 Color)
        {
            const FColor K=RGB(Color);
            Face(A,B,C,D,K,K,K,K);
        }
        void Plane(V P, V X, V Y, uint32 C)
        {
            Quad(P-X-Y,P+X-Y,P+X+Y,P-X+Y,C);
        }
        void Plate(V P,double SX,double SY,uint32 C,double Yaw=0)
        {
            Plane(P,Dir(Yaw)*(SX*.5),Dir(Yaw+90)*(SY*.5),C);
        }
        void BoxAxes(V P,V X,V Y,V H,uint32 C)
        {
            Plane(P+H,X,Y,C);
            Plane(P-H,Y,X,C);
            Plane(P+X,Y,H,C);
            Plane(P-X,H,Y,C);
            Plane(P+Y,H,X,C);
            Plane(P-Y,X,H,C);
        }
        void Box(V P,V Size,uint32 C,double Yaw=0)
        {
            BoxAxes(P,Dir(Yaw)*(.5*Size.X),Dir(Yaw+90)*(.5*Size.Y),Z(.5*Size.Z),C);
        }
        void Beam(V A,V B,double W,double H,uint32 C)
        {
            const V D=(B-A).GetSafeNormal();
            const V Side=V::CrossProduct(FMath::Abs(D.Z)>.999?V::ForwardVector:V::UpVector,D).GetSafeNormal();
            BoxAxes((A+B)*.5,(B-A)*.5,Side*(W*.5),V::CrossProduct(D,Side)*(H*.5),C);
        }
        void Bevel(V P,V Size,double Chamfer,uint32 C,double Yaw=0)
        {
            const double X=Size.X*.5,Y=Size.Y*.5,H=Size.Z*.5;
            const double R=FMath::Min(Chamfer,FMath::Min(X,Y)*.95);
            const V DX=Dir(Yaw),DY=Dir(Yaw+90),DH=Z(H);
            const UV Rim[]={{X-R,Y},{-X+R,Y},{-X,Y-R},{-X,-Y+R},{-X+R,-Y},{X-R,-Y},{X,-Y+R},{X,Y-R}};
            const FColor K=RGB(C);
            for(int I=0;I<8;++I)
            {
                const UV A=Rim[I],B=Rim[(I+1)%8];
                const V U=P+DX*A.X+DY*A.Y,V1=P+DX*B.X+DY*B.Y;
                Quad(U-DH,V1-DH,V1+DH,U+DH,C);
                Tri(P+DH,U+DH,V1+DH,K,K,K);
                Tri(P-DH,V1-DH,U-DH,K,K,K);
            }
        }
        void Tube(V A,V B,double R0,double R1,uint32 C,int Sides=10,bool bCap=true)
        {
            const V D=(B-A).GetSafeNormal();
            if (D.IsNearlyZero()) return;
            const V X=V::CrossProduct(FMath::Abs(D.Z)>.999?V::ForwardVector:V::UpVector,D).GetSafeNormal();
            const V Y=V::CrossProduct(D,X);
            V Last=X;
            const FColor K=RGB(C);
            for(int I=1; I<=Sides; ++I)
            {
                const double T=2*UE_DOUBLE_PI*I/Sides;
                const V Next=X*FMath::Cos(T)+Y*FMath::Sin(T);
                Quad(A+R0*Last,A+R0*Next,B+R1*Next,B+R1*Last,C);
                if(bCap)
                {
                    Tri(A,A+R0*Next,A+R0*Last,K,K,K);
                    Tri(B,B+R1*Last,B+R1*Next,K,K,K);
                }
                Last=Next;
            }
        }
        void Pipe(V A,V B,double R,uint32 C,int Sides=10) { Tube(A,B,R,R,C,Sides); }
        void Orb(V P,V R,uint32 C,int Sides=12,int Rings=7)
        {
            const FColor K=RGB(C);
            for(int J=0;J<Rings;++J)
            {
                const double A=UE_DOUBLE_PI*(-.5+double(J)/Rings),B=A+UE_DOUBLE_PI/Rings;
                const double S0=FMath::Sin(A),S1=FMath::Sin(B),C0=FMath::Cos(A),C1=FMath::Cos(B);
                for(int I=0; I<Sides; ++I)
                {
                    const V D0=Dir(360.*I/Sides),D1=Dir(360.*(I+1)/Sides);
                    const V U=P+R*(D0*C0+Z(S0)),V1=P+R*(D1*C0+Z(S0)),W=P+R*(D1*C1+Z(S1)),T=P+R*(D0*C1+Z(S1));
                    if(J==0) Tri(U,W,T,K,K,K);
                    else if(J+1==Rings) Tri(U,V1,W,K,K,K);
                    else Quad(U,V1,W,T,C);
                }
            }
        }
        void Ring(V P,double Radius,double Thickness,uint32 C,double From=0,double To=360,int Steps=48)
        {
            for(int I=0; I<Steps; ++I)
            {
                const V U=Dir(From+(To-From)*I/Steps),B=Dir(From+(To-From)*(I+1)/Steps);
                Quad(P+U*(Radius-Thickness),P+U*Radius,P+B*Radius,P+B*(Radius-Thickness),C);
            }
        }
        void Glow(V P,V Size,uint32 Color,double Gain=2.0,double Yaw=0)
        {
            const float Prev=Emission;
            Emission=float(Gain);
            Box(P,Size,Color,Yaw);
            Emission=Prev;
        }
        void Word(const ANSICHAR* Text,V P,V Right,V Up,double Height,uint32 Color,double Aspect=.65);
    };
}
