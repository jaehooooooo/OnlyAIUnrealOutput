struct SurfaceNoise {
 float h(float2 p){return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453);}
 float n(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3.-2.*f);return lerp(lerp(h(i),h(i+float2(1,0)),f.x),lerp(h(i+float2(0,1)),h(i+1.),f.x),f.y);}
};
SurfaceNoise noise;
float2 q=float2(P.x*.025+P.z*.019,P.y*.046+P.z*.023);
float warp=noise.n(q*.27)+.32*noise.n(q*.84);
float grit=noise.n(q*3.7);
if(Metal<.28){
 float growth=.5+.5*cos(q.y*8.+2.*q.x+warp*19.);
 float pores=smoothstep(.48,.87,grit)*pow(growth,5.);
 return Tint*(.62+.46*growth+.24*warp-.29*pores);
}
if(Metal>.42 && Metal<.60){
 float plane=.8*noise.n(P.xy*.007)+.45*noise.n(P.xy*.023)+.12*grit;
 float seam=exp(-abs(plane-.68)*64.)*(.32+.68*grit);
 return Tint*(.56+.45*plane)+float3(.048,.077,.081)*seam;
}
return Tint*(.84+.14*warp+.08*grit);
