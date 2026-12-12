// The photographed print is (0,0)..(1,1). StageView is a live HDR camera in the instrument.
struct ProjectionTools
{
    float stroke(float d,float radius,float aa){return 1.-smoothstep(radius,radius+aa,abs(d));}
    float hash(float2 p){return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453);}
    float grain(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3.-2.*f);return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),lerp(hash(i+float2(0,1)),hash(i+1.),f.x),f.y);}
    float3 film(float3 c){c=max(c,0.);return saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));}
};
ProjectionTools b;
float3 screen=float3(UV,1);
float2 p=float2(dot(H0,screen),dot(H1,screen))/max(.00001,dot(H2,screen));
float aa=clamp(length(fwidth(p))*.59,.00035,.007);
float inside=step(0.,min(min(p.x,p.y),min(1.-p.x,1.-p.y)));
float3 pigment=Texture2DSample(Pigment,PigmentSampler,saturate(p)).rgb;
float3 objects=Texture2DSample(Masks,MasksSampler,saturate(p)).rgb*inside;
float3 brass=float3(.95,.54,.19),ivory=float3(1.,.89,.64),blue=float3(.12,.58,.78);
float woodline=b.stroke(p.x-.149-.042*p.y,.0012,aa)*step(0.,p.y)*step(p.y,.78);
if(Guide>.5){
    float lower=lerp(1.286,1.271,saturate((p.x+.22)/1.44));
    float rim=b.stroke(p.x+.031,.0014,aa)*step(-.029,p.y)*step(p.y,1.049);
    rim+=b.stroke(p.y-lower,.0014,aa)*step(-.219,p.x)*step(p.x,1.22);
    return saturate(woodline*brass+(Guide>1.5?1.:0.)*(blue*(.18+.88*pigment.g)*max(objects.r,max(objects.g,objects.b))+rim*brass*.52));
}
float t=Clock;
if(t<0.||t>=60.)return 0.;
float scoreX=(saturate(t/60.)*2047.+.5)/2048.;
float3 music=Texture2DSample(Envelope,EnvelopeSampler,float2(scoreX,1./16.)).rgb;
float3 bassLow=Texture2DSample(Envelope,EnvelopeSampler,float2(scoreX,3./16.)).rgb;
float2 bassHigh=Texture2DSample(Envelope,EnvelopeSampler,float2(scoreX,5./16.)).rg;
float voices[5]={bassLow.r,bassLow.g,bassLow.b,bassHigh.x,bassHigh.y};
float3 L=0.;
float finalReturn=smoothstep(52.4,59.0,t);
float opening=smoothstep(.7,17.,t);
float palm=saturate(Hold/1.5);
float3 wood=brass*objects.r*(.04+.85*pigment.g+.23*pigment.b);
L+=wood*(1.-smoothstep(4.7,13.,t))*(.36+.60*music.r);
[unroll]for(int k=0;k<5;k++){
    float y=saturate(p.y/.78);
    float bend=.007*voices[k]*sin(y*3.14159)*sin(y*(12.+k)-t*14.);
    float wire=b.stroke(p.x-(.139+.0055*k+.043*p.y+bend),.00085,aa);
    L+=ivory*wire*(.12+1.2*voices[k])*step(0.,p.y)*step(p.y,.78)*(1.-smoothstep(4.,10.,t));
}
float2 cup=float2(.591,.714);
float2 centre=lerp(float2(.17,.55),float2(.51,.49),smoothstep(1.,14.,t));
centre=lerp(centre,cup,finalReturn);
float wide=lerp(.002,1.29,opening)*(1.-finalReturn)+.058*finalReturn;
float high=lerp(.02,.925,smoothstep(.68,16.,t))*(1.-finalReturn)+.010*finalReturn;
float2 delta=p-centre;
float x=delta.x/max(.001,wide);
float arc=sqrt(saturate(1.-x*x));
float arch=lerp(.72+.28*arc,.10+.90*arc,finalReturn);
float top=centre.y-high*arch,bottom=centre.y+high*(.71+.16*arc);
float waist=(delta.y/max(high,.04)+.035)*2.7;
float belt=exp(-waist*waist);
float shoulder=wide*(1.-.087*belt*opening);
float signedEdge=min(shoulder-abs(delta.x),min(p.y-top,bottom-p.y)*.80);
float fibre=b.grain(p*float2(260.,350.)),vellum=b.grain(p*float2(19.,26.));
float roughEdge=.0017*(vellum-.5);
float cut=smoothstep(-aa,aa,signedEdge+roughEdge);
float enter=smoothstep(.6,3.15,t);
float retract=1.-smoothstep(57.0,59.45,t);
float gain=enter*retract;
if(signedEdge>-.09 && gain>.0005){
    // Coordinates of the virtual camera retain their aspect ratio inside the physical aperture.
    float halfView=max(.055,wide);
    float2 st=.5+float2(delta.x,delta.y*.8)*(float2(.5,.888889)/halfView);
    st=saturate(st);
    float3 hdr=Texture2DSample(StageView,StageViewSampler,st).rgb;
    float2 du=float2(.0033,0),dv=float2(0,.0058);
    float3 glow=max(Texture2DSample(StageView,StageViewSampler,saturate(st+du)).rgb-.90,0.);
    glow+=max(Texture2DSample(StageView,StageViewSampler,saturate(st-du)).rgb-.90,0.);
    glow+=max(Texture2DSample(StageView,StageViewSampler,saturate(st+dv)).rgb-.90,0.);
    glow+=max(Texture2DSample(StageView,StageViewSampler,saturate(st-dv)).rgb-.90,0.);
    float lens=1.-.135*dot(st-.5,st-.5)*2.;
    float3 lit=b.film((hdr+.043*glow)*lens*.87);
    // The inked instrument and bouquet stay upstage of the real sheet but in front of the digital hall.
    float anchored=smoothstep(5.3,14.5,t)*(1.-.65*smoothstep(35.,47.,t));
    float inkDepth=max(objects.r,objects.b)*(.28+.46*(1.-pigment.r));
    lit*=1.-anchored*inkDepth;
    // A second view of the moving stage is reflected in the photographed drinking vessels.
    if(objects.g>.005){
        float2 reflected=float2(.50+.39*sin(14.*p.x+3.8*p.y),.62-1.28*(p.y-.72));
        float3 silver=b.film(Texture2DSample(StageView,StageViewSampler,saturate(reflected)).rgb*.69);
        lit=lerp(lit,silver*(.36+.52*pigment.r)+.12*ivory*pigment.g,objects.g*anchored*.70);
    }
    L=lerp(L,lit,gain*cut);
    float bevel=b.stroke(signedEdge+.003,.0009,aa);
    float cast=exp(-max(-signedEdge,0.)*43.)*(1.-cut);
    float grazing=saturate(.45-.4*x+.25*sin(5.*p.y+t*.21));
    L+=gain*(brass*bevel*(.17+.29*grazing)*(1.-.66*opening)+
        cast*lerp(blue,brass,grazing)*(.025+.065*grazing)*(.52+.48*fibre));
}
// On release, fine sympathetic vibrations cross the real wall outside the open resonator.
float3 notes[4]={TouchA,TouchB,TouchC,TouchD};
[unroll]for(int j=0;j<4;j++){
    float age=t-notes[j].x;if(notes[j].x<0.||age<0.||age>4.7)continue;
    float3 note=notes[j];int group=(int)floor(note.z);
    float2 a=group==0?float2(.167,.58):(group==1?cup:float2(.87,.48));
    float2 v=(p-a)*float2(1.,.80);float r=length(v);
    float d=r-(.34+.35*note.y)*age-.012*(vellum-.5);
    float ray=b.stroke(d,.0014,aa)+.10*exp(-abs(d)*79.);
    L+=lerp(blue,brass,group==1?.17:.85)*ray*exp(-age*.68)*note.y*(.35+.45*fibre)*(1.-.96*cut*gain);
}
float returning=smoothstep(54.8,58.3,t)*(1.-smoothstep(58.85,60.,t));
float cupR=length((p-cup)/float2(.053,.010));
L+=returning*(ivory*.64*b.stroke(cupR-1.,.046,.15)+objects.g*blue*(.11+.66*pigment.g));
L+=returning*inside*brass*pigment.b*smoothstep(.72,.9,p.y)*(.13+.32*Gesture.z);
return saturate(L*Lamp)*(1.-smoothstep(59.6,60.,t));
