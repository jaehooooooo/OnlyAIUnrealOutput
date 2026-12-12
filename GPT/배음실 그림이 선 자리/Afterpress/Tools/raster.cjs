// The editable engraving and timing atlases are standard lossless RGBA images.
const fs=require('node:fs'),zlib=require('node:zlib');
const table=Array.from({length:256},(_,n)=>{for(let k=0;k<8;k++)n=(n>>>1)^((n&1)?0xedb88320:0);return n>>>0});
function chunk(name,data){
 const type=Buffer.from(name),c=Buffer.alloc(data.length+12);c.writeUInt32BE(data.length);type.copy(c,4);data.copy(c,8);
 let sum=0xffffffff;for(let i=4;i<data.length+8;i++)sum=table[(sum^c[i])&255]^(sum>>>8);c.writeUInt32BE((sum^0xffffffff)>>>0,data.length+8);return c
}
exports.png=(file,w,h,fn)=>{let buf=Buffer.alloc((w*4+1)*h);
 for(let y=0;y<h;y++)for(let x=0;x<w;x++){let v=fn(x,y),i=(w*4+1)*y+1+x*4;for(let k=0;k<4;k++)buf[i+k]=Math.round(Math.min(255,Math.max(0,v[k]??255)))}
 let hdr=Buffer.alloc(13);hdr.writeUInt32BE(w);hdr.writeUInt32BE(h,4);hdr[8]=8;hdr[9]=6;
 fs.writeFileSync(file,Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',hdr),chunk('IDAT',zlib.deflateSync(buf)),chunk('IEND',Buffer.alloc(0))]))};
