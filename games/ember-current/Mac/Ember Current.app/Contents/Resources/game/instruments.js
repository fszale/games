"use strict";

(() => {
  const panel = document.getElementById("vista");
  const sky = panel.getContext("2d");
  sky.imageSmoothingEnabled=false;
  const backdrop = document.createElement("canvas");
  backdrop.width = 360;
  backdrop.height = 448;
  const brush = backdrop.getContext("2d");
  const map = document.getElementById("terrain").getContext("2d");
  const indicators = Object.fromEntries(["weapon","charge","dash","chain","combo"].map(id =>
    [id,document.getElementById(id)]));
  const {rect,poly} = Art;
  let seed = 14859;
  function random() {
    seed = (Math.imul(seed,1664525)+1013904223)>>>0;
    return seed/4294967296;
  }
  function gradient(y,height,colors) {
    const fill = brush.createLinearGradient(0,y,0,y+height);
    colors.forEach((color,i)=>fill.addColorStop(i/(colors.length-1),color));
    brush.fillStyle = fill;
    brush.fillRect(0,y,360,height);
  }

  // Layer the ridges from the distant horizon toward the camera.
  function paintValley() {
    gradient(0,236,["#080d2a","#252157","#763478","#ea5575","#ffab66"]);
    for (let i=0;i<260;i++) {
      rect(brush,random()*360,random()*146,1,1,random()<.3?"#fffbd3":"#9484bf");
    }
    for (let y=-75;y<76;y++) {
      if (y>4 && (y+2)%9<Math.floor(y/17)+1) continue;
      const radius=Math.floor(Math.sqrt(76**2-y*y));
      rect(brush,180-radius,176+y,2*radius,1,y<4?"#fff9c0":y<39?"#ffe681":"#ffba55");
    }
    for (let i=0;i<92;i++) {
      const x=random()*410-45, y=135+random()*90;
      const length=8+random()*54;
      if (Math.abs(x-170)<78 && y<190) continue;
      rect(brush,x,y,length,2,"#dd5778");
      rect(brush,x+6,y+2,length*.8,1,"#ffb276");
    }
    gradient(232,216,["#ffb56a","#d75781","#574197","#20254b","#0a1026"]);
    for (let y=232;y<390;y++) {
      const half=5+random()*26+(y-232)*.15;
      if (random()<.65) rect(brush,178-half+random()*8,y,half*2,1,y<255?"#ffee86":"#f68183");
      for(let i=0;i<5;i++) rect(brush,random()*360,y,2+random()*20,1,"#31236155");
    }
    const layers=[
      ["#ae4669","#d55a6a","#ffb86a"],
      ["#643064","#863768","#e75c66"],
      ["#342153","#532963","#bb4368"],
      ["#151736","#28204b","#773461"],
      ["#0b1026","#161634","#463064"]
    ];
    layers.forEach(([shade,wall,rim],depth)=>{
      for(const direction of [-1,1]) {
        let rough=0;
        const foot=235+depth*depth*8;
        const reach=169-depth*26;
        for(let u=0;u<reach;u++) {
          const x=direction===1?u:359-u;
          if (u%3===0) rough=rough*.78+random()*10-5;
          const rock=Math.sin(u*.071+direction*depth)+Math.sin(u*.029+depth);
          const ridge=foot-(1-u/reach)**.66*(49+depth*24+rock*17);
          const top=Math.floor(ridge+rough);
          const base=foot+Math.floor((reach-u)*depth*.19+rough*.25);
          rect(brush,x,top,1,base-top,shade);
          const edge=4+Math.sin(u*.26)*4+random()*7;
          rect(brush,x,top,1,edge,wall);
          if(random()<.8) rect(brush,x,top,1,1+random()*2,rim);
          if(u%8<3) rect(brush,x,top+4,1,Math.max(0,(base-top)*random()*.5),wall);
          if(depth>0 && u%15===0) rect(brush,x,base,10,1,rim);
          if(depth>=2 && u%7===0 && random()<.75) {
            const h=6+Math.floor(random()*20);
            rect(brush,x-2,top-h,5,h,shade);
            rect(brush,x,top-h-5,1,6,shade);
            rect(brush,x,top-h-6,1,1,"#ff9d65");
            for(let j=3;j<h;j+=4) rect(brush,x,top-h+j,2,1,random()<.5?"#fa815d":"#57f9ea");
          }
        }
      }
    });
    gradient(300,148,["#0c102600","#0c1026d0","#0a0d20","#090e21"]);
  }

  // Bevel each row of the hand-lettered title, including the oblique edges.
  const glyphs={
    E:[31,16,16,30,16,16,31], M:[17,27,31,31,21,17,17], B:[30,17,17,30,17,17,30],
    R:[30,17,17,30,20,18,17], C:[15,16,16,16,16,16,15], U:[17,17,17,17,17,17,14],
    N:[17,25,25,29,23,19,17], T:[31,4,4,4,4,4,4]
  };
  function lettering(word,y,unit,colors) {
    const width=(word.length*6-1)*unit;
    const height=unit*7;
    for(const [dx,dy,pad,color] of [[3,6,3,"#100e2b"],[1,4,2,"#45204e"],[0,0,2,"#140f33"],[0,2,0,"#ab354a"],[0,0,0,null]]) {
      for(let row=0;row<height;row++) {
        const x=180-width/2+Math.floor((height/2-row)*.21);
        for(let i=0;i<word.length;i++) {
          const bits=glyphs[word[i]][Math.floor(row/unit)];
          for(let col=0;col<5;col++) {
            if(bits & (16>>col)) rect(brush,x+dx+(i*6+col)*unit-pad,y+dy+row-pad,
              unit+2+pad*2,1+pad*2,color || colors[Math.floor(row*colors.length/height)]);
          }
        }
      }
    }
  }
  paintValley();
  lettering("EMBER",34,9,["#fffad9","#ffe589","#ffcd64","#ffb247","#ff9745","#ff7647","#ff5b45"]);
  lettering("CURRENT",108,7,["#ffffff","#faffff","#defff9","#a9eef5","#79dcf6","#77b5ec","#a0d3ff"]);
  brush.font="bold 10px Menlo,monospace";
  brush.textAlign="center";
  brush.fillStyle="#fff6d8";
  brush.fillText("T H E   C I N D E R   R U N",180,20);
  for(const x of [61,261]) rect(brush,x,16,38,1,"#e47865");

  function flyby(t) {
    sky.drawImage(backdrop,0,0);
    for(let i=0;i<34;i++) {
      const x=(i*53+Math.floor(t*6))%360;
      const y=(i*17+Math.floor(t*2))%110;
      if(y>30 && x>36 && x<324) continue;
      const bright=Math.sin(t*3+i)>.7;
      rect(sky,x,y,bright?2:1,1,bright?"#fffadd":"#a87dbb");
    }
    for(const side of [-1,1]) {
      const x=Math.round(180+side*(90+Math.cos(t*.7)*9));
      const y=Math.round(226+Math.sin(t*2+side)*4);
      poly(sky,x,y,[[-2,6],[2,6],[side*26,55]],"#ffd583a0");
      Art.drawShip(sky,"player",x,y,1.1);
    }
    const x=Math.round(180+Math.sin(t*.85)*15),y=Math.round(270+Math.sin(t*1.7)*5);
    for(const side of [-1,1]) {
      const offset=x+side*22;
      const flare=Math.floor(45+Math.sin(t*36)*5);
      poly(sky,offset,y+30,[[-9,0],[9,0],[2,flare+14],[-3,flare]],"#fc427d90");
      poly(sky,offset,y+30,[[-6,0],[6,0],[1,flare]],"#ff9a45");
      poly(sky,offset,y+30,[[-3,0],[3,0],[0,flare*.67]],"#fff6bc");
    }
    Art.drawShip(sky,"player",x,y,5.5);
  }

  function label(node,value) {
    if(node.textContent!==value) node.textContent=value;
  }
  let lastMap=-1;
  function display(now) {
    const launch=state==="title";
    if (panel.hidden===launch) {
      panel.hidden=!launch;
      ui.overlay.classList.toggle("launch",launch);
    }
    if (launch) flyby(now/1000);
    if (now-lastMap>=65) {
      lastMap=now;
      const {weapon,charge,dash,chain,combo}=indicators;
      label(weapon,game.overdrive ? "Boost "+Math.ceil(game.overdrive)+"s" : ["","Single","Twin","Spread"][game.power]);
      label(charge,game.dashCooldown ? game.dashCooldown.toFixed(1)+"s" : "Ready");
      label(chain,game.combo+" ×"+game.multiplier);
      dash.style.transform="scaleX("+(1-game.dashCooldown/2.4)+")";
      combo.style.transform="scaleX("+Math.max(0,game.comboTime/2.7)+")";
      map.drawImage(canvas,0,0,360,214,0,0,140,66);
      const px=Math.floor(game.ship.x*140/360);
      rect(map,px,0,1,66,"#84fff77a");
      poly(map,px,63,[[-4,0],[0,-6],[4,0]],"#fff6a1");
    }
    requestAnimationFrame(display);
  }
  requestAnimationFrame(display);
})();
