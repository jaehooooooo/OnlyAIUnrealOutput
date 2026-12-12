// Reflection cards for the instrument maker's dark studio. Native punctual lights
// supply moving specular highlights, cast shadows and the anisotropic-looking long glints.
float3 n=normalize(N),v=normalize(V),r=reflect(-v,n);
float rib=pow(saturate(.5+.5*cos(P.z*.31+P.y*.12)),14.);
float grazing=pow(1.-saturate(abs(dot(n,v))),3.);
float topCard=exp(-abs(r.z-.71)*8.)*(.38+.62*saturate(r.y*.7+.5));
float sideCard=exp(-abs(r.y+.79)*9.)*smoothstep(-.55,.26,r.z);
float sliver=exp(-abs(r.z-.235+.11*r.x)*39.);
float3 environment=float3(.085,.13,.18)+topCard*float3(.85,.63,.35)+sideCard*float3(.12,.66,1.16)+sliver*float3(.97,.76,.44);
float spatial=abs(P.x-Front);
float chase=Beat*(.72*exp(-spatial*.0065)+.39*exp(-abs(spatial-70.)*.036));
return Tint*(Glow+.042+Metal*environment*(.46+.49*grazing)*(1.-.09*rib))
     +chase*(.23+Glow*.61+Metal*.22)*lerp(float3(.64,.26,.073),float3(.25,.66,.82),saturate(P.y*.0019+.5));
