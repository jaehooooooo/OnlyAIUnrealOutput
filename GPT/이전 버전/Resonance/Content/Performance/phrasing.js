// A guest phrase travels between objects, then passes into the surrounding room.
function reply(impulse, age, previous){
 const {x,y,i}=impulse,source=previous||[[.596,.715],[.165,.57],[.595,.715]][i];
 const head=ease(age/.82),tail=ease((age-.40)/1.04),opacity=gate(age,2.3,.043,.95);
 if(!opacity)return;
 if(head>tail+.008){
 const bow=.17+.04*i,fn=j=>{let u=mix(tail,head,j);return [mix(source[0],x,u),mix(source[1],y,u)-bow*sin(Math.PI*u)]};
 ribbon(fn,age*2,ink[i],dusk[i],opacity,.012);
 }
 // The return stroke grows beyond the closest edge of the framed print.
 const progress=ease((age-.25)/1.65),reach=i===0?[-.48,.23]:i===1?[.49,1.44]:[1.49,-.20];
 for(let k=0;k<5;k++){let first=ease((age-.67)/1.5),last=progress;if(last-first<.008)continue;
 const fn=j=>{let u=mix(first,last,j);return [mix(x,reach[0],u)+.037*sin(Math.PI*u)*(k-2),mix(y,reach[1],u)+(.075+.019*k)*sin(Math.PI*u*2)]};
 pathPaint(sample(34,fn),ink[i],opacity*(1-.115*k),1.4);let p=fn(.98);ember(...p,2,ink[2],opacity)
 }
 if(i===2&&age>.20)floret(x,y,.062*ease((age-.2)/.7),age*.33,opacity,7,2)
}
