"use strict";
const screenCanvas=document.querySelector("canvas");
const scenery=document.createElement("canvas");
scenery.width=480;
scenery.height=264;
let pen=scenery.getContext("2d");
function box(x,y,w,h,c){
  pen.fillStyle=c;
  pen.fillRect(Math.round(x),Math.round(y),Math.round(w),Math.round(h));
}
function shape(color,...points){
  pen.fillStyle=color;
  pen.beginPath();
  for(let i=0;i<points.length;i+=2)pen.lineTo(Math.round(points[i]),Math.round(points[i+1]));
  pen.closePath();
  pen.fill();
}
function disc(x,y,r,c){
  for(let a=-r;a<=r;a++){
    const w=Math.round(Math.sqrt(r*r-a*a));
    box(x-w,y+a,w*2+1,1,c);
  }
}
let seed=337;
function rand(n){
  seed=(Math.imul(seed,1664525)+1013904223)>>>0;
  return Math.floor(seed/4294967296*n);
}
function sky(){
  const gradient=pen.createLinearGradient(0,0,0,151);
  ["#403663","#a45888","#f48683","#ffba74","#ffe398"].forEach((c,i)=>gradient.addColorStop(i/4,c));
  box(0,0,480,156,gradient);
  for(let i=0;i<88;i++){
    const x=rand(480),y=35+rand(90);
    box(x,y,rand(60),1,"#ffe4a92e");
  }
  disc(311,86,44,"#ffd58b55");
  disc(311,86,39,"#ffea92");
  disc(311,86,37,"#fff9bf");
  for(let i=0;i<28;i++){
    const x=rand(490)-40,y=48+rand(73);
    if(x>205&&x<335&&y<90)continue;
    for(let j=0;j<9;j++)box(x+rand(36),y+rand(5),6+rand(30),2,"#f6887d");
    box(x+6,y+7,48,1,"#ffd590");
  }
  shape("#77548a",41,151,137,119,184,94,222,60,240,60,266,84,304,108,394,150);
  shape("#b56487",226,61,241,61,278,92,304,108,390,148,265,142);
  for(let i=0;i<95;i++){
    const x=80+rand(290),d=x-230;
    const top=61+Math.abs(d)*.51+rand(29);
    shape(d>0?["#ee9185","#9d5882","#f3a184"][rand(3)]:["#936692","#634f83","#b87297"][rand(3)],
      230+d*.36,top,x,143,x+rand(23),143);
  }
  shape("#ffdfbb",161,107,187,91,222,59,240,59,269,85,303,108,266,94,272,101,246,83,250,95,231,73,218,90,220,79,194,99,201,88);
  shape("#bab0d1",162,107,220,60,235,60,218,74,206,85,216,69,188,95);
  shape("#fff3ce",219,61,240,59,256,74,237,66,231,69,227,65,208,75);
  for(let i=0;i<42;i++)box(rand(460),114+rand(29),18+rand(66),1+rand(2),"#ffe1b644");
  for(let level=0;level<3;level++){
    let slope=0;
    for(let x=0;x<480;x++){
      slope=slope*.87+rand(5)-2;
      const y=140+level*7-Math.pow(Math.abs(x-240)/240,2)*38+8*Math.sin(x*.03+level*3)+slope;
      box(x,y,1,165-y,["#a26186","#744575","#473764"][level]);
    }
  }
  box(0,155,480,48,"#a76792");
  for(let i=0;i<870;i++){
    const x=rand(480),y=155+rand(43);
    box(x,y,rand(20)+1,1,Math.abs(x-310)<rand(58)?"#ffd18f":["#e88f92","#865886","#ffab98"][rand(3)]);
  }
}
function temple(){
  const ink="#302346";
  for(let tier=0;tier<4;tier++){
    const x=405,y=92+tier*15,w=20+tier*4;
    box(x-w/2,y,w,15,"#843b52");
    for(let j=x-w/2+2;j<x+w/2;j+=5)box(j,y+5,2,7,"#ffb160");
    shape(ink,x-w-4,y-3,x-w+5,y,x-4,y-9,x+4,y-9,x+w-5,y,x+w+4,y-3,x+w-1,y+3,x,y+5,x-w+1,y+3);
    box(x-w+5,y+3,w*2-10,1,"#db705e");
  }
  box(404,68,2,20,ink);
  for(let y=74;y<85;y+=3)box(402,y,6,1,ink);
  for(let i=0;i<95;i++){
    const x=rand(480);
    if(x>122&&x<362)continue;
    const y=165-Math.abs(x-240)*.065+rand(11);
    const h=8+rand(25);
    shape("#312440",x-12,y+5,x,y-h,x+9,y+6);
    box(x-5,y,11,170-y,"#312440");
  }
}
function terrace(){
  box(0,195,480,69,"#814055");
  for(let y=196;y<264;y++){
    const dy=y-195;
    const t=Math.sqrt(dy*3);
    const edge=Math.floor(t)!==Math.floor(Math.sqrt((dy-1)*3));
    box(0,y,480,1,edge?"#512b45":dy<32?"#cb6a60":"#994859");
    if(!edge)for(let i=0;i<17;i++)box(rand(480),y,rand(15)+2,1,rand(2)?"#ffe68c29":"#3e19432d");
  }
  for(let x=-300;x<800;x+=64)shape("#52283e",x,195,x+1,195,2*x-239,264,2*x-241,264);
  for(let x=0;x<480;x+=48){
    box(x-4,171,8,25,"#43223d");
    box(x-2,173,3,21,"#d14b43");
    box(x-5,169,10,4,"#55223e");
    box(x-4,168,8,2,"#fdb95d");
  }
  for(const y of [175,187]){
    box(0,y,480,5,"#582242");
    box(0,y,480,2,"#c43d42");
    box(0,y,480,1,"#ff9260");
  }
}
function blossoms(){
  shape("#281d36",0,32,35,66,78,57,143,34,85,65,38,79,13,115,0,181);
  shape("#392039",0,20,24,75,45,37,36,77,4,135);
  for(let i=0;i<350;i++){
    const x=rand(154),y=rand(38)+30-x*.17+Math.sin(x*.1)*8;
    const size=3+rand(6);
    disc(x,y,size,"#8f365a");
    disc(x,y-3,size-1,"#db4970");
    for(let j=0;j<9;j++)box(x+rand(12)-6,y-rand(8),2+rand(3),2,rand(3)?"#ff8091":"#ffd4ac");
  }
  box(47,70,1,28,"#3a1c37");
  box(44,94,8,23,"#421e38");
  for(let y=-9;y<=9;y++){
    const width=Math.round(7-y*y*.04);
    box(48-width,105+y,width*2,1,y%3?"#f6473d":"#d43446");
    box(46,105+y,4,1,"#ffae56");
  }
  box(47,116,2,9,"#ef4c43");
}
sky();
temple();
terrace();
blossoms();
pen.translate(480,0);
pen.scale(-.62,.77);
blossoms();
pen=screenCanvas.getContext("2d");
pen.imageSmoothingEnabled=false;
const petals=Array.from({length:46},()=>[rand(480),rand(260),rand(15)+7]);
function scene(t){
  pen.drawImage(scenery,0,0);
  for(let i=0;i<23;i++){
    const y=156+i*1.6;
    box(294+Math.sin(i*64+t*1.5)*28,y,4+Math.sin(i)*3,1,"#fff3a9");
  }
  for(const [x,y,s] of petals){
    const px=(x+t*s+6*Math.sin(t+y))%480,py=(y+t*s*.6)%230;
    box(px,py,2,1,"#fff1c8");
    box(px+1,py+Math.sign(Math.cos(t*4+x)),2,1,"#ff8b96");
  }
}
