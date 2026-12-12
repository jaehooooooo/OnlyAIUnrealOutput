// Input is the rectified painted rectangle from the owner's room photograph (32-bit BMP).
const fs=require('fs'),path=require('path'),{png}=require('./raster.cjs');
const [source,dest]=process.argv.slice(2),bmp=fs.readFileSync(source);
let w=bmp.readInt32LE(18),h=bmp.readInt32LE(22),bytes=bmp.readUInt16LE(28)/8,stride=Math.ceil(w*bytes/4)*4,offset=bmp.readUInt32LE(10);
const gray=new Float32Array(w*h);
function pix(x,y){return offset+(h-1-y)*stride+x*bytes}
for(let i=0;i<gray.length;i++){let j=pix(i%w,Math.floor(i/w));gray[i]=.21*bmp[j+2]+.72*bmp[j+1]+.07*bmp[j]}
const at=(x,y)=>gray[Math.max(0,Math.min(h-1,y))*w+Math.max(0,Math.min(w-1,x))];
const shape=points=>(x,y)=>{let inside=false;for(let i=0,j=points.length-1;i<points.length;j=i++){const [a,b]=points[i],[c,d]=points[j];if((b>y)!==(d>y)&&x<(c-a)*(y-b)/(d-b)+a)inside=!inside}return inside};
const violin=shape([[17,0],[109,0],[116,16],[102,22],[92,20],[92,32],[112,33],[116,43],[92,47],[95,154],[111,158],[124,166],[134,186],[139,210],[129,224],[126,237],[133,249],[143,258],[141,268],[151,300],[154,324],[146,341],[144,353],[131,360],[94,365],[74,360],[51,352],[45,343],[40,324],[43,304],[48,294],[50,280],[42,273],[45,267],[55,259],[56,243],[51,230],[42,222],[35,228],[36,205],[38,189],[44,173],[55,164],[72,158],[68,52],[37,51],[29,46],[20,44],[18,34],[29,29],[64,28],[63,23],[38,23],[24,17]]);
const vessel=shape([[400,223],[463,223],[475,228],[477,237],[455,242],[452,252],[458,275],[469,301],[470,324],[465,368],[454,382],[422,383],[412,374],[407,355],[403,326],[403,307],[407,288],[420,263],[423,243],[408,239]]);
const flower=shape([[369,167],[382,157],[400,166],[413,174],[421,168],[436,173],[451,158],[465,160],[475,175],[463,184],[486,196],[498,204],[498,225],[484,228],[469,214],[457,205],[447,219],[442,230],[430,235],[419,219],[411,202],[403,211],[393,223],[377,226],[366,216],[369,194],[377,181]]);
const cups=[shape([[172,301],[231,300],[214,324],[213,352],[197,354],[190,328]]),shape([[268,280],[327,282],[323,317],[318,350],[287,353],[277,321]]),shape([[294,344],[307,334],[345,333],[375,339],[381,351],[368,367],[352,375],[321,375],[300,358]])];
fs.mkdirSync(dest,{recursive:true});
png(path.join(dest,'Pigment.png'),w,h,(x,y)=>{let j=pix(x,y),l=at(x,y),grad=Math.hypot(at(x+1,y)-at(x-1,y),at(x,y+1)-at(x,y-1));return [l,Math.min(255,grad*3.7+Math.abs(l-at(x+3,y+2))*1.35),Math.max(0,bmp[j+2]-bmp[j])*3.8,255]});
png(path.join(dest,'Separation.png'),w,h,(x,y)=>{const a=x/w*500,b=y/h*400;return [violin(a,b)?255:0,cups.some(f=>f(a,b))?255:0,flower(a,b)||vessel(a,b)?255:0,255]});
