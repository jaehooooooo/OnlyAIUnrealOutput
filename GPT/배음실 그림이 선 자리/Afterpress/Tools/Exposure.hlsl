// Print coordinates follow the existing ink. Two ruled wall patches share the same seam endpoints.
struct Optics
{
    float stroke(float d,float w,float aa){return 1.-smoothstep(w,w+aa,abs(d));}
    float sq(float a){return a*a;}
    float det(float2 a,float2 b){return a.x*b.y-a.y*b.x;}
    float2 address(float2 xy,float4 a,float4 b){
        float2 across=b.xy-a.xy,down=a.zw-a.xy,twist=b.zw-b.xy-down;
        float2 r=xy-a.xy;
        float div=max(det(across,down),1.e-6);
        float2 uv=clamp(float2(det(r,down),det(across,r))/div,-1.,2.);
        [unroll]for(int i=0;i<4;i++){
            float2 dx=across+twist*uv.y,dy=down+twist*uv.x;
            float2 err=r-across*uv.x-down*uv.y-twist*uv.x*uv.y;
            uv+=clamp(float2(det(err,dy),det(dx,err))/max(det(dx,dy),1.e-6),-.65,.65);
        }
        return uv;
    }
    float2 onWall(float2 uv,float4 a,float4 b){return lerp(lerp(a.xy,b.xy,uv.x),lerp(a.zw,b.zw,uv.x),uv.y);}
    float3 film(float3 c){c=max(c,0.);return saturate(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14));}
    float window(float a,float b,float c,float d,float t){return smoothstep(a,b,t)*(1.-smoothstep(c,d,t));}
    float distanceAt(Texture2D atlas,SamplerState samplerAtlas,float2 source,float3 box,int id,float scale){
        float2 f=(source-box.xy)/(box.z*scale)+.5;
        if(any(f<.002)||any(f>.998))return 1.e5;
        float2 tile=float2(id%4,id/4);
        float2 enc=Texture2DSampleLevel(atlas,samplerAtlas,(tile+f)/float2(4.,2.),0).rg;
        return ((enc.x*256.+enc.y)/257.-.5)*box.z*scale;
    }
    float cover(float4 sampleValue){
        // RGB is linear scene light; A is the actual camera-space depth in centimetres.
        return step(25.,sampleValue.a)*step(sampleValue.a,2500.);
    }
};
Optics o;
if(Guide<.5&&(Clock<0.||Clock>=60.))return 0.;
const float3 gold=float3(.98,.51,.145),ivory=float3(1.,.84,.56),lapis=float3(.09,.44,.84),ice=float3(.38,.80,.95);
float3 pix=float3(UV,1.);
float dz=dot(H2,pix);
float2 p=float2(dot(H0,pix),dot(H1,pix))/(abs(dz)<1.e-7?1.e-7:dz);
float aa=clamp(length(fwidth(p))*.50,.0005,.009);
float inside=step(0.,min(min(p.x,p.y),min(1.-p.x,1.-p.y)));
float3 ink=Texture2DSample(Pigment,PigmentSampler,saturate(p)).rgb;
float3 obj=inside*Texture2DSample(Masks,MasksSampler,saturate(p)).rgb;
float2 seam=WallM.zw-WallM.xy;
bool right=o.det(UV-WallM.xy,seam)>=0.;
float4 a=right?WallM:WallL,b=right?WallR:WallM;
float2 wall=o.address(UV,a,b);
float u=right?wall.x:wall.x-1.,v=wall.y;
float2 ref=o.onWall(wall,right?RefM:RefL,right?RefR:RefM);
float aaWall=clamp(length(fwidth(float2(u,v)))*.52,.0006,.018);
float onFace=step(0.,min(min(wall.x,wall.y),min(1.-wall.x,1.-wall.y)));
float t=Clock;
if(Guide>.5){
    float grid=(o.stroke(frac(wall.x*4.+.5)-.5,.004,aaWall)+o.stroke(frac(v*6.+.5)-.5,.006,aaWall))*onFace;
    return saturate((gold*obj.r+ice*obj.g+ivory*obj.b)*(.2+.7*ink.g)+step(1.5,Guide)*(grid*.17*(right?ice:gold)+onFace*o.stroke(u,.002,aaWall)*ivory));
}
float sx=(saturate(t/60.)*2047.+.5)/2048.;
float3 music=Texture2DSample(Envelope,EnvelopeSampler,float2(sx,1./16.)).rgb;
float3 lo=Texture2DSample(Envelope,EnvelopeSampler,float2(sx,3./16.)).rgb;
float2 hi=Texture2DSample(Envelope,EnvelopeSampler,float2(sx,5./16.)).rg;
float notes[5]={lo.r,lo.g,lo.b,hi.r,hi.g};
float press=saturate(Hold/1.5);
float fade=smoothstep(0.,.45,t)*(1.-smoothstep(59.35,60.,t));
const float3 bounds[7]={/*CONTOUR_BOUNDS*/};
const float3 palette[7]={float3(.60,.34,.18),float3(.30,.48,.76),float3(.35,.75,.78),float3(.72,.67,.49),
                         float3(.23,.43,.61),float3(.43,.55,.72),float3(.84,.78,.67)};
float4 hands[7]={Hand0,Hand1,Hand2,Hand3,Hand4,Hand5,Hand6};
float2 source=p*float2(750.,600.);
if(right){
    // Continue the paper coordinates along the folded second wall. Both charts evaluate
    // the same point on the seam, while the far wall gets its own foreshortening.
    float2 extension=o.onWall(float2(1.+1.24*wall.x,wall.y),WallL,WallM);
    float3 unfolded=float3(extension,1.);
    source=float2(dot(H0,unfolded),dot(H1,unfolded))/max(.00001,dot(H2,unfolded))*float2(750.,600.);
}
float feather=clamp(.48*length(fwidth(source)),.55,3.4);
float finale=smoothstep(42.,49.,t);
// Beyond the left calibration rail extend the same ruled wall into the photographed print wall.
float2 viewpoint=ref;
float cornerX=lerp(RefM.x,RefM.z,saturate((ref.y-RefM.y)/(RefM.w-RefM.y)));
float ceiling=RefM.y+(ref.x-cornerX)*(ref.x<cornerX?.43:-.83);
float plaster=smoothstep(ceiling+.001,ceiling+.009,ref.y);
float localLeft=1.-smoothstep(cornerX-.010,cornerX+.016,ref.x);
float2 smear=frac(source*float2(.00089,.00137)+float2(.183,.251));
float paperNoise=Texture2DSample(Paint,PaintSampler,smear).b;
float strong=0.,second=0.,reveal=0.,body=0.;
float3 fronts=0.;
float clockX=(floor(saturate(t/60.)*2047.)+.5)/2048.;
float strike=max(0.,Gesture.y)*exp(-max(0.,t-Gesture.x)*1.4)*step(0.,Gesture.x);
[loop]for(int id=0;id<7;id++){
    float sdf0=o.distanceAt(Shapes,ShapesSampler,source,bounds[id],id,1.);
    float power=0.,wet=0.,inkAttack=0.;
    [loop]for(int n=0;n<5;n++){
        float at,amp;
        if(n<3){
            float3 cue=Texture2DSampleLevel(Cue,CueSampler,float2(clockX,(id*3+n+.5)/21.),0).rgb;
            at=(cue.r*65280.+cue.g*255.)*(64./65534.);amp=cue.b;
        }else{
            float4 h=hands[id];at=n==3?h.x:h.z;amp=n==3?h.y:h.w;
        }
        float age=t-at;
        if(age<0.||age>6.6||amp<.012)continue;
        float radius=age*(63.+15.*id+65.*finale)*(1.+.22*amp)+7.*age*age;
        float scale=1.+2.*radius/bounds[id].z;
        float d=o.distanceAt(Shapes,ShapesSampler,source,bounds[id],id,scale);
        float life=(1.-smoothstep(3.1,6.6,age))*(.48+.52*amp);
        float core=exp(-o.sq(d/(1.24+feather+age*.33)));
        float secondEdge=.32*exp(-o.sq((d+4.3+age*.6)/(1.2+feather*.75)));
        float halo=exp(-abs(d)/(7.+age*1.6));
        power=max(power,life*(core+secondEdge+.10*halo));
        wet=max(wet,life*max(halo,exp(-abs(d+7.)/17.)));
        inkAttack=max(inkAttack,amp*exp(-age*2.45));
    }
    float nativeInk=1.-smoothstep(-feather,feather,sdf0);
    reveal=max(reveal,max(wet,inkAttack*nativeInk));
    body=max(body,nativeInk*inkAttack);
    second=max(second,min(strong,power));strong=max(strong,power);
    fronts+=palette[id]*(power*.57+wet*.034);
}
float harmony=smoothstep(.14,.70,second)*smoothstep(.38,.95,strong);
float3 gild=float3(1.24,.50,.063);
float3 truePaint=Texture2DSample(Paint,PaintSampler,saturate(p)).rgb;
truePaint=max(0.,lerp(dot(truePaint,float3(.2126,.7152,.0722)).xxx,truePaint,1.20));
float3 light=fronts*(1.-inside*.72);
light+=inside*(truePaint*(.71*pow(reveal,1.46)+.15*body)+ink.g*float3(.09,.12,.15)*reveal);
light=lerp(light,gild+float3(.18,.08,.025)*strong,harmony*.93)+gild*.10*harmony;
float wash=o.window(9.,27.,55.8,59.8,t)*(.025+.096*finale);
float broad=.48+.36*saturate(.5+.5*sin(ref.x*6.4-ref.y*2.7+t*.067))+.20*paperNoise;
light+=plaster*(1.-inside)*localLeft*float3(.40,.56,.78)*wash*broad;
light*=plaster;

// The pinned ends of the five strings stay inside the original pegbox and bridge.
float wood=inside*step(0.,p.y)*step(p.y,.779);
[unroll]for(int k=0;k<5;k++){
    float y=saturate(p.y/.78), hit=saturate(max(Hand0.y*exp(-max(0.,t-Hand0.x)*2.),notes[k]));
    float bend=(.0018+.017*hit+.024*press)*sin(3.141593*y)*sin(y*(10.+k)+t*(12.+k));
    float lineX=.140+.00545*k+.043*p.y+bend;
    light+=wood*ivory*o.stroke(p.x-lineX,.0011,aa)*(.05+1.13*hit+.37*press)*obj.r;
}

// Petals start on five pale ink marks and fall past the printed edge AND the mount.
[unroll]for(int j=0;j<8;j++){
    float fj=float(j%5);
    float depart=j<5?(t>48.?48.5+fj*1.33:11.4+fj*6.15):(Hand6.x+(j-5)*.34);
    float s=(t-depart)/(4.65+.23*fj);
    if(s<0.||s>1.||depart<0.)continue;
    float2 pos=float2(.843+.013*fj,.464+.014*sin(fj*1.8));
    pos+=float2(-.075*s+.088*sin(s*8.+fj)*sin(3.14159*s),1.09*s*s-.085*sin(s*3.14159));
    float2 q=(p-pos)*float2(1.,.8);float turn=fj+.8*sin(7.*s+fj)+s*4.3;
    float2 dir=float2(cos(turn),sin(turn));
    q=float2(dot(q,dir),dot(q,float2(-dir.y,dir.x)))/(.71+.73*s);
    float shape=1.-smoothstep(.78,1.05,length(float2(q.x/.016,(q.y-.002*(1.-o.sq(q.x/.020)))/.008)));
    float grain=Texture2DSampleLevel(Pigment,PigmentSampler,float2(.885,.467)+q*1.45,0).g;
    float edge=1.-smoothstep(.0009,.0029,abs(q.y+.002*sin(115.*q.x)));
    light+=shape*lerp(ice,ivory,.5+.48*sin(turn))*(.37+.67*grain+.32*edge)*o.window(0.,.055,.89,1.,s);
}

// A single full-gate view owns both walls, from the nearest floor inlay to the farthest vault.
// The print lives on a freestanding exhibit inside this view and has its own physical depth.
float3 hdr=Texture2DSampleLevel(StageView,StageViewSampler,saturate(ref),0).rgb;
float vignette=.98-.12*pow(saturate(length((ref-.5)*1.36)),2.);
float galleryLight=smoothstep(.12,2.2,t);
float3 gallery=o.film(hdr*.86)*vignette*galleryLight;
float3 p3=float3(p,1.);
float2 frameUV=float2(dot(ExhibitX,p3),dot(ExhibitY,p3))/max(.001,dot(ExhibitW,p3));
float4 stand=Texture2DSampleLevel(ExhibitView,ExhibitViewSampler,saturate(frameUV),0);
float standMask=o.cover(stand);
float foot=exp(-o.sq((p.x-.49)/.85)-o.sq((p.y-1.315)/.052));
float cast=o.cover(Texture2DSampleLevel(ExhibitView,ExhibitViewSampler,saturate(frameUV-float2(.009,.016)),0));
gallery*=1.-.41*cast;
gallery*=1.-.53*foot;
gallery=lerp(gallery,o.film(stand.rgb*.95)*galleryLight,standMask);
float3 pigment=truePaint*(.105+.026*music.r);
float3 waves=light;
light=lerp(gallery+waves*(.32+.24*harmony),pigment+waves*.92,inside);
// Cast a depth-dependent penumbra onto the receiving plaster and rear arch.
float visibility=o.window(3.8,11.2,54.8,59.5,t);
if(visibility>.0001){
    float shadow=0.;
    [unroll]for(int i=0;i<9;i++){
        float depthFraction=float(i)/8.;
        float2 shift=lerp(float2(.007,.014),float2(.100,.124),depthFraction);
        float2 from=viewpoint-shift;
        if(any(from<0.)||any(from>1.))continue;
        float4 s=Texture2DSampleLevel(ReliefView,ReliefViewSampler,from,0);
        float separation=saturate((1680.-s.a)/1230.);
        shadow=max(shadow,o.cover(s)*(1.-smoothstep(.045,.16,abs(separation-depthFraction))));
    }
    light*=1.-.82*visibility*shadow;
    float4 relief=Texture2DSample(ReliefView,ReliefViewSampler,saturate(viewpoint));
    float inFront=1.-standMask+standMask*smoothstep(-2.,3.,stand.a-relief.a);
    float mask=o.cover(relief)*inFront*step(0.,min(min(viewpoint.x,viewpoint.y),min(1.-viewpoint.x,1.-viewpoint.y)));
    float dist=saturate((1660.-relief.a)/1210.);
    float3 metal=o.film(max(relief.rgb,0.)*(1.00+.095*press+.09*dist));
    light=lerp(light,metal,mask*visibility);
}
return saturate(light*Lamp*fade);
