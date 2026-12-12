// Render the three original stereo scores. Run with Node from any directory.
const fs=require('node:fs'),path=require('node:path');
const dir=path.join(__dirname,'../Content/Performance');
const rate=32000, duration=26, tau=2*Math.PI;
const scores=[
 [[0,38,'string'],[.9,45,'string'],[2.1,50,'string'],[3.4,57,'cup'],[4.35,62,'cup'],[5.45,69,'cup'],[6.8,50,'bow'],[8.6,57,'bow'],[10.1,64,'cup'],[11.4,69,'bow'],[13,62,'string'],[14.4,57,'cup'],[16.2,54,'bow'],[18.6,50,'string'],[21.2,62,'cup']],
 [[0,60,'cup'],[.8,67,'cup'],[1.75,72,'cup'],[3,48,'string'],[4,55,'string'],[5.8,62,'cup'],[7,60,'bow'],[8.8,67,'bow'],[10.7,74,'cup'],[12,63,'bow'],[13.6,70,'cup'],[15.3,67,'bow'],[17.5,55,'string'],[19.4,48,'bow'],[21.3,67,'cup']],
 [[0,43,'bow'],[1.2,50,'string'],[2.6,55,'string'],[3.9,62,'cup'],[5,67,'cup'],[6.2,71,'cup'],[8,55,'bow'],[9.5,62,'bow'],[11,66,'cup'],[12.6,71,'bow'],[14,74,'cup'],[15.7,62,'string'],[17.3,55,'bow'],[19.4,50,'string'],[21.4,67,'cup']]
];
for(const [movement,notes] of scores.entries()){
 const left=new Float32Array(rate*duration),right=new Float32Array(left.length);
 let seed=337+movement;function noise(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/2147483648-1}
 for(const [i,[when,midi,voice]] of notes.entries()){
 const f=440*Math.pow(2,(midi-69)/12),offset=Math.round(when*rate),pan=voice==='cup'?.25+.22*Math.sin(i):voice==='string'?-.53:.17*Math.sin(i);
 const delay=new Float32Array(Math.max(2,Math.round(rate/f-.5)));for(let j=0;j<delay.length;j++)delay[j]=noise()*.52;
 let phase=0,low=0;
 const length=voice==='bow'?4.8:3.9;
 for(let j=0;j<Math.min(rate*length,left.length-offset);j++){let t=j/rate,s=0;
 if(voice==='string'){const k=j%delay.length,next=(k+1)%delay.length;let dry=delay[k];delay[k]=.4987*(dry+delay[next]);s=(dry*1.2+.092*Math.sin(t*tau*f)*Math.exp(-t*2.3))*Math.min(1,t*170)}
 if(voice==='cup'){for(const [ratio,gain,fall] of [[1,.27,1.45],[2.72,.085,2.2],[4.11,.044,3.9],[5.76,.02,5.4]])s+=gain*Math.exp(-t*fall)*Math.sin(t*tau*f*ratio);s*=Math.min(1,t*240)}
 if(voice==='bow'){phase+=tau*f/rate*(1+.002*Math.sin(t*31));low=.94*low+.06*noise();s=(Math.sin(phase)+.26*Math.sin(2*phase+.3)+.15*Math.sin(3*phase)+.07*Math.sin(5*phase)+.11*low)*.145*Math.sin(Math.PI*t/length)**1.5}
 const idx=offset+j;left[idx]+=s*Math.sqrt((1-pan)/2);right[idx]+=s*Math.sqrt((1+pan)/2);
 }}
 // Cross-feed short early reflections into a sparse, damped stereo tail.
 for(let i=0;i<left.length;i++){if(i>3459)left[i]+=.21*right[i-3459];if(i>4357)right[i]+=.23*left[i-4357];if(i>6361)left[i]+=.19*left[i-6361];if(i>7331)right[i]+=.17*right[i-7331]}
 let peak=.001;for(let i=0;i<left.length;i++)peak=Math.max(peak,Math.abs(left[i]),Math.abs(right[i]));
 const out=Buffer.alloc(44+left.length*4);out.write('RIFF');out.writeUInt32LE(out.length-8,4);out.write('WAVEfmt ',8);out.writeUInt32LE(16,16);out.writeUInt16LE(1,20);out.writeUInt16LE(2,22);out.writeUInt32LE(rate,24);out.writeUInt32LE(rate*4,28);out.writeUInt16LE(4,32);out.writeUInt16LE(16,34);out.write('data',36);out.writeUInt32LE(out.length-44,40);
 for(let i=0;i<left.length;i++){const v=27000/peak*Math.min(1,(left.length-i)/rate);out.writeInt16LE(Math.round(left[i]*v),44+4*i);out.writeInt16LE(Math.round(right[i]*v),46+4*i)}
 fs.writeFileSync(path.join(dir,'movement-'+(movement+1)+'.wav'),out);
}
fs.writeFileSync(path.join(dir,'cues.js'),'const movements='+JSON.stringify(scores)+';');
