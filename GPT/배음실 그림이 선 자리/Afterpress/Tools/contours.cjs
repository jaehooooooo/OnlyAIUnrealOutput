// Knots in the rectified 750 x 600 reproduction. Dark vessel handles have explicit cut-outs.
// Dense curves are edge-fitted along their normals to the full-resolution photographic plate.
const fs=require('node:fs'),path=require('node:path'),{png}=require('./raster.cjs');
const [src,out]=process.argv.slice(2),bmp=fs.readFileSync(src);
const W=bmp.readInt32LE(18),H=bmp.readInt32LE(22),off=bmp.readInt32LE(10),B=bmp.readUInt16LE(28)/8;
const stride=Math.ceil(W*B/4)*4, size=512;
function pixel(x,y){let i=off+(H-1-Math.min(H-1,Math.max(0,Math.floor(y*H/600))))*stride+Math.min(W-1,Math.max(0,Math.floor(x*W/750)))*B;return [bmp[i+2],bmp[i+1],bmp[i]]}
function gray(x,y){const c=pixel(x,y);return c[0]*.22+c[1]*.7+c[2]*.08}
function knots(s,detail=false){return s.split(/\s+/).filter(Boolean).map(v=>{const [x,y]=v.split(',').map(Number);return detail?[390+x*360/520,175+y*405/586]:[x,y]})}
const k=s=>knots(s), d=s=>knots(s,true);
const data=[
 {name:'cello',paths:[k('32,6 44,2 71,3 78,6 100,5 103,0 136,0 136,20 148,22 158,21 162,13 171,20 173,29 168,34 160,34 156,29 139,29 138,54 155,54 164,49 171,55 171,68 165,72 157,65 137,66 136,90 155,91 163,88 171,91 172,99 168,106 133,105 132,112 165,113 171,117 171,123 163,126 134,125 136,130 169,131 173,135 172,140 158,144 136,143 139,239 161,243 179,251 189,263 195,279 199,301 200,313 208,324 197,332 189,343 188,364 193,380 201,389 211,393 207,407 208,423 213,439 224,464 225,481 219,500 215,521 199,534 176,544 148,548 117,546 91,540 76,531 68,518 64,500 64,480 68,458 74,438 75,427 66,418 57,413 70,408 78,399 80,382 78,368 72,354 63,349 52,350 55,341 55,319 56,297 62,277 77,259 93,249 111,243 109,143 106,116 102,104 87,102 87,93 78,90 68,86 72,77 52,74 55,67 65,62 61,57 34,56 28,49 28,38 42,33 53,33 54,29 43,28 32,22 28,16')]},
 {name:'bowl',paths:[d('18,364 32,357 62,355 94,355 119,357 135,362 141,371 138,388 137,408 130,437 127,454 120,465 93,470 80,486 86,500 92,509 70,512 43,510 35,504 25,481 20,454 18,430 18,412 13,412 3,408 0,399 4,391 17,389'),d('17,393 9,394 4,400 7,407 16,408')]},
 {name:'cup',paths:[k('256,456 264,452 281,449 307,447 331,449 341,452 343,457 340,463 332,469 329,480 321,504 315,535 315,547 308,553 297,556 288,552 285,535 282,516 276,497 269,481 261,467')]},
 {name:'dish',paths:[d('81,483 91,475 111,469 126,467 149,466 173,463 192,463 211,468 229,475 243,485 249,499 244,510 231,519 224,525 218,539 208,546 188,555 162,559 137,556 112,548 104,537 100,526 91,517 82,505 79,494')]},
 {name:'vase',paths:[d('338,297 343,301 358,307 379,308 403,304 421,297 429,297 431,303 424,311 417,315 419,329 422,354 426,376 434,400 442,430 443,461 440,495 438,526 434,558 428,568 409,577 379,581 348,577 329,572 319,560 312,537 310,506 307,475 308,450 312,427 321,399 326,390 315,382 308,371 303,357 303,341 309,330 319,322 332,317 340,316'),d('340,322 331,323 320,327 312,336 307,347 310,360 316,371 327,377 336,371 342,358')]},
 {name:'figure',paths:[d('82,10 88,8 91,20 89,72 91,86 102,88 108,101 107,122 101,144 100,162 94,176 105,181 122,186 137,199 149,219 154,235 165,252 178,271 181,293 188,317 169,324 149,333 127,340 109,345 88,349 66,345 43,343 33,337 40,323 40,301 43,276 48,257 51,239 56,222 63,211 73,193 87,178 81,169 75,155 72,134 70,114 74,98 80,90 82,73')]},
 {name:'flowers',paths:[
 d('266,80 275,76 288,79 288,91 282,101 275,100 270,92'),d('242,98 252,95 257,98 266,94 272,100 276,108 283,106 288,112 297,115 303,123 295,132 281,129 274,135 262,140 249,136 241,129 238,117 240,110'),
 d('331,137 339,135 342,128 347,126 345,137 352,127 356,132 351,141 343,146 336,145'),d('363,141 369,133 376,133 381,138 376,145 367,148'),d('394,120 400,119 399,113 403,112 405,119 410,112 414,115 412,124 405,129 398,126'),
 d('384,139 388,132 395,131 400,135 401,142 409,144 412,151 404,152 398,147 392,146'),d('414,132 418,125 425,124 426,133 422,145 415,151 411,148'),
 d('435,145 440,142 448,146 450,151 443,155 434,155'),d('415,160 424,154 435,160 440,168 436,176 426,174 417,170'),d('343,159 350,153 353,159 361,153 364,157 359,164 371,162 374,165 367,172 360,172 362,179 355,181 350,174 342,177 338,171 344,167'),
 d('384,187 392,183 398,188 404,184 409,186 403,193 413,192 415,195 405,200 397,198 401,205 396,209 390,202 383,204 379,199'),d('364,217 371,214 374,208 379,208 378,216 386,215 386,219 377,225 367,230 363,227'),
 d('360,171 364,188 364,208 369,218 367,222 361,215 359,198 357,177'),d('403,126 408,137 410,148 418,163 423,169 422,173 414,167 407,152 404,139'),d('367,219 380,210 393,196 396,197 385,212 374,224'),d('334,272 342,271 357,286 379,294 381,301 365,298 352,289'),d('362,220 366,223 364,248 371,269 379,287 376,294 370,279 361,258')
 ]}
];
fs.mkdirSync(out,{recursive:true});
function curve(points){
 const pts=[],n=points.length;
 for(let i=0;i<n;i++){
  const a=points[(i+n-1)%n],b=points[i],c=points[(i+1)%n],d=points[(i+2)%n];
  const steps=Math.max(2,Math.ceil(Math.hypot(c[0]-b[0],c[1]-b[1])/1.7));
  for(let j=0;j<steps;j++){
   const t=j/steps,u=1-t;
   pts.push([0,1].map(k=>u*u*(1+2*t)*b[k]+t*t*(3-2*t)*c[k]+.28*t*u*(u*(c[k]-a[k])-t*(d[k]-b[k]))));
  }
 }
 return pts.map((v,i)=>{
  const a=pts[(i+pts.length-1)%pts.length],b=pts[(i+1)%pts.length],len=Math.hypot(b[0]-a[0],b[1]-a[1])||1;
  const nx=(a[1]-b[1])/len,ny=(b[0]-a[0])/len;
  let best=-1,shift=0;for(let j=-2;j<=2;j+=.5){let x=v[0]+j*nx,y=v[1]+j*ny;
   const score=Math.abs(gray(x+nx*.8,y+ny*.8)-gray(x-nx*.8,y-ny*.8))-Math.abs(j)*6;
   if(score>best){best=score;shift=j}}
  return [v[0]+shift*nx,v[1]+shift*ny];
 });
}
function tile(entry){
 const bulk=entry.paths.map(curve),all=bulk.flat();
 const xs=all.map(p=>p[0]),ys=all.map(p=>p[1]);
 const cx=(Math.max(...xs)+Math.min(...xs))/2,cy=(Math.max(...ys)+Math.min(...ys))/2;
 const span=Math.max(Math.max(...xs)-Math.min(...xs),Math.max(...ys)-Math.min(...ys))*1.13+2;
 const grid=new Uint8Array(size*size),dist=new Float32Array(size*size);
 bulk.forEach((path,n)=>{
  const poly=path.map(p=>[(p[0]-cx)*size/span+size*.5,(p[1]-cy)*size/span+size*.5]);
  for(let y=0;y<size;y++){const row=y+.5,cross=[];
   for(let i=0,j=poly.length-1;i<poly.length;j=i++){const a=poly[i],b=poly[j];if((a[1]>row)!==(b[1]>row))cross.push(a[0]+(row-a[1])*(b[0]-a[0])/(b[1]-a[1]));}
   cross.sort((a,b)=>a-b);for(let i=0;i+1<cross.length;i+=2)grid.fill(n===1&&['bowl','vase'].includes(entry.name)?0:1,y*size+Math.ceil(cross[i]-.5),y*size+Math.ceil(cross[i+1]-.5));
  }
 });
 for(let i=0;i<grid.length;i++){let c=grid[i];dist[i]=(i%size>0&&grid[i-1]!==c)||(i>=size&&grid[i-size]!==c)||(i%size<size-1&&grid[i+1]!==c)||(i+size<grid.length&&grid[i+size]!==c)?.5:1e4;}
 function sweep(step){for(let i=step>0?0:dist.length-1;i>=0&&i<dist.length;i+=step){
   let x=i%size,y=(i-x)/size,j=i-step*size;
   if(x-step>=0&&x-step<size)dist[i]=Math.min(dist[i],dist[i-step]+1);
   if(y-step>=0&&y-step<size){dist[i]=Math.min(dist[i],dist[j]+1);for(let dx of [-1,1])if(x+dx>=0&&x+dx<size)dist[i]=Math.min(dist[i],dist[j+dx]+Math.SQRT2);}
 }}
 sweep(1);sweep(-1);
 return {cx,cy,span,grid,dist};
}
const tiles=data.map(tile);
png(path.join(out,'Contours.png'),size*4,size*2,(x,y)=>{
 const t=tiles[(y>=size?4:0)+Math.floor(x/size)];if(!t)return [255,255,0,255];
 const i=(y%size)*size+x%size,v=Math.round(65535*Math.min(1,Math.max(0,.5+(t.grid[i]?-1:1)*t.dist[i]/size)));
 return [v>>8,v&255,t.grid[i]*255,255];
});
png(path.join(out,'OriginalPaint.png'),W,H,(x,y)=>[...pixel((x+.5)*750/W,(y+.5)*600/H),255]);
fs.writeFileSync(path.join(out,'ContourBounds.json'),JSON.stringify(tiles.map(({cx,cy,span})=>[cx,cy,span])));
if(process.argv[4]){
 const colors=[[245,174,69],[97,168,255],[98,238,221],[234,214,138],[191,120,224],[240,152,150],[246,245,211]];
 png(process.argv[4],750,600,(x,y)=>{let color=pixel(x,y).map(v=>v*.65);
  tiles.forEach((s,n)=>{let u=Math.floor(((x-s.cx)/s.span+.5)*size),v=Math.floor(((y-s.cy)/s.span+.5)*size);
   if(u<0||v<0||u>=size||v>=size)return;let i=v*size+u;
   if(s.dist[i]*s.span/size<1.3)color=colors[n];else if(s.grid[i])color=color.map((v,k)=>.73*v+.27*colors[n][k]);});return [...color,255]});
}
