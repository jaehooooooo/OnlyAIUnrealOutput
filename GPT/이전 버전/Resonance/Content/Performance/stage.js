'use strict';
const canvas=document.querySelector('canvas'),g=canvas.getContext('2d',{alpha:false}),tip=document.querySelector('aside');
const defaults=[[.33,.26],[.67,.26],[.67,.74],[.33,.74]];
let registration=false;
let corners=defaults.map(p=>p.slice()),align=false,selected=0,drag=false;
let w,h,pixel,H,begin=-1,movement=-1,impulses=[],lastTouch=-10,pulseCount=0,ac;
const tracks=[1,2,3].map(i=>{let a=new Audio('movement-'+i+'.wav');a.preload='auto';return a});
let master=.82,muted=false;
function matrix(p){
 const [a,b,c,d]=p,dx=b[0]-c[0],ex=d[0]-c[0],dy=b[1]-c[1],ey=d[1]-c[1];
 const sx=a[0]-b[0]+c[0]-d[0],sy=a[1]-b[1]+c[1]-d[1],det=dx*ey-ex*dy;
 if(Math.abs(det)<.001)return null;
 const u=(sx*ey-ex*sy)/det,v=(dx*sy-sx*dy)/det;
 if([[-1,-1],[2,-1],[2,2],[-1,2]].some(([x,y])=>1+u*x+v*y<.19))return null;
 return [b[0]*(1+u)-a[0],d[0]*(1+v)-a[0],a[0],b[1]*(1+u)-a[1],d[1]*(1+v)-a[1],a[1],u,v]
}
function valid(p){return Array.isArray(p)&&p.length===4&&p.every(v=>Array.isArray(v)&&v.length===2&&v.every(n=>Number.isFinite(n)&&n>=0&&n<=1))&&p.every((a,i)=>{let b=p[(i+1)%4],c=p[(i+2)%4];return (b[0]-a[0])*(c[1]-b[1])-(b[1]-a[1])*(c[0]-b[0])>.002})&&matrix(p)}
try{let p=JSON.parse(localStorage.harmonyCorners);if(valid(p))corners=p}catch(e){}
try{const v=Number.parseFloat(localStorage.harmonyLight);if(Number.isFinite(v))master=Math.min(1,Math.max(.22,v));muted=localStorage.harmonyMute==='1'}catch(e){}
function save(){try{localStorage.harmonyCorners=JSON.stringify(corners);localStorage.harmonyLight=master;localStorage.harmonyMute=muted?'1':'0'}catch(e){}}
function resize(){w=canvas.width=Math.round(innerWidth*devicePixelRatio);h=canvas.height=Math.round(innerHeight*devicePixelRatio);pixel=Math.max(.65,h/1100);H=matrix(corners)}
function point(x,y){let z=1+H[6]*x+H[7]*y;return [(H[0]*x+H[1]*y+H[2])*w/z,(H[3]*x+H[4]*y+H[5])*h/z]}
function place(x,y){let p=corners.map(q=>q.slice());p[selected]=[Math.max(.005,Math.min(.995,x)),Math.max(.005,Math.min(.995,y))];if(valid(p)){corners=p;H=matrix(p);save()}}
function setAlign(value){align=value;tip.hidden=!align;document.body.style.cursor=align?'crosshair':'none'}
function stop(){if(movement>=0){tracks[movement].pause();tracks[movement].currentTime=0}begin=-1;impulses=[]}
function perform(){movement=(movement+1)%3;begin=performance.now();pulseCount=0;lastTouch=-10;
 const a=tracks[movement];a.muted=muted;a.currentTime=0;a.play().catch(()=>{});if(!ac){try{ac=new AudioContext()}catch(e){}}if(ac)ac.resume().catch(()=>{})}
function touch(t){
 if(t-lastTouch<.27||t>24.8)return;
 const i=pulseCount++%3,[x,y]=[[.164,.57],[.595,.714],[.865,.48]][i];
 const prev=impulses[impulses.length-1];impulses.push({x,y,i,t,from:prev?[prev.x,prev.y]:null});lastTouch=t;
 if(muted||!ac)return;let time=ac.currentTime,base=[146.83,130.81,196][movement]*[1,3,2.5][i];
 for(let k=1;k<=3;k++){let o=ac.createOscillator(),v=ac.createGain();o.frequency.value=base*(k===3?3.01:k);v.gain.setValueAtTime(.0001,time);v.gain.exponentialRampToValueAtTime(.085/(k*k),time+.014);v.gain.exponentialRampToValueAtTime(.0001,time+1.7/k);o.connect(v);v.connect(ac.destination);o.onended=()=>{o.disconnect();v.disconnect()};o.start();o.stop(time+1.8)}
}
function touchLight(t){impulses=impulses.filter(n=>t-n.t<2.3);for(let n of impulses){let a=t-n.t;if(a<0)continue;reply(n,a,n.from);glow(n.x,n.y,.11,ink[n.i],gate(a,1.6,.035,1.4));for(let k=0;k<12;k++){let th=k*TAU/12+n.i,u=a*(.24+.09*noise(k));let x=n.x+u*cos(th),y=n.y+u*.67*sin(th)-.04*a*a;pathPaint([[mix(n.x,x,.78),mix(n.y,y,.78)],[x,y]],ink[n.i],gate(a,2,.03,1.6),1.4);ember(x,y,2.2,ink[2],gate(a,2,.04,1.5))}}}
function clockTime(now){return (now-begin)/1000}
function calibrate(){
 if(registration){for(const shape of plate)pathPaint(shape.xy,shape.level<100?ink[0]:ink[1],shape.level<100?.77:.36,1.4)}
 pathPaint([[0,0],[1,0],[1,1],[0,1],[0,0]],ink[1],.9,1.5);
 pathPaint([[.15,0],[.183,.78]],ink[0],.95,2);
 for(const [x,y,r] of [[.401,.76,.052],[.595,.715,.052],[.678,.861,.078]])pathPaint(sample(50,u=>[x+r*cos(TAU*u),y+.011*sin(TAU*u)]),ink[2],.9,1.5);
 for(let i=0;i<4;i++){const [x,y]=corners[i],a=x*w,b=y*h;g.globalAlpha=1;g.fillStyle=ink[i===selected?0:1];g.fillRect(a-5*pixel,b-5*pixel,10*pixel,10*pixel);g.font=Math.round(18*pixel)+'px sans-serif';g.fillText(String(i+1),a+10*pixel,b-10*pixel)}
}
function render(now){
 g.globalAlpha=1;g.fillStyle='#000';g.fillRect(0,0,w,h);
 if(align)calibrate();else if(begin>=0){const t=clockTime(now);if(t>=26){stop()}else{score(t,movement);touchLight(t);if(master<1){g.globalAlpha=1-master;g.fillStyle='#000';g.fillRect(0,0,w,h)}}}
}
function frame(now){render(now);requestAnimationFrame(frame)}
window.addEventListener('keydown',e=>{
 if(e.repeat&&!e.key.startsWith('Arrow'))return;
 if(e.code==='Escape'){stop();setAlign(false);return}
 if(e.code==='KeyC'&&begin<0){setAlign(!align);return}
 if(e.code==='KeyM'){muted=!muted;tracks.forEach(a=>a.muted=muted);save();return}
 if(e.code==='BracketLeft'||e.code==='BracketRight'){master=Math.max(.22,Math.min(1,master+(e.code==='BracketRight'?.07:-.07)));save();return}
 if(align){if(e.code==='KeyG'&&!e.repeat){registration=!registration;return}if(/^[1-4]$/.test(e.key))selected=Number(e.key)-1;if(e.key.startsWith('Arrow')){e.preventDefault();const [x,y]=corners[selected],n=e.shiftKey?10:1;place(x+n*((e.key==='ArrowRight')-(e.key==='ArrowLeft'))/innerWidth,y+n*((e.key==='ArrowDown')-(e.key==='ArrowUp'))/innerHeight)}return}
 if(e.code==='Space'){e.preventDefault();if(begin<0)perform();else touch(clockTime(performance.now()))}
});
canvas.onpointerdown=e=>{if(!align)return;let ds=corners.map(([x,y])=>Math.hypot(x*innerWidth-e.clientX,y*innerHeight-e.clientY));selected=ds.indexOf(Math.min(...ds));drag=true;canvas.setPointerCapture(e.pointerId);place(e.clientX/innerWidth,e.clientY/innerHeight)};
canvas.onpointermove=e=>{if(drag)place(e.clientX/innerWidth,e.clientY/innerHeight)};canvas.onpointerup=canvas.onpointercancel=()=>drag=false;
window.onresize=resize;resize();requestAnimationFrame(frame);


