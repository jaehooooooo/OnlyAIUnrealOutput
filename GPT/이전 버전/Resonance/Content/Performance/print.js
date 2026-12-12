// All positions use the painted rectangle as a unit square, including the wall beyond it.
const TAU=2*Math.PI, {sin,cos,exp,sqrt,min,max,abs}=Math;
const clamp=x=>min(1,max(0,x));
const ease=x=>{let u=clamp(x);return u*u*(3-2*u)};
const gate=(x,d,attack=.6,release=1.5)=>ease(x/attack)*ease((d-x)/release);
const mix=(a,b,t)=>a+(b-a)*t;
function noise(n){let v=sin(n*127.1+311.7)*43758.5453;return v-Math.floor(v)}
const ink=['#ffd483','#95dbea','#fff1cb'], dusk=['#408a99','#6b83a1','#bd8644'];
const plate=engravings.map(([level,data])=>{
 const xy=data.map(v=>[(v%512)/500,Math.floor(v/512)/400]);
 let x=0,y=0;for(const p of xy){x+=p[0];y+=p[1]}x/=xy.length;y/=xy.length;
 return {level,xy,x,y};
});
function pathPaint(points,color,opacity,width=1,fill=false){
 if(opacity<.009||points.length<2)return;
 g.globalAlpha=min(1,opacity);g.beginPath();
 let q=point(...points[0]);g.moveTo(q[0],q[1]);
 for(let i=1;i<points.length;i++){q=point(...points[i]);g.lineTo(q[0],q[1])}
 if(fill){g.fillStyle=color;g.closePath();g.fill()}else{g.strokeStyle=color;g.lineWidth=width*pixel;g.stroke()}
}
function sample(n,fn){return Array.from({length:n+1},(_,i)=>fn(i/n))}
function ember(x,y,r,color,a){
 if(a<.01)return;let p=point(x,y);g.globalAlpha=min(1,a);g.fillStyle=color;g.beginPath();g.ellipse(...p,r*pixel,r*pixel*.8,0,0,TAU);g.fill()
}
function glow(x,y,r,color,a){
 if(a<.01)return;const [px,py]=point(x,y),q=point(x+r,y),radius=Math.max(1,Math.hypot(q[0]-px,q[1]-py));
 const grad=g.createRadialGradient(px,py,0,px,py,radius);grad.addColorStop(0,color+'db');grad.addColorStop(.17,color+'77');grad.addColorStop(.6,color+'1d');grad.addColorStop(1,color+'00');
 g.globalAlpha=min(1,a);g.fillStyle=grad;g.fillRect(px-radius,py-radius,2*radius,2*radius)
}
function sourceFor(voice,i){if(voice==='string')return [.154,.53];if(voice==='bow')return [.865,.481];return [[.401,.76],[.596,.716],[.678,.861]][i%3]}
function etch(t,m){
 const notes=movements[m];const active=notes.map(([when,pitch,voice],i)=>({age:t-when,origin:sourceFor(voice,i),voice})).filter(n=>n.age>0&&n.age<2.6);
 for(const shape of plate){let light=0,idx=0;
 for(const n of active){const dist=Math.hypot(shape.x-n.origin[0],(shape.y-n.origin[1])*.8),phase=n.age-dist*2.8;
 const a=gate(phase,.86,.14,.68)*exp(-dist*3.3);
 if(a>light){light=a;idx=n.voice==='cup'?1:n.voice==='bow'?2:0}}
 if(light>.06)pathPaint(shape.xy,ink[idx],light*(shape.level<100?.92:.52),shape.level<100?1.6:.95)
 }
 notes.forEach(([when,pitch,voice],i)=>{const a=t-when;if(a<0||a>3)return;const [x,y]=sourceFor(voice,i);
 if(voice==='string'){for(let k=0;k<5;k++)pathPaint(sample(58,u=>[.139+.0054*k+.034*u+.008*exp(-a*2)*sin(u*19-a*19+k)*sin(Math.PI*u),u*.78]),ink[0],gate(a,2.6,.04,2),1.8);
 glow(.151+.029*clamp(a),.78*clamp(a),.07,ink[0],gate(a,1.3,.06,.6))}
 if(voice==='cup'){const r=[.053,.053,.077][i%3];for(let k=0;k<3;k++){let b=a-k*.17;if(b<0)continue;pathPaint(sample(60,u=>[x+(r+b*.063)*cos(TAU*u),y+(.011+b*.016)*sin(TAU*u)-.018*b*b]),ink[1],gate(b,2.3,.08,1.8),1.5)}glow(x,y,r*1.7,ink[1],gate(a,1.6,.02,1.5))}
 if(voice==='bow')glow(x,y,.12,ink[2],gate(a,3,.7,2))
 })
}
// Each broad stroke has a translucent belly, a cut edge and a broken metallic rim.
function ribbon(fn,t,color,depth,opacity,width){
 if(opacity<.01)return;
 const n=56,edge=[],other=[],mid=[];
 for(let j=0;j<=n;j++){let u=j/n,p=fn(u),b=fn(min(1,u+.002)),a=fn(max(0,u-.002)),dx=b[0]-a[0],dy=b[1]-a[1],len=Math.hypot(dx,dy)||1;
 let thick=width*Math.pow(max(0,sin(Math.PI*u)),.82)*(.74+.26*cos(u*11+t));
 const nx=-dy/len*thick,ny=dx/len*thick;
 edge.push([p[0]+nx,p[1]+ny]);other.push([p[0]-nx*.57,p[1]-ny*.57]);mid.push(p)}
 pathPaint(edge.concat(other.slice().reverse()),depth,opacity*.43,1,true);
 pathPaint(edge,color,opacity,1.45);pathPaint(other,color,opacity*.44,.9);
 for(let j=5;j<n-2;j+=8)pathPaint(mid.slice(j,j+3),color,opacity*.69,1)
}
function currents(t,m){
 const birth=[2.0,3.8,4.5][m],clock=t-birth,amount=[19,24,14][m];
 for(let i=0;i<amount;i++){const s=(clock-i*.085)/[12.3,11.6,12.7][m];if(s<0||s>1.5)continue;
 const k=i/(amount-1),side=i%4===0?-1:1,lag=.32+.13*k,alpha=gate(s,1.50,.12,.38);
 const fn=j=>{let u=s-(1-j)*lag;u=max(0,u);
 if(m===0)return [.165+side*u*(1.48+.24*k),.59-.19*sin(u*7.7+k*.8)*ease(u*3)+u*u*(.48-k*1.43)];
 if(m===1){let angle=TAU*(.03+u*.83)+k*.21;return [.566+(.09+u*(.91+.27*k))*cos(angle),.735+(.018+u*(.46+k*.16))*sin(angle)-u*.45]}
 return [.87+side*u*(1.17+.32*k)+.14*sin(u*8+k)*u,.48-u*(.64+.37*k)+u*.27*cos(u*6+k*2)]};
 ribbon(fn,t*.16+i,ink[(i%6===0?m+2:m)%3],dusk[m],alpha*(.52+.43*noise(i+8)),.006+.012*k);
 if(i%3===0){let p=fn(.99);glow(...p,.038,ink[m],alpha*.56)}
 }}
// Branches grow from the actual vase and emerge over both edges of the print.
function branch(t,m,side){
 const age=t-[8,10,4.2][m]-(side<0?1.2:0),life=gate(age,16,.8,3.8);
 if(life<.01)return;
 const reach=ease(age/8.2);
 const stem=u=>[.866+side*(side>0?1.10:1.58)*u+.09*sin(u*7)*u,.48-(side>0?.91:.62)*u+.13*sin(u*8+.4)*u];
 pathPaint(sample(90,j=>stem(j*reach)),ink[0],life*.78,2);
 for(let i=1;i<=21;i++){const root=i/23,turn=i%2===0?1:-1,progress=ease((reach-root)*7);if(progress<.01)continue;
 const origin=stem(root),size=(.067+noise(i*3)*.14)*(side<0?.87:1),angle=side>0?-.76:-2.8;
 const limb=j=>{const a=angle+turn*(.72+j*.76);return [origin[0]+size*j*cos(a),origin[1]+size*j*sin(a)]};
 pathPaint(sample(16,u=>limb(u*progress)),ink[1],life*.67,1.4);
 for(let n=0;n<3;n++){const u=.4+n*.28,open=ease((progress-u+.12)*4);if(open<=0)continue;let p=limb(u);
 floret(p[0],p[1],(.012+.024*noise(i*7+n))*open,i+n+t*.048,life, n===2?7:4,m)}
 }}
function floret(x,y,r,theta,a,count,m){
 for(let k=0;k<count;k++){const b=theta+TAU*k/count,L=r*(.82+.22*cos(k*8)),color=k%4===0?ink[0]:ink[(m===1)?1:2];
 const petal=sample(18,u=>{let z=TAU*u,along=L*(1-cos(z))*.5,across=L*.25*sin(z)*(1-.42*cos(z));return [x+along*cos(b)-across*sin(b),y+along*sin(b)+across*cos(b)]});
 pathPaint(petal,color,a*(.26+.17*sin(k+theta)**2),1,true);pathPaint(petal,color,a*.8,.9)}
 ember(x,y,1.5,ink[0],a)
}
function drift(t,m){
 for(let i=0;i<165;i++){const rnd=noise(i+39),life=(t-(9.5+4.7*rnd+(m===2?-2:0)))/(6.8+2.3*rnd);if(life<0||life>1)continue;
 const a=gate(life,1,.17,.36),side=i%3===0?-1:1,angle=i*2.39996;
 const x=.865+.057*cos(angle)+side*life*(.42+1.27*rnd)+.12*sin(life*6+angle)*life;
 const y=.479+.03*sin(angle)-life*(.47+.85*noise(i+17))+.13*life*sin(life*7+angle);
 if(i%8===0){floret(x,y,.011+.011*rnd,angle+life*2,a,5,m);continue}
 const r=.004+.01*rnd,b=angle+life*3.7;
 const p=sample(12,j=>{const z=j*TAU,l=r*cos(z),e=r*.33*sin(z);return [x+l*cos(b)-e*sin(b),y+l*sin(b)+e*cos(b)]});
 pathPaint(p,ink[i%3],a*.68,1,true);if(i%5===0)glow(x,y,.035,ink[i%3],a*.44)
 }}
function coda(t,m){
 // A last reflected note returns from the wall to the soundboard.
 const a=t-20.8;if(a<0||a>4.9)return;let u=ease(a/3.1);
 for(let j=0;j<32;j++){let q=clamp(u-j*.004),x=mix(1.72,.18,q),y=mix(-.31,.74,q)+.15*sin(q*TAU);
 ember(x,y,1.9-j*.045,ink[m],gate(a,4.9,.3,1.4)*(1-j/36))}
 glow(.18,.74,.14,ink[0],gate(a-2.55,2.3,.55,1.6))
}
function score(t,m){g.lineCap='round';g.lineJoin='round';etch(t,m);impressions[m](t);currents(t,m);if(m===2){branch(t,m,1);branch(t,m,-1)}else if(m===0){branch(t-2,m,1)}drift(t,m);coda(t,m)}


