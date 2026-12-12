const fs=require('fs'),path=require('path'),{png}=require('./raster.cjs');
const dest=process.argv[2],R=44100,T=60,N=R*T,pi=Math.PI,tau=pi*2;
const left=new Float32Array(N),right=new Float32Array(N),pulse=Array.from({length:3},()=>new Float32Array(2048));
const stringNotes=[38,45,50,52,57];
const strings=stringNotes.map(()=>new Float32Array(2048));
const glasses=Array.from({length:3},()=>new Float32Array(2048));
const strikes=[[],[],[]];
const events=Array.from({length:7},()=>[]);
function onset(id,time,level){events[id].push({time,level:Math.min(1,Math.max(.23,level))});}
let seed=4721;const random=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/2147483648-1);
function tone(kind,time,midi,length,amp,pan){
 const id=kind===0?0:kind===1?(pan<-.15?1:pan<.18?2:3):kind===2?(pan>.25?4:5):6;
 onset(id,time,amp*1.65);
 const f=440*2**((midi-69)/12),start=Math.round(time*R),len=Math.min(Math.floor(length*R),N-start);
 const delay=new Float32Array(Math.max(5,Math.round(R/f-.5)));for(let i=0;i<delay.length;i++)delay[i]=random();
 let ph=0,last=0,body=0,air=0;const l=Math.sqrt((1-pan)/2),r=Math.sqrt((1+pan)/2);
 for(let j=0;j<len;j++){
 let t=j/R,s=0;ph+=tau*f/R*(1+(kind===2?.0022*Math.sin(29*t+.4):0));
 if(kind===0){let k=j%delay.length,next=(k+1)%delay.length,v=delay[k];delay[k]=.4982*(v+delay[next]);body+=.09*(v-body);s=.70*body+.16*v+.14*Math.sin(ph)*Math.exp(-t*1.6);s*=Math.min(1,t*155)}
 if(kind===1){for(const [freq,weight,decay] of [[1,.48,.95],[1.004,.23,1.25],[2.68,.16,1.8],[4.09,.09,2.4],[6.71,.04,3.8]])s+=weight*Math.sin(ph*freq)*Math.exp(-t*decay);s*=Math.min(1,t*195)}
 if(kind===2){air=.97*air+.03*random();s=(.62*Math.sin(ph)+.194*Math.sin(2*ph+.45)+.099*Math.sin(3*ph)+.05*Math.sin(5*ph)+.12*air)*Math.sin(pi*t/length)**1.35}
 if(kind===3){let n=random();air=.98*air+.02*n;body=.80*body+.20*n;s=(body-air)*(.4+.6*Math.sin(97*t+.9*Math.sin(19*t))**2)*Math.sin(pi*t/length)**2}
 s*=amp*Math.min(1,(len-j)/(R*.12));left[start+j]+=s*l;right[start+j]+=s*r;
 }
 if(kind<3)for(let j=0;j<2048;j++){let t=T*j/2047-time;if(t>=0&&t<length){let e=kind===2?Math.sin(pi*t/length):Math.exp(-t*(kind===1?1.1:1.7));pulse[kind][j]=Math.min(1,pulse[kind][j]+e*Math.min(1,amp*2.5))}}
 if(kind===0 || kind===1){
   const lane=pan<-.15?0:pan<.18?1:2;
   const curve=kind===0?strings[stringNotes.indexOf(midi)]:glasses[lane];
   if(kind===1)strikes[lane].push(time);
   for(let j=Math.ceil(time*2047/T);j<2048;j++){
     const age=T*j/2047-time;
     if(age>=length)break;
     curve[j]=Math.max(curve[j],Math.min(1,amp*2.7)*Math.exp(-age*(kind===0?1.28:1.6)));
   }
 }
}
// One bass string supplies D and its harmonics. The glasses keep the fifth after the bass disappears.
for(const [t,n,a] of [[.16,38,.92],[1.42,45,.52],[3.74,50,.85],[5.55,38,.58],[7.23,52,.65],[9.62,57,.72],[11.82,45,.62],[14.72,50,.8],[17.88,38,.9],[20.44,57,.31],[34.72,45,.44],[40.48,50,.41],[48.32,57,.53],[54.25,45,.54],[56.96,38,.77]])tone(0,t,n,3.2,a,-.58);
for(const [t,n,p] of [[10.23,69,-.2],[18.72,62,-.27],[20.02,69,.05],[21.44,74,.36],[23.91,66,-.46],[25.33,69,.03],[26.07,76,.38],[27.78,62,-.51],[29.28,73,.2],[31.16,69,-.16],[34.34,74,.43],[36.97,62,.12],[43.23,74,.52],[47.74,76,-.35],[52.81,69,.22],[56.18,62,.04]])tone(1,t,n,4,.34,p);
for(const [t,n,d,a,p] of [[1.92,38,6.2,.16,-.46],[6.29,45,7.7,.21,-.22],[10.44,50,6.7,.18,.03],[14.26,52,4.4,.14,.24],[21.7,50,5.8,.17,.14],[26.9,45,7,.16,-.18],[31.1,55,5.2,.16,.32],[37.5,50,8,.24,-.2],[39.7,57,7.3,.18,.36],[42.7,62,7.8,.17,.52],[45.1,66,6.4,.13,-.08],[49.2,52,5.9,.20,-.34],[52.4,50,5.6,.21,.14]])tone(2,t,n,d,a,p);
for(const [t,d,p] of [[.4,2,-.68],[5.4,2.6,-.55],[15.9,2.9,-.4],[19.2,2.3,-.1],[35.5,3.5,.2],[40,2.4,.6],[48.2,3.8,.55],[54.7,2.4,-.2]])tone(3,t,24,d,.13,p);
// Stereo foley for folding, grazing the lower bevel, and pulling a new impression.
// The light reads the pressure of these performances from the same score atlas.
const paperVoices=Array.from({length:3},()=>new Float32Array(2048));
function paperStroke(voice,onset,duration,level,fromPan,toPan){
 events[[0,4,6][voice]].push({time:onset,level:.42});
 const first=Math.round(onset*R), count=Math.min(N-first,Math.floor(duration*R));
 let body=0,surface=0,phase=0;
 for(let j=0;j<count;j++){
  const u=j/count, age=j/R, pan=fromPan+(toPan-fromPan)*u;
  const envelope=Math.sin(Math.PI*u)**.84;
  const friction=.65+.35*Math.cos(tau*(3*u+1.24*u*u));
  const noise=random();
  body+=(noise-body)*(.027+.019*u);
  surface+=(noise-surface)*(.20+.09*u);
  phase+=tau*(voice===1?242+68*u:112+39*u)/R;
  const fibres=(surface-body)*(.66+.34*Math.sin(phase+.8*Math.sin(11*age)));
  const wood=Math.sin(phase)*Math.exp(-13*age)*Math.min(1,age*130);
  const sample=level*(envelope*friction*fibres+.12*wood);
  left[first+j]+=sample*Math.sqrt((1-pan)/2);
  right[first+j]+=sample*Math.sqrt((1+pan)/2);
 }
 for(let x=Math.ceil(onset*2047/T);x<2048;x++){
  const u=(x*T/2047-onset)/duration;
  if(u>=1)break;
  paperVoices[voice][x]=Math.max(paperVoices[voice][x],Math.sin(pi*u)**.84*(.65+.35*Math.cos(tau*(3*u+1.24*u*u))));
 }
}
for(const cue of [[0,.6,1.3,.31,-.16,-.45],[0,3.1,2.05,.23,-.3,-.78],
 [1,19.4,2.9,.19,.18,.60],[1,32.55,2.6,.17,.30,-.34],
 [2,49.1,2.3,.22,-.16,-.53],[2,55.68,.84,.24,-.65,-.74]])paperStroke(...cue);
// Three stops breathe at different speeds. Their entries follow the camera through the nave.
function stop(onset,duration,note,level,pan,attack){
 events[note<37?4:5].push({time:onset,level:Math.min(1,level*3.2)});
 const hz=440*2**((note-69)/12),start=Math.round(onset*R);
 const size=Math.min(Math.floor(duration*R),N-start);
 let air=0;
 for(let j=0;j<size;j++){
   const t=j/R,remaining=(size-j)/R,phase=tau*hz*t+.028*Math.sin(t*3.7);
   const env=(1-Math.exp(-t/attack))*Math.min(1,remaining/1.7)**1.5;
   const colour=.43+.57*(.5+.5*Math.sin(.44*t+onset*.31));
   air=.986*air+.014*random();
   const pipe=.64*Math.sin(phase)+.20*Math.sin(phase*2.002+.14)+
      colour*(.15*Math.sin(phase*3.001-.07)+.065*Math.sin(phase*5.006))+.19*air;
   const v=level*env*pipe;
   left[start+j]+=v*Math.sqrt((1-pan)/2);
   right[start+j]+=v*Math.sqrt((1+pan)/2);
 }
}
for(const cue of [[3.4,13.6,26,.18,-.15,2.1],[8.9,15.9,45,.13,.42,2.8],
 [14.3,12.9,38,.18,-.42,2.],[18.1,12.3,52,.12,.5,2.6],
 [23.6,13.,33,.21,.12,1.9],[27.4,11.3,50,.17,-.49,2.4],
 [31.6,13.1,38,.22,-.12,1.7],[35.5,13.9,45,.18,.44,2.],
 [38.7,11.1,54,.13,-.57,1.8],[41.8,10.8,57,.12,.61,2.3],
 [44.6,11.1,26,.26,-.05,1.45],[45.1,10.2,50,.20,.28,1.65],
 [46.6,8.9,62,.095,-.30,2.2],[51.6,7.8,45,.14,-.21,.95],[54.25,5.3,38,.15,.1,1.2]])stop(...cue);
// The bouquet hands a quiet D-major harmonic to the folded wall; the last four answers travel home.
for(const [when,pitch,level,pan] of [
 [4.05,69,.16,-.52],[5.70,74,.14,-.20],[7.55,78,.14,.19],[9.80,81,.17,.65],
 [53.1,81,.14,.68],[54.3,78,.12,.32],[55.7,74,.12,-.07],[57.25,69,.16,-.46]
])tone(1,when,pitch,2.25,level,pan);
const fundamental=[146.832,220,329.628,440,110,185,554.365];
const partials=[[1,2.003,3.001,4.012],[1,2.72,4.16,6.13],[1,2.045,3.98,7.03],[1,1.49,3.28,5.71],
 [1,1.996,2.991,4.014],[1,2.001,3.,5.],[1,1.253,2.52,4.18]];
function voice(id,t,hz){
 const rise=1-Math.exp(-t*([110,180,235,260,38,10,75][id]));
 let v=0;
 for(let k=0;k<4;k++){
  const drift=id===5?.025*Math.sin(t*21.):.006*Math.sin(t*7.1+k);
  v+=[.64,.217,.097,.048][k]*Math.exp(-t*([1.5,1.38,1.29,2.05,1.36,1.03,2.64][id])*(1.+k*.35))*Math.sin(t*tau*hz*partials[id][k]+drift);
 }
 return rise*v;
}
const pans=[-.55,-.18,-.36,-.10,.36,.01,.52];
function soundObject(id,time,level,hz){
 const start=Math.round(time*R),len=Math.min(Math.round(R*2.8),N-start);
 for(let j=0;j<len;j++){const v=level*voice(id,j/R,hz)*Math.min(1,(len-j)/(.18*R));
  left[start+j]+=v*Math.sqrt((1-pans[id])/2);right[start+j]+=v*Math.sqrt((1+pans[id])/2);}
}
// Each closing chord strikes the seven engraved objects on the same sample.
for(const [time,ratio,gain] of [[46.2,1,.78],[49.25,.89090,.83],[52.35,1.12246,.90],[55.40,.94387,.82],[58.0,1,.72]]){
 for(let id=0;id<7;id++){soundObject(id,time,gain*(id===0?.136:.087),fundamental[id]*ratio);onset(id,time,gain);}
}
function room(){
 let a=0,b=0;for(let i=0;i<N;i++){if(i>1423)left[i]+=.13*right[i-1423];if(i>2017)right[i]+=.11*left[i-2017];if(i>6481){a+=.28*(right[i-6481]-a);left[i]+=.28*a}if(i>7703){b+=.24*(left[i-7703]-b);right[i]+=.26*b}}
}
function wav(name,l,r){
 let peak=.001;for(let i=0;i<l.length;i++)peak=Math.max(peak,Math.abs(l[i]),Math.abs(r[i]));
 let b=Buffer.alloc(44+l.length*4);b.write('RIFF');b.writeUInt32LE(b.length-8,4);b.write('WAVEfmt ',8);b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(2,22);b.writeUInt32LE(R,24);b.writeUInt32LE(R*4,28);b.writeUInt16LE(4,32);b.writeUInt16LE(16,34);b.write('data',36);b.writeUInt32LE(b.length-44,40);
 for(let i=0;i<l.length;i++){let gain=26000/peak*Math.min(1,(l.length-i)/(.3*R));b.writeInt16LE(Math.round(l[i]*gain),44+4*i);b.writeInt16LE(Math.round(r[i]*gain),46+4*i)}
 fs.writeFileSync(path.join(dest,name+'.wav'),b)
}
room();wav('Chamber',left,right);
for(const lane of events)lane.sort((a,b)=>a.time-b.time);
// Three most recent voices per object. 16-bit timestamps preserve smooth travel between frames.
png(path.join(dest,'WaveScore.png'),2048,21,(x,y)=>{
 const time=x*60/2047,idx=Math.floor(y/3),offset=y%3;
 const found=events[idx].filter(e=>e.time<=time+1e-8).at(-1-offset);
 if(!found)return [255,255,0,255];
 const q=Math.round(found.time/64*65534);
 return [q>>8,q&255,found.level*255,255];
});
// Two identical texel rows per band prevent interpolation between instruments.
// Read strike ages at the nearest time sample so a reset cannot create a phantom flight.
png(path.join(dest,'Envelope.png'),2048,16,(x,y)=>{
 const band=Math.floor(y/2);
 if(band>=5)return paperVoices.map(ch=>255*ch[x]);
 if(band===4)return strikes.map(events=>{
   const time=x*T/2047, last=events.findLast(onset=>onset<=time);
   return last===undefined?255:Math.min(1,(time-last)/3.2)*255;
 });
 const lanes=[pulse,strings.slice(0,3),[strings[3],strings[4],pulse[0]],glasses][band];
 return lanes.map(curve=>255*curve[x]);
});
left.fill(0);right.fill(0);tone(0,0,50,1.8,.78,-.21);tone(1,.018,62,1.7,.18,.46);room();wav('Contact',left.subarray(0,2*R),right.subarray(0,2*R));
for(let id=0;id<7;id++){
 const n=Math.round(2.8*R),l=new Float32Array(n),r=new Float32Array(n);
 for(let j=0;j<n;j++){const v=voice(id,j/R,fundamental[id])*Math.min(1,(n-j)/(.25*R));l[j]=v*Math.sqrt((1-pans[id])/2);r[j]=v*Math.sqrt((1+pans[id])/2);}
 wav('Voice'+id,l,r);
}
