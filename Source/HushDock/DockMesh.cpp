#include "DockMesh.h"

namespace Dock
{
    // A small segmented industrial stencil for markings which live on the 3D surfaces.
    // Nine grid anchors, plus the original middle bar used for wider letters.
    static const char* Stroke(char C)
    {
        switch(C)
        {
            case '0': case 'O': return "02288660";
            case '1': return "311768";
            case '2': return "0225533668";
            case '3': return "02288635";
            case '4': return "033528";
            case '5': case 'S': return "2003355886";
            case '6': return "2006688553";
            case '7': return "0228";
            case '8': return "0228866035";
            case '9': return "5330022886";
            case 'A': return "60022835";
            case 'B': return "60022553355886";
            case 'C': return "200668";
            case 'D': return "6001155776";
            case 'E': return "20066834";
            case 'F': return "200634";
            case 'G': return "2006688554";
            case 'H': return "062835";
            case 'I': return "021768";
            case 'J': return "02288663";
            case 'K': return "06244834";
            case 'L': return "0668";
            case 'M': return "60044228";
            case 'N': return "600882";
            case 'P': return "60022553";
            case 'Q': return "0228866048";
            case 'R': return "6002255348";
            case 'T': return "0217";
            case 'U': return "066882";
            case 'V': return "0772";
            case 'W': return "06644882";
            case 'X': return "0826";
            case 'Y': return "042447";
            case 'Z': return "022668";
            case '-': return "35";
            case '/': return "62";
            default: return "";
        }
    }
    void FModel::Word(const char* Text,V P,V Right,V Up,double Height,uint32 Color,double Aspect)
    {
        const double Step=Height*(Aspect+.3), T=Height*.065;
        P-=Right*(Step*(FCStringAnsi::Strlen(Text)-1)*.5);
        for(int K=0; Text[K]; ++K, P+=Right*Step)
        {
            auto At=[&](char Index)
            {
                const int I=Index-'0';
                return P+Right*((I%3-1)*Height*Aspect*.5)+Up*((1-I/3)*Height*.5);
            };
            for(const char* Pair=Stroke(Text[K]); *Pair; Pair+=2)
            {
                const V A=At(Pair[0]), B=At(Pair[1]);
                const V D=(B-A).GetSafeNormal();
                const V Across=V::CrossProduct(V::CrossProduct(Right,Up),D);
                Plane((A+B)*.5,(B-A)*.5+D*T,Across*T,Color);
            }
        }
    }
}
