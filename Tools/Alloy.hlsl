// Stylized cutaway lighting for the demo. Gameplay queries never read this material.
// Surface.x = emission, y = 0 painted metal, 1 deck, 2 water, 3 props, 4 suit.
struct HDMath
{
    float hash(float2 c)
    {
        float3 h=frac(c.xyx*float3(.1031,.11369,.13787));
        h+=dot(h,h.yzx+19.19);
        return frac((h.x+h.y)*h.z);
    }
    float noise(float2 q)
    {
        float2 i=floor(q), f=frac(q);
        f=f*f*(3.-2.*f);
        return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),
                    lerp(hash(i+float2(0,1)),hash(i+1.),f.x),f.y);
    }
    float box(float2 p,float2 size)
    {
        float2 d=abs(p)-size;
        return length(max(d,0.))+min(max(d.x,d.y),0.);
    }
    float cargo(float2 p,float4 bounds)
    {
        float d=box(p-bounds.xy,bounds.zw);
        float d2=box(p-bounds.xy-float2(-24,17),bounds.zw+float2(23,15));
        return min(lerp(.29,1.,smoothstep(-2.,55.,d)),lerp(.54,1.,smoothstep(-3.,18.,d2)));
    }
    float glow(float3 d,float r)
    {
        float k=saturate(1.-dot(d,d)/(r*r));
        return k*k;
    }
};
HDMath h;
float3 p=P, n=normalize(N);
float3 eye=normalize(Eye);
float3 base=pow(max(float3(.001,.001,.001),Albedo),2.15);
float time=Shutter.y;
float2 q=p.xy;
float3 sky=float3(.17,.255,.42);
float3 sun=float3(.73,.78,.83);
float3 sunDir=normalize(float3(.59,-.38,.71));
float ao=1.;
float spec=.055;
float coat=Surface.y;
float lit=Surface.x;
float3 extra=0.;
if(coat>1.5 && coat<2.5)
{
    float w1=h.noise(q*float2(.026,.003)+float2(time*.34,0.));
    float w2=h.noise(q*float2(.084,.009)+float2(-time*.52,time*.14));
    float w3=h.noise(q*.002+time*.07);
    float wave=.48*w1+.37*w2+.15*w3;
    float3 sea=lerp(float3(.004,.014,.04),float3(.025,.17,.22),wave*wave);
    sea+=smoothstep(.61,.795,wave)*float3(.12,.42,.52);
    sea+=float3(1.,.37,.085)*smoothstep(.41,.71,wave)*exp(-abs(q.y+1040.+(w1-.5)*520.)*.0024);
    sea+=float3(.06,.44,.6)*smoothstep(.49,.81,wave)*exp(-abs(abs(q.y)-1620.+(w2-.5)*330.)*.003);
    // Keep the harbor behind the playable deck. Small ripples break up long highlights.
    float fine=h.noise(q*float2(.115,.032)+float2(time*.27,-time*.1));
    float crest=smoothstep(.64,.9,.45*w1+.35*w2+.2*fine);
    sea=sea*(.20+.16*fine)+float3(.003,.017,.036)+crest*float3(.056,.16,.19);
    sea*=.67+.33*smoothstep(0.,290.,h.box(q,float2(990.,1740.)));
    return sea;
}
if(coat>.5 && coat<1.5)
{
    float2 grid=frac((q+50.)/float2(200.,200.));
    float2 edges=min(grid,1.-grid)*200.;
    float seam=min(edges.x,edges.y);
    float m=h.hash(floor((q+50.)/200.));
    float solder=h.noise(q*.04);
    float2 local=abs(frac((q+50.)/200.)-.5)*200.;
    base*=.89+.17*m+.12*(solder-.5);
    base*=.62+.38*smoothstep(.6,2.2,seam);
    base+=float3(.018,.029,.038)*(1.-smoothstep(.4,1.5,abs(seam-3.5)));
    base*=.51+.49*smoothstep(1.1,3.,length(local-89.));
    float damp=smoothstep(.46,.79,h.noise(.004*q)*.7+.3*h.noise(.013*q));
    spec=.07+.23*damp;
    base*=1.-.18*damp;
    float strip=abs(abs(q.y)-1454.);
    if(strip<29. || abs(abs(q.x)-815.)<23.)
    {
        float grille=frac((strip<29.?q.x:q.y)*.087);
        base*=.23+.48*step(.37,grille);
    }
}
if(n.z>.6 && p.z<6.5)
{
    ao=min(ao,h.cargo(q,float4(-240,524,167,67)));
    ao=min(ao,h.cargo(q,float4(-280,-679,165,82)));
    ao=min(ao,h.cargo(q,float4(180,-1170,103,201)));
    ao=min(ao,h.cargo(q,float4(227,873,106,136)));
    ao=min(ao,h.cargo(q,float4(-748,-434,107,123)));
    ao=min(ao,h.cargo(q,float4(-710,910,80,91)));
    ao=min(ao,h.cargo(q,float4(102,146,85,84)));
    ao=min(ao,h.cargo(q,float4(270,0,300,41)));
    ao=min(ao,h.cargo(q,float4(-717.5,0,267.5,41)));
    ao=min(ao,h.cargo(q,float4(570,0,36,340)));
    ao=min(ao,h.cargo(float2(q.x,abs(q.y)),float4(570,1250,36,490)));
    if(abs(q.x+240.)>Shutter.x*210. && abs(q.x+240.)<230.) ao*=lerp(.33,1.,smoothstep(15.,60.,abs(q.y)));
    float2 d=q-Runner.xy;
    ao*=lerp(.23,1.,smoothstep(5.,55.,length(d)));
    ao*=lerp(.6,1.,smoothstep(9.,45.,length((d+float2(25,-14))*float2(.69,1.))));
    ao*=lerp(.38,1.,smoothstep(14.,86.,length((q-Scout.xy)*float2(.9,1.))));
    float border=min(985.-abs(q.x),1740.-abs(q.y));
    ao*=lerp(.58,1.,smoothstep(0.,95.,border));
    extra+=float3(.025,.27,.24)*exp(-abs(abs(q.y)-1664.)*.028);
    extra+=float3(.25,.077,.01)*exp(-abs(q.x-570.)*.025)*step(abs(q.y),332.);
    extra+=float3(.012,.32,.27)*h.glow(p-float3(194,1430,0),195.);
    extra+=float3(.025,.19,.24)*h.glow(p-float3(-735,1430,0),212.);
    extra+=float3(.28,.058,.008)*h.glow(p-float3(Scout.xy,0),130.);
    extra+=float3(.02,.105,.13)*h.glow(p-float3(Runner.xy,0),90.);
}
float3 warmDelta=float3(-260,310,525)-p;
float3 coolDelta=float3(120,-1140,510)-p;
float warm=1.86*h.glow(warmDelta,900.)*Lamps.x;
float cool=1.44*h.glow(coolDelta,790.)*Lamps.y;
// The central partition blocks the far side of the work light except through the opening.
if(q.y<0. && p.z<280.)
{
    float x=q.x+warmDelta.x*saturate(-q.y/max(warmDelta.y,.1));
    warm*=1.-smoothstep(Shutter.x*210.-15.,Shutter.x*210.+12.,abs(x+240.));
}
if(coat>3.5) { warm*=1.06; sky+=float3(.11,.17,.2); }
float3 diff=sky*(.68+.32*n.z)+sun*saturate(dot(n,sunDir))*.76;
diff+=float3(1.,.51,.18)*warm*(.22+1.42*saturate(dot(n,normalize(warmDelta))));
diff+=float3(.15,.71,1.)*cool*(.27+1.33*saturate(dot(n,normalize(coolDelta))));
diff+=float3(.22,.46,.64)*saturate(dot(n,normalize(float3(-.54,.66,.34))))*.51;
float3 halfW=normalize(normalize(warmDelta)+eye);
float3 halfC=normalize(normalize(coolDelta)+eye);
float3 refl=float3(1.,.52,.19)*warm*pow(saturate(dot(n,halfW)),21.);
refl+=float3(.13,.56,.97)*cool*pow(saturate(dot(n,halfC)),28.);
refl+=float3(.39,.67,.94)*pow(saturate(dot(n,normalize(sunDir+eye))),42.);
float rim=pow(1.-saturate(dot(n,eye)),4.);
float workPool=1.-smoothstep(240.,910.,length(float3(p.xy-float2(-260,310),p.z*.34)));
float outage=workPool*(1.-Lamps.x);
float3 direct=ao*(base*diff+refl*spec+extra);
direct*=lerp(float3(1.,1.,1.),float3(.085,.19,.31),outage);
float3 color=direct+rim*float3(.026,.06,.09)+lit*base*(1.-.52*outage);
float mist=smoothstep(1050.,3300.,p.x)*.75;
return lerp(color,float3(.049,.136,.198),mist);
