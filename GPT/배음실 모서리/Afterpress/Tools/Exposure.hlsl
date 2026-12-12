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
float bow=o.window(0.,1.2,12.,18.,t), coda=smoothstep(50.,57.,t);
float bloom=o.window(3.,9.,50.,57.8,t), middle=o.window(11.,20.,48.,56.,t);
float3 light=0.;

// Drypoint: the original pigment edge, five strings, three ceramic rims and petal veins.
float scroll=frac(t*.158-.70*p.y+.05*sin(10.*p.x));
float rubbed=exp(-o.sq((scroll-.46)*8.));
light+=obj.r*lerp(gold,ivory,rubbed)*(.06+.79*ink.g+.24*ink.b)*(.23+.88*bow+.24*press)*(.44+.61*rubbed);
[unroll]for(int k=0;k<5;k++){
    float y=saturate(p.y/.78);
    float bend=(.002+.005*notes[k]+.003*press)*sin(3.14159*y)*sin(y*(12.+k)-t*(9.+k));
    float d=p.x-(.140+.00545*k+.043*p.y+bend);
    light+=ivory*o.stroke(d,.0009,aa)*step(0.,p.y)*step(p.y,.78)*inside*(.12+.90*notes[k]+.22*press)*(.26+.74*bow);
}
float3 vessels=0.;
float2 rims[3]={float2(.398,.754),float2(.591,.712),float2(.675,.856)};
float2 sizes[3]={float2(.055,.012),float2(.053,.013),float2(.076,.026)};
[unroll]for(int c=0;c<3;c++){
    float2 s=(p-rims[c])/sizes[c];
    float r=length(s);
    float ring=o.stroke(r-1.,.045,aa/sizes[c].y*.55);
    float sweep=.45+.55*cos(atan2(s.y,s.x)-t*(.9+.1*c));
    float water=saturate(1.-r)*(.36+.30*sin(17.*r-3.*t+c));
    vessels+=(ice*water+ivory*ring*sweep)*(.13+.52*middle+.75*coda+.27*press);
}
light+=inside*vessels+obj.g*lapis*(.03+.39*ink.g)*(.45+middle+coda);
float field=sin(27.*p.x-17.*p.y+.9*sin(22.*p.y)-t*2.);
float petals=smoothstep(.43,.94,ink.r)*smoothstep(.07,.57,ink.g)+.58*ink.b;
light+=obj.b*(lerp(ice,ivory,.5+.5*field)*petals*(.2+bloom*(.38+.48*(.5+.5*field))+.30*press)+lapis*ink.g*.13);
// Small pieces of printed ivory lift from the bouquet, cross the negative space and settle in a painted cup.
// Their broken grain is sampled from the owner's flower plate, so the marks retain the scale of the print.
if(inside>.5 && (t>15.||coda>0.)){
    bool home=t>49.;
    [unroll]for(int j=0;j<5;j++){
        float fj=float(j);
        float depart=home?49.9+.96*fj:15.5+3.83*fj;
        float duration=home?3.7+.08*fj:5.8+.29*fj;
        float phase=(t-depart)/duration;
        if(phase<0.||phase>1.37)continue;
        float s=saturate(phase),arch=sin(3.141593*s);
        float2 origin=float2(.843+.017*fj,.469+.011*sin(fj*1.8));
        int c=j%3;
        float2 pos=lerp(origin,rims[c],smoothstep(0.,1.,s));
        pos+=arch*float2(.041*sin(6.283*s+fj),-.27-.019*fj-.025*press);
        float2 local=(p-pos)*float2(1.,.80);
        float turn=fj*.83+5.3*s+.58*sin(s*7.+fj);
        float2 dir=float2(cos(turn),sin(turn));
        float2 q=float2(dot(local,dir),dot(local,float2(-dir.y,dir.x)));
        float scale=.72+.37*arch;
        q/=scale;
        float almond=length(float2(q.x/.021,(q.y-.003*(1.-o.sq(q.x/.023)))/.009));
        float silhouette=1.-smoothstep(.81,1.06,almond);
        float etched=o.stroke(q.y+.001*sin(q.x*214.),.00065,aa*.37);
        float chips=Texture2DSample(Pigment,PigmentSampler,float2(.884,.461)+q*1.25+float2(.003*fj,0.)).g;
        float fleck=silhouette*(.35+.62*chips)+.53*etched*silhouette;
        float weight=o.window(0.,.10,.89,1.,phase);
        light+=weight*fleck*lerp(ice,ivory,.58+.32*sin(turn));
        float landing=max(phase-1.,0.)/.37;
        float ring=length((p-rims[c])/(sizes[c]*float2(1.,.75)));
        light+=ivory*o.stroke(ring-.13-.85*landing,.035,.16)*o.window(.97,1.04,1.15,1.37,phase)*.78;
    }
}
float3 hits[4]={TouchA,TouchB,TouchC,TouchD};
float courier=0.,strike=0.;
[unroll]for(int n=0;n<4;n++){
    float age=t-hits[n].x;
    if(hits[n].x<0.||age<0.||age>4.)continue;
    float group=floor(hits[n].z);
    float2 source=group<.5?float2(.17,.58):(group<1.5?rims[1]:float2(.87,.48));
    float r=length((p-source)*float2(1.,.8));
    float echo=exp(-abs(r-age*.34)*22.)*exp(-age*.85)*hits[n].y;
    light+=inside*echo*(.20+.75*ink.g)*(obj.r*ivory+obj.g*ice+obj.b*gold);
    strike+=hits[n].y*exp(-age*1.7);
}

// Bound string lines connect the photographed bouquet to the real corner joint.
float2 start=Bridge.xy,end=lerp(WallM.xy,WallM.zw,.48);
float2 axis=end-start;
float bridgeU=saturate((UV.x-start.x)/max(.012,axis.x));
float along=step(0.,UV.x-start.x)*step(0.,end.x-UV.x);
float travel=smoothstep(3.3,10.3,t);
float echoHome=1.-smoothstep(52.7,57.7,t);
[unroll]for(int n=0;n<4;n++){
    float age=t-hits[n].x;
    if(hits[n].x>=0.&&age>=0.&&age<2.3)courier+=exp(-o.sq((bridgeU-age*.78)*7.))*hits[n].y;
}
float pulse=exp(-o.sq((bridgeU-travel)*6.4))*o.window(3.,4.,9.8,11.8,t)
           +exp(-o.sq((bridgeU-echoHome)*6.5))*o.window(52.3,53.2,57.4,58.7,t)+courier;
float stretch=sin(3.14159*bridgeU);
[unroll]for(int j=-2;j<=2;j++){
    float depth=stretch*(.075+.010*j+.011*sin(bridgeU*6.283-t*.67+j*.71));
    float path=lerp(start.y,end.y,bridgeU)-depth;
    float d=UV.y-path;
    float filament=o.stroke(d,.00052,.0012)+.135*exp(-abs(d)*170.);
    light+=along*filament*(j%2==0?gold:ice)*(.052*bloom+.86*pulse+.07*press)*smoothstep(2.8,6.8,t);
}

// One photographic sightline crosses both planes. Only the machined frame follows the fold.
float awake=o.window(7.4,11.2,53.8,58.2,t);
float widen=smoothstep(9.0,21.,t)*(1.-smoothstep(52.7,57.3,t));
float au=abs(u);
float arc=sqrt(saturate(1.-o.sq(au/.94)));
float top=.336-.202*arc+.012*au;
float bottom=.780+.109*au;
float width=.007+.926*widen;
float opening=min(width-au,min((v-top)*1.45,(bottom-v)*1.45));
float inset=smoothstep(-aaWall,aaWall,opening);
float3 room=0.;
if(onFace>.5 && awake>.0005 && opening>-.065){
    float2 st=saturate(.5+(ref-float2(.771,.492))/.716);
    float3 hdr=Texture2DSample(StageView,StageViewSampler,st).rgb;
    float3 sheen=max(Texture2DSample(StageView,StageViewSampler,saturate(st+float2(.0028,.0020))).rgb-.95,0.);
    room=o.film((hdr+.12*sheen)*(.93-.17*dot(st-.5,st-.5)));
    float bevel=o.stroke(opening+.010,.0023,aaWall);
    float hair=o.stroke(opening+.023,.001,aaWall);
    float cove=exp(-abs(opening+.006)*95.);
    float ribs=.5+.5*cos(130.*v+15.*au);
    float3 brassFace=right?lerp(lapis,ice,.42):lerp(gold,ivory,.27);
    float glint=.44+.56*saturate(.55+sin(3.7*u+v*5.-t*.29)*.55+press*.26);
    light=lerp(light,room,awake*inset);
    light+=awake*brassFace*(bevel*.55+hair*.25+cove*.12*(.5+.5*ribs))*glint;
}
// Two short hinge pins remain on the physical plaster joint while the nave opens behind it.
float hingeY=(o.window(.052,.068,.105,.128,v)+o.window(.800,.823,.87,.902,v));
float seamLight=exp(-abs(u)*104.)*(hingeY+.36*(1.-widen)*o.window(.07,.13,.76,.90,v));
light+=onFace*awake*seamLight*ivory*(.48+.54*strike);
return saturate(light*Lamp*fade);
