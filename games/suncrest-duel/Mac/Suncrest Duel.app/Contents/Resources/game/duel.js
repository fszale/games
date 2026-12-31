"use strict";
const $=id=>document.getElementById(id);
const held=new Set(), pressed=new Set();
const mappings=[["KeyA","KeyD","KeyW","KeyS","KeyF","KeyG"],["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","KeyK","KeyL"]];
let phase="menu",solo=true,clock=0,remaining=60,delay=0,round=1,freeze=0,sparks=[];
let audio,muted=false,beat=0,nextBeat=0;
function tone(freq,end,length,level,type="triangle"){
  if(!audio||muted)return;
  const o=audio.createOscillator(),g=audio.createGain(),now=audio.currentTime;
  o.type=type;
  o.frequency.setValueAtTime(freq,now);
  o.frequency.exponentialRampToValueAtTime(end,now+length);
  g.gain.setValueAtTime(level,now);
  g.gain.exponentialRampToValueAtTime(.0001,now+length);
  o.connect(g).connect(audio.destination);
  o.start();o.stop(now+length);
}
function music(){
  if(!audio||phase!=="fight"||audio.currentTime<nextBeat)return;
  nextBeat=audio.currentTime+.138;
  const root=[146.83,130.81,110,98][(beat>>4)%4];
  if(beat%4===0)tone(root,root,.52,.15);
  if(beat%8===0||beat%8===5)tone(150,44,.25,.22,"sine");
  if(beat%4===2)tone(550,110,.085,.036,"sawtooth");
  const phrase=[12,19,15,0,22,19,15,17,12,0,15,19,24,0,22,19];
  const offset=phrase[(beat+Math.floor(beat/32)*3)%16];
  if(offset){
    const f=root*2**(offset/12);
    tone(f*1.01,f,.34,.072,"square");
    tone(f*2,f*2,.12,.044);
  }
  beat++;
}
const moves={
  punch:{start:.085,end:.18,total:.34,reach:54,damage:10},
  kick:{start:.19,end:.32,total:.59,reach:74,damage:18},
  sweep:{start:.18,end:.31,total:.65,reach:68,damage:14},
  flying:{start:.09,end:.32,total:.45,reach:71,damage:16}
};
function player(i,wins=0){
  return {i,x:i?312:168,y:0,vy:0,face:i?-1:1,hp:100,wins,guard:false,stun:0,move:null,age:0,
    landed:false,walk:0,push:0,plan:0,decision:[],block:0};
}
let fighters=[player(0),player(1)];
function resetRound(){
  fighters=fighters.map(f=>player(f.i,f.wins));
  remaining=60;delay=1.35;phase="ready";sparks=[];freeze=0;
  tone(660,660,.72,.18);
  tone(989,989,.47,.1);
}
function show(state){
  phase=state;
  held.clear();pressed.clear();
  $("menu").hidden=phase==="menu";
  $("start").parentElement.hidden=!["menu","pause","done"].includes(state);
  $("start").textContent=state==="pause"?"RESUME  ↵":state==="done"?"REMATCH  ↵":"FIGHT  ↵";
  $("solo").disabled=$("duo").disabled=state!=="menu";
}
function home(){
  fighters=[player(0),player(1)];
  remaining=60;round=1;sparks=[];freeze=0;
  show("menu");
}
function start(){
  if(!["menu","pause","done"].includes(phase))return;
  if(!audio&&window.AudioContext)audio=new AudioContext();
  audio?.resume();
  if(phase==="pause"){show("fight");return;}
  home();show("ready");resetRound();beat=0;
}
function setPlayers(one){
  if(phase!=="menu")return;
  solo=one;
  $("solo").setAttribute("aria-pressed",one);
  $("duo").setAttribute("aria-pressed",!one);
}
function toggleSound(){
  muted=!muted;
  $("sound").textContent=muted?"♪ SOUND OFF · M":"♪ SOUND ON · M";
}
$("sound").onclick=toggleSound;
$("start").onclick=start;
$("menu").onclick=home;
$("solo").onclick=()=>setPlayers(true);
$("duo").onclick=()=>setPlayers(false);
document.querySelectorAll("button").forEach(b=>b.addEventListener("click",()=>b.blur()));
window.addEventListener("keydown",e=>{
  if(e.metaKey||e.ctrlKey||e.altKey)return;
  const k=e.code;
  if(k==="Enter"&&e.target.tagName==="BUTTON")return;
  if(!mappings.flat().includes(k)&&!["KeyM","KeyP","Escape","Enter","Digit1","Digit2"].includes(k))return;
  e.preventDefault();
  if(e.repeat)return;
  if(k==="Enter")start();
  else if(k==="KeyM")toggleSound();
  else if(k==="KeyP"){
    if(phase==="fight")show("pause");
    else if(phase==="pause")start();
  }else if(k==="Escape")home();
  else if(k==="Digit1"||k==="Digit2")setPlayers(k==="Digit1");
  else {held.add(k);pressed.add(k);}
});
window.addEventListener("keyup",e=>held.delete(e.code));
window.addEventListener("blur",()=>{
  held.clear();pressed.clear();
  if(phase==="fight"||phase==="ready")show("pause");
});
function command(f,op,dt){
  if(!solo||!f.i)return mappings[f.i].map((k,i)=>i===2?pressed.has(k):held.has(k)||pressed.has(k));
  f.plan-=dt;
  if(f.plan<=0){
    const gap=Math.abs(f.x-op.x),r=Math.random();
    const guard=gap<84&&op.move&&r<.46;
    const direction=guard?0:gap>65?f.face:r<.15?-f.face:gap>48&&r<.48?f.face:0;
    const attack=!guard&&gap<72&&r>.24;
    const punch=attack&&gap<52&&r<.76;
    f.decision=[direction<0,direction>0,gap>90&&r>.9,guard||(attack&&r>.87),punch,attack&&!punch];
    f.plan=.21+Math.random()*.24;
  }
  return f.decision;
}
function motion(f,op,dt){
  const [left,right,jump,guard,punch,kick]=command(f,op,dt);
  f.stun=Math.max(0,f.stun-dt);
  f.block=Math.max(0,f.block-dt);
  f.age+=dt;
  if(f.move&&f.age>=moves[f.move].total)f.move=null;
  if(!f.move&&!f.stun)f.face=op.x>=f.x?1:-1;
  f.guard=false;f.walk=0;
  f.x+=f.push*dt;f.push*=Math.exp(-13*dt);
  if(!f.stun&&!f.block){
    if(!f.move){
      if(jump&&f.y===0){f.vy=275;tone(184,490,.16,.08);}
      if(punch||kick){
        f.move=kick?(f.y||f.vy?"flying":guard?"sweep":"kick"):"punch";
        f.age=0;f.landed=false;
        tone(290,65,.15,.045,"sawtooth");
      }else f.guard=guard&&f.y===0;
    }
    if((!f.move||f.y>0)&&!f.guard){
      f.walk=Number(right)-Number(left);
      f.x+=f.walk*dt*112;
    }
  }
  f.vy-=650*dt;
  f.y=Math.max(0,f.y+f.vy*dt);
  if(!f.y)f.vy=0;
  f.x=Math.max(27,Math.min(453,f.x));
}
function contact(f,other){
  const m=moves[f.move];
  if(!m||f.landed||f.age<m.start||f.age>m.end)return false;
  const gap=(other.x-f.x)*f.face;
  if(gap<0||gap>m.reach)return false;
  const height=f.y+({punch:53,kick:49,sweep:9,flying:20})[f.move];
  return height>=other.y&&height<=other.y+72;
}
function impact(f,other,kind){
  const blocked=other.guard&&kind!=="sweep";
  f.landed=true;
  other.push=f.face*(blocked?95:kind==="punch"?165:275);
  if(blocked)other.block=.15;
  else{
    other.hp=Math.max(0,other.hp-moves[kind].damage);
    other.stun=kind==="sweep"?.42:.23;
    other.move=null;
    other.guard=false;
  }
  freeze=blocked?.035:.074;
  tone(blocked?490:164,blocked?125:36,.22,.27,"triangle");
  tone(720,49,.093,.095,"sawtooth");
  for(let i=0;i<16;i++){
    const angle=i*Math.PI/8;
    sparks.push({x:other.x-f.face*10,y:214-other.y-(kind==="sweep"?8:46),
      dx:Math.cos(angle)*(48+rand(100)),dy:Math.sin(angle)*104,life:.17,color:blocked?"#b6faff":i%2?"#fffcd2":"#ff9c32"});
  }
}
let banner="";
function step(dt){
  if(phase==="pause")return;
  clock+=dt;
  if(phase==="ready"){
    if((delay-=dt)<=0){phase="fight";tone(440,880,.21,.13);}
    return;
  }
  if(freeze>0){freeze-=dt;return;}
  sparks=sparks.filter(p=>(p.life-=dt)>0);
  for(const p of sparks){p.x+=p.dx*dt;p.y+=p.dy*dt;}
  if(phase==="end"){
    if((delay-=dt)<=0){
      if(fighters.some(f=>f.wins===2))show("done");
      else{round++;resetRound();}
    }
    return;
  }
  if(phase!=="fight")return;
  remaining=Math.max(0,remaining-dt);
  const [a,b]=fighters;
  motion(a,b,dt);motion(b,a,dt);pressed.clear();
  if(Math.abs(a.y-b.y)<48&&Math.abs(a.x-b.x)<30){
    const mid=Math.min(438,Math.max(42,(a.x+b.x)/2)),offset=a.x<b.x?15:-15;
    a.x=mid-offset;b.x=mid+offset;
  }
  const first=contact(a,b)?a.move:null,second=contact(b,a)?b.move:null;
  if(first)impact(a,b,first);
  if(second)impact(b,a,second);
  if(!a.hp||!b.hp||!remaining){
    const winner=a.hp===b.hp?null:a.hp>b.hp?a:b;
    if(winner)winner.wins++;
    banner=winner?(winner.i?"KAI":"REN")+(winner.wins===2?" WINS THE DUEL":" TAKES ROUND "+round):"DRAW";
    phase="end";delay=1.9;
    for(const f of fighters){f.walk=0;f.guard=false;f.move=null;f.stun=0;f.y=0;}
    tone(392,784,.65,.17);
  }
}

const ink="#20192e",skin=["#91434a","#df8059","#ffbc7c"];
const cloth=[["#77749b","#c5ccde","#fff9e6"],["#772342","#ce3445","#ff6c50"]];
function limb(x,y,a,b,w,palette){
  const length=Math.hypot(a-x,b-y)||1;
  const nx=(y-b)/length,ny=(a-x)/length;
  function band(low,high,c){
    shape(c,x+nx*low,y+ny*low,a+nx*low*.8,b+ny*low*.8,
        a+nx*high*.8,b+ny*high*.8,x+nx*high,y+ny*high);
  }
  band(-w-1,w+1,ink);
  band(-w,w,palette[0]);
  band(-w,w*.44,palette[1]);
  band(-w*.87,-w*.51,palette[2]);
  disc(x,y,w,ink);disc(x,y,w-1,palette[1]);
}
function fighter(f){
  const fabric=cloth[f.i],accent=f.i?"#ffcb55":"#f54851";
  const t=clock*5+f.i*1.7;
  const stride=f.walk*Math.sin(clock*16);
  const m=moves[f.move];
  const extension=m?Math.max(0,Math.min(1,f.age/m.start,(m.total-f.age)/(m.total-m.end))):0;
  const sweep=f.move==="sweep"?extension:0;
  const kick=["kick","flying"].includes(f.move)?extension:0;
  const punch=f.move==="punch"?extension:0;
  const jump=Math.min(1,f.y/26);
  const crouch=f.guard?6:0;
  const down=!f.hp;
  const hip=-34+Math.round(1.6*Math.sin(t))+crouch+15*sweep+5*jump;
  const lean=4+6*punch-11*kick-6*sweep-(f.stun?11:0);
  const shoulder=hip-24+5*sweep;
  pen.save();pen.translate(Math.round(f.x),214);pen.scale(f.face,1);
  for(let i=-3;i<=3;i++)box(-29+Math.abs(i)*4,i,58-Math.abs(i)*8,1,"#472037aa");
  pen.translate(0,-Math.round(f.y));
  if(down){pen.translate(18,-4);pen.rotate(-1.52);}
  function leg(kx,ky,ax,ay,dir){
    limb(0,hip,kx,ky,9,fabric);
    limb(kx,ky,ax,ay,7,fabric);
    const foot=dir*10;
    shape(ink,ax-4,ay-4,ax+4,ay-4,ax+foot,ay,ax+foot,ay+4,ax-4,ay+4);
    box(ax-3,ay-3,7,6,skin[1]);
    box(ax+(dir<0?-9:0),ay,10,3,skin[2]);
  }
  leg(-12+stride*7+kick*9,hip/2-1,-23+stride*12+kick*18,-4-jump*9,-1);
  const high=f.move==="flying"?18:47;
  leg(18-stride*6+kick*8,hip/2-5-kick*22-jump*9+sweep*8,
      20-stride*12+kick*39+sweep*34,-4-kick*high-sweep*5-jump*(1-kick)*16,1);
  function arm(x,y,ex,ey,hx,hy){
    limb(x,y,ex,ey,6,fabric);
    limb(ex,ey,hx,hy,4,skin);
    disc(hx,hy,5,ink);disc(hx,hy,4,skin[1]);
    box(hx-2,hy-3,6,3,skin[2]);
    box(hx-2,hy+1,4,1,skin[0]);
  }
  arm(lean+5,shoulder,lean+14,shoulder+12,lean+24-(f.guard?9:0),shoulder-3-(f.guard?7:0));
  shape(ink,lean-11,shoulder-3,lean+7,shoulder-5,lean+12,shoulder+4,10,hip-3,14,hip+6,-14,hip+6);
  shape(fabric[1],lean-10,shoulder-2,lean+6,shoulder-4,lean+10,shoulder+4,8,hip-3,12,hip+5,-12,hip+5);
  shape(fabric[2],lean-8,shoulder-2,lean+4,shoulder-4,lean+10,shoulder+6,5,hip-4);
  shape(fabric[0],lean-9,shoulder,lean+4,shoulder+14,-6,hip,-11,hip+4);
  shape(skin[1],lean-4,shoulder-6,lean+6,shoulder-6,lean+5,shoulder+8);
  shape(ink,lean+7,shoulder-2,lean+9,shoulder,0,hip-2);
  box(-12,hip-4,24,5,ink);
  shape(ink,4,hip-2,9,hip-2,16,hip+10,12,hip+9);
  box(6,hip,3,12,ink);
  const x=lean+3,y=shoulder-13;
  shape(ink,x-9,y-8,x+6,y-9,x+9,y-4,x+9,y+2,x+11,y+5,x+8,y+6,x+7,y+11,x-3,y+10,x-9,y+3);
  shape(skin[1],x-7,y-3,x+8,y-3,x+8,y+2,x+10,y+4,x+7,y+5,x+6,y+10,x-2,y+8);
  box(x+3,y,5,6,skin[2]);box(x+2,y+1,6,2,ink);box(x+4,y+7,3,1,ink);
  shape(ink,x-10,y+6,x-11,y-6,x-8,y-5,x-7,y-11,x-4,y-9,x+4,y-12,x+9,y-6,x+7,y-2,x-1,y-1,x-4,y+5);
  box(x-10,y-4,19,3,accent);
  shape(accent,x-8,y-4,x-19,y-2,x-26,y-6+Math.sin(t)*3,x-18,y+1,x-8,y-1);
  box(x-5,y+2,3,4,skin[2]);
  if(f.guard||f.block)arm(lean-6,shoulder,lean+6,shoulder+11,lean+9,shoulder-10);
  else arm(lean-6,shoulder,lean-12+punch*28,shoulder+14-punch*14,lean+3+punch*30,shoulder+7-punch*10);
  pen.restore();
}
function title(text,y,size,color="#fff1bd"){
  pen.font="900 "+size+"px Impact, sans-serif";
  pen.textAlign="center";
  pen.lineWidth=3;pen.strokeStyle="#291831";pen.strokeText(text,240,y);
  pen.fillStyle=color;pen.fillText(text,240,y);
}
function render(){
  scene(clock);
  for(const f of fighters)fighter(f);
  for(const p of sparks)box(p.x,p.y,3,2,p.color);
  box(0,0,480,32,"#17142aed");
  for(const f of fighters){
    const x=f.i?277:15;
    box(x,16,188,9,"#0d1021");
    const w=Math.round(f.hp*1.84);
    const origin=x+2+(f.i?184-w:0);
    box(origin,18,w,5,f.i?"#ff6550":"#6be1dc");
    box(origin,18,w,2,f.i?"#ffc26c":"#d4fff5");
    pen.fillStyle="#fff1ce";pen.font="bold 10px Menlo,monospace";pen.textAlign=f.i?"right":"left";
    pen.fillText(f.i?(solo?"KAI · CPU":"KAI · P2"):"REN · P1",f.i?463:17,12);
    for(let j=0;j<2;j++)disc(f.i?282+j*10:198-j*10,9,3,j<f.wins?"#ffcf61":"#61435c");
  }
  title(String(Math.ceil(remaining)).padStart(2,"0"),24,21);
  if(phase==="ready")title(delay>.42?"ROUND "+round:"FIGHT",113,23);
  if(phase==="end"||phase==="done")title(banner,113,22);
  if(phase==="pause")title("PAUSED",113,23);
}
let last=0,acc=0;
function frame(now){
  acc+=Math.min(.06,(now-last)/1000);last=now;
  while(acc>=1/120){step(1/120);acc-=1/120;}
  music();render();requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
