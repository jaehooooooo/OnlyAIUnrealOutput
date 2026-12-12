// Three impressions released by the still life. Each has a different silhouette on the wall.
const instrument=plate.filter(s=>s.x<.312 && s.y>.378 && s.y<.918 && s.xy.length>5);
function instrumentImpression(t){
 const age=t-4.2,appear=gate(age,14.8,2.9,3.8);if(!appear)return;
 const slide=ease(age/6.7);
 // Swing the instrument body open like a second impression of the same plate.
 function lift(x,y,layer){
 const a=-.16-.37*slide+.024*layer,dx=(x-.17)*1.92,dy=(y-.68)*1.53;
 return [mix(.17,-.48,slide)+dx*cos(a)-dy*sin(a)-.018*layer*slide,
 mix(.68,.54,slide)+dx*sin(a)+dy*cos(a)+.011*layer*slide]}
 for(const layer of [2,1,0]){
 for(const s of instrument){const reveal=ease((age*.34-(s.y-.37)*1.3)*2.5);
 if(reveal===0)continue;let p=s.xy.map(([x,y])=>lift(x,y,layer));
 pathPaint(p,layer===0?ink[0]:dusk[layer-1],appear*reveal*(layer===0?.74:.34),layer===0?1.6:2.8)
 }}
 for(let k=0;k<5;k++){let a=lift(.157+.006*k,.38,0),b=lift(.18+.006*k,.78,0);
 pathPaint(sample(45,u=>[mix(a[0],b[0],u)+.007*sin(u*15-age*4)*sin(Math.PI*u),mix(a[1],b[1],u)]),ink[2],appear,1.5)}
}
function waterImpression(t){
 const age=t-4.1,a=gate(age,16,2.1,3);if(!a)return;const travel=ease(age/6),x=mix(.596,-.34,travel),y=mix(.714,.49,travel),rx=.06+.33*travel,ry=.012+.30*travel;
 glow(x,y,rx*1.34,'#67abd3',a*.38);
 // Intersect two families of travelling waves within the lens of a glass.
 for(let k=0;k<57;k++){let v=(k+.5)/57*2-1,span=sqrt(1-v*v),edgeNoise=noise(k);
 const fn=u=>{let s=(2*u-1)*span,bend=sin((s*2.9+v*2.2)*Math.PI-age*.77)*sin(Math.PI*u)*.105;
 return [x+rx*(s+.049*sin(6*v+age*.54)*(1-s*s)),y+ry*(v+bend+.063*sin(s*12-v*8+age)*sin(u*Math.PI))]};
 const caustic=(.5+.5*cos(v*17-age*.65))**3;
 pathPaint(sample(54,fn),caustic>.35?ink[1]:'#648fb9',a*(.14+.74*caustic),1+caustic*2.8);
 if(k%4===0){let u=(age*.069+edgeNoise)%1,p=fn(u);ember(...p,1.6,ink[2],a*.8)}
 }
 for(let j=0;j<4;j++){let turn=age*.052+j*.79;
 pathPaint(sample(70,u=>{let z=turn+u*(2.7+.6*j),d=1+j*.017;return [x+rx*d*cos(z),y+ry*d*sin(z)]}),j===2?ink[0]:ink[1],a*(.8-j*.13),1.5)}
}
function flowerImpression(t){
 const age=t-6.4,a=gate(age,14.8,2.5,3.5);if(!a)return;
 const spread=ease(age/5.6),x=mix(.86,1.58,spread),y=mix(.48,.39,spread);
 // A magnified flower head is built from little dry-brush cuts, one petal at a time.
 const stem=sample(70,u=>[mix(.862,x,u)+.105*sin(u*Math.PI),mix(.48,y,u)-.24*sin(u*Math.PI)]);
 pathPaint(stem,ink[0],a*.72,2.4);
 for(let k=0;k<13;k++){let bloom=ease((age-.11*k)/3.9);if(!bloom)continue;
 const angle=k*TAU/13+age*.035,reach=(.15+.14*noise(91+k))*bloom,twist=.24*sin(k*9.4+.2*age);
 const fn=(u,offset)=>{let along=reach*u,b=angle+twist*u,width=reach*.28*sin(Math.PI*u)**.8;
 return [x+along*cos(b)-width*offset*sin(b),y+(along*sin(b)+width*offset*cos(b))*1.22]};
 let top=sample(30,u=>fn(u,1)),bot=sample(30,u=>fn(1-u,-1));
 pathPaint(top.concat(bot),k%3===0?'#bc8952':'#a6a492',a*.48,1,true);
 pathPaint(top,ink[2],a*.89,1.5);pathPaint(bot,ink[0],a*.58,1.1);
 for(let j=0;j<8;j++){const phase=noise(j+k*10),v=(j-3.5)/4;
 pathPaint(sample(14,u=>fn(.14+phase*.16+u*.53,v*(1-u*.48))),j%3===0?ink[2]:ink[0],a*(.25+.26*phase),.9)}
 }
 for(let j=0;j<47;j++){let r=sqrt(j/47)*.033*spread,z=j*2.39996;ember(x+r*cos(z),y+r*sin(z),1.1+noise(j)*1.1,ink[j%3],a)}
}
const impressions=[instrumentImpression,waterImpression,flowerImpression];
