"use strict";
const mode=window.__KUI_MODE==="empty"?"empty":"list";
const view=document.getElementById("view"), rows=document.getElementById("rows");
const count=10000, height=28;
let selected=-1, first=0,end=0,pending=false;
const report=()=>window.__TAURI__.core.invoke("report",{mode,w:Math.floor(innerWidth),h:Math.floor(innerHeight),first,end}).catch(()=>{});
function render(){
 if(mode==="list"){
  first=Math.max(0,Math.min(count-1,Math.floor(view.scrollTop/height)));
  end=Math.min(count,first+80,Math.floor((view.scrollTop+view.clientHeight)/height)+1);
  rows.replaceChildren();
  for(let i=first;i<end;i++){
   if(i*height>=view.scrollTop+view.clientHeight)break;
   const b=document.createElement("button");b.type="button";b.style.top=(i*height)+"px";b.textContent="Record "+(i+1)+"  |  Local item  |  "+((i%64)+1)+" KiB";b.setAttribute("aria-pressed",String(selected===i));
   b.onclick=()=>{selected=i;schedule()};rows.appendChild(b);
  }
 }
 requestAnimationFrame(()=>requestAnimationFrame(report));
}
function schedule(){if(!pending){pending=true;requestAnimationFrame(()=>{pending=false;render()})}}
if(mode==="list"){
 document.getElementById("main").hidden=false;
 view.addEventListener("scroll",schedule,{passive:true});
 view.addEventListener("wheel",e=>{e.preventDefault();const units=e.deltaMode===1?e.deltaY/3:e.deltaY/100;view.scrollTop+=units*84; schedule()},{passive:false});
}
window.addEventListener("resize",schedule);
schedule();
