"use strict";

const Art = (() => {
  const width = 360, period = 4096;
  function surface(w, h) {
    const canvas = document.createElement("canvas");
    canvas.width = w;
    canvas.height = h;
    return canvas;
  }

  function rect(ctx, x, y, w, h, color) {
    ctx.fillStyle = color;
    ctx.fillRect(Math.floor(x), Math.floor(y), w, h);
  }

  function poly(ctx, x, y, coordinates, color) {
    ctx.fillStyle = color;
    ctx.beginPath();
    coordinates.forEach(([dx,dy], i) => ctx[i ? "lineTo" : "moveTo"](Math.round(x + dx), Math.round(y + dy)));
    ctx.closePath();
    ctx.fill();
  }

  // Each line runs from port wingtip to centerline. The shaded side uses a second ramp.
  const ink = {
    k:"#0c1026", d:"#24213b", b:"#414165", s:"#727a9c", l:"#a4bfd0",
    w:"#f8f9dd", c:"#befffb", t:"#50f1ff", e:"#1892c9", n:"#244b83",
    y:"#fff4a4", a:"#ffbb34", o:"#f56e24", r:"#db303b", m:"#942347",
    p:"#ff6486", v:"#8636a6", f:"#f5a2ee"
  };
  const shade = {...ink, w:"#c5e6f5", l:"#7a99bf", s:"#545b8a", b:"#343256",
    a:"#ed852e", o:"#de4334", r:"#ab2043", p:"#eb376d", t:"#28bccf"};
  function mirrored(rows) {
    const half = rows[0].length;
    const tile = surface(half*2-1,rows.length);
    const pen = tile.getContext("2d");
    rows.forEach((row,y) => {
      for (let x=0;x<half;x++) {
        if (!ink[row[x]]) continue;
        rect(pen,x,y,1,1,ink[row[x]]);
        if (x < half-1) rect(pen,tile.width-x-1,y,1,1,shade[row[x]]);
      }
    });
    return tile;
  }

  const ships = {
    player:mirrored([
      "...............k",
      "..............kw",
      "..............kw",
      ".............klw",
      ".............kww",
      "............ksww",
      ".......k....klwa",
      "......kwk...klwa",
      "......kwk..klwwo",
      "......klk..kwlsk",
      ".....kalk.klwknc",
      ".....kwsk.kwktcc",
      "..k..kwlkkwwkttt",
      "..k.klwwkswlketn",
      ".kwkkawwblwlkenn",
      ".kwkowwlswawknnn",
      ".kaknwlblwowlkdd",
      "klwkwlswwlrowlkk",
      "kwwwwwwwlskrwlls",
      "klwwoooldkkswwwl",
      "ksworrbklwlkawwl",
      "ksrrdkklssskolww",
      "kmdkk.klbdbkrlww",
      "kk....kwllwkslwa",
      "......kbbbbkkswa",
      "......kttttk.ksa",
      "......kcccck..kl",
      ".......kkkk....k"
    ]),
    scout:mirrored([
      "..k.....kk", ".kak...kro", ".kork.kpao", "kyrmkkramd",
      "koomroorkk", "korrmrrkcy", "kamdkrlkty", "krkk.kpakn",
      "kk...kroak", "......kora", ".......kro", "........kk"
    ]),
    dart:mirrored([
      ".k......k", "kfk....kf", "kpk...kpp", "kvpk.kpvd", "kmpfkpmkn",
      ".kvpfvkct", ".kmvpkktn", "..kvmfkdn", "...kmpkfa", "....kvpfa",
      ".....kvpo", "......kpr", ".......km", "........k"
    ]),
    gunship:mirrored([
      "...kkk.......kkk","..ktttk.....klwl","..kdndk....klrrr",".kssbssk..ksrpoa",
      ".kwolllkkkbkommd","klorrrosbdskmmkk","kwrrmrrrwlsbkkcy","kadrddkaorsoaktt",
      "kakllskrooomakne","krkbdbkrmdkorkkn","kmkdddkmdklsrmkd","kkkslskkkkrlomae",
      "..kakak..kkrrooo","..kdkdk....krmoa","..kk.kk.....kmrr",".............kkk"
    ]),
    turret:mirrored([
      "....kkkkkkk","..kkssllssl",".klbbkbbkkb",".kskklwwwlo","ksbklrooorr",
      "kbkloorrmrr","klkowrmdddm","kskrrdkbsbk","kbkmmkslslk","kbkdkkbbdbd",
      ".kbbkkbwdwl",".ksskkbwdwl","..kkk.kbdbl","......kbbbs","......kkakk"
    ])
  };
  const scales = {player:1.75,scout:1.45,dart:1.55,gunship:1.85,turret:1.75};
  const shadows = {};
  for (const [name, ship] of Object.entries(ships)) {
    const shadow = surface(ship.width,ship.height);
    const pen = shadow.getContext("2d");
    pen.drawImage(ship,0,0);
    pen.globalCompositeOperation = "source-in";
    rect(pen,0,0,ship.width,ship.height,"#050c27a6");
    shadows[name] = shadow;
  }
  function drawShip(ctx,name,x,y,scale = 1,bank = 0) {
    const ship = ships[name];
    const ratio = scale/scales[name];
    const w = Math.round(ship.width*ratio), h = Math.round(ship.height*ratio);
    const left = Math.round(x-w/2), top = Math.round(y-h/2);
    const shadowDistance = name==="turret" ? 3 : 8;
    ctx.drawImage(shadows[name],left+shadowDistance,top+shadowDistance,w,h);
    if (name !== "player" || Math.abs(bank)<.14) {
      ctx.drawImage(ship,left,top,w,h);
      return;
    }
    const tilt = Math.min(1,Math.abs(bank));
    for (let side=-1;side<=1;side+=2) {
      const wing = Math.round(w/2*(side*bank<0 ? 1 : 1-.45*tilt));
      const start = Math.round(x) - (side<0 ? wing-1 : 0);
      ctx.drawImage(ship,side<0 ? 0 : 15,0,16,ship.height,start,top,wing,h);
    }
  }

  // Seamless value noise, with a power-of-two vertical repeat for long flights.
  let seed = 41881;
  function random() {
    seed = (Math.imul(seed,1664525)+1013904223)>>>0;
    return seed/4294967296;
  }
  const field = Float32Array.from({length:65536},()=>random()-.5);
  const mix = (a,b,t) => a+(b-a)*t;
  function noise(x,y,unit) {
    const u = x/unit, v = y/unit;
    const ix = Math.floor(u), iy = Math.floor(v);
    const a = ix + (iy & (period/unit-1))*197;
    const b = ix + ((iy+1) & (period/unit-1))*197;
    return mix(mix(field[a&65535],field[(a+1)&65535],u-ix),
      mix(field[b&65535],field[(b+1)&65535],u-ix),v-iy);
  }
  function colors(hex) {
    return hex.split(" ").map(code => {
      const rgb = parseInt(code,16);
      return 0xff000000 | ((rgb&255)<<16) | (rgb&65280) | (rgb>>16);
    });
  }
  const water = colors("081836 0a2041 0b2a50 0a365e 0a4569 095875 096e80 11868e 24a298 52c6aa 95dfba");
  const cliff = colors("172039 29223e 412645 58334d 724053 8b4a51 ac5a4e c46e52 db895c efab6a f7cc84");
  const plateau = colors("492d46 67384b 82464d a2544b b96950 ce8156 e19b60 eeb471");
  const terrain = surface(width,period);
  const brush = terrain.getContext("2d");
  const map = brush.createImageData(width,period);
  const pixels = new Uint32Array(map.data.buffer);
  const elevation = new Float32Array(pixels.length);
  const islands = [[160,210,40,74],[220,690,34,100],[118,1030,25,51],[179,1540,38,90],
    [222,1976,46,92],[111,2350,31,53],[190,2802,41,87],[252,3320,24,117],[150,3810,39,103]];
  for (let y=0;y<period;y++) {
    const center = 180+noise(11,y,256)*110+noise(36,y,128)*56;
    const radius = 93+noise(203,y,128)*65+noise(303,y,64)*32;
    const island = islands.find(([,cy,,ry])=>Math.abs(y-cy)<ry+85);
    for (let x=0;x<width;x++) {
      const index = y*width+x;
      let edge = Math.abs(x-center)-radius;
      if (island) {
        const [cx,cy,rx,ry] = island;
        const dy = (y-cy)*rx/ry;
        const taper = Math.max(0,Math.abs(y-cy)-ry);
        edge = Math.max(edge,rx-Math.sqrt((x-cx)**2+dy*dy)-taper*.62);
      }
      elevation[index] = edge + 36*noise(x,y,32)+16*noise(x,y,16)+9*noise(x,y,8)+4*noise(x,y,4)+random()*1.4;
    }
  }

  const limit = (n,max) => Math.min(max,Math.max(0,Math.floor(n)));
  for (let y=0;y<period;y++) {
    for (let x=0;x<width;x++) {
      const index = y*width+x;
      const z = elevation[index];
      const grain = random()-.5;
      const broad = noise(x,y,32);
      const facet = noise(x,y,8);
      if (z < 0) {
        const shoal = Math.max(0,6+z*.18);
        const current = noise(x*2,y,32)*2+noise(x,y,64)*3;
        const ripple = noise(x*.5,y,4)+grain*.3;
        const foam = z>-2 && grain>-.22 ? 2 : 0;
        pixels[index] = water[limit(3.4+shoal+current+ripple+foam,10)];
        continue;
      }
      const upstream = elevation[((y+period-2)%period)*width+Math.max(0,x-2)];
      const light = Math.max(-2,Math.min(2,(z-upstream)*.55));
      const terrace = (z+Math.max(0,z-9)*.16+facet*2)%28;
      const fragment = noise(x*2,y,8)+noise(x*2,y,4)*.6;
      let value = 3.7+2.4*broad+fragment*3+grain*.8;
      if (terrace<14) {
        value += light+terrace*.16;
        if (terrace<2 || terrace>8 && terrace<9) value-=1.7;
        if (terrace>12.1) value+=2;
        pixels[index] = cliff[limit(value,10)];
      } else {
        value += 1.1+facet*2+grain-light*.36;
        if (terrace>25) value-=1.8;
        pixels[index] = plateau[limit(value,7)];
      }
    }
  }
  brush.putImageData(map,0,0);

  // Rock gardens and banks of small umbrella pines.
  function pine(x,y,size) {
    const layers = ["#152235","#1a3a40","#26534b","#3d7757","#78a456","#b7c66a"];
    rect(brush,x+2,y+size-1,size+2,3,"#201c35a8");
    for (let i=0;i<5;i++) {
      const r = Math.ceil(size*(1-i*.15));
      const left = x-r-(i>>1), top = y-r-i;
      rect(brush,left+1,top,2*r-1,r+2,layers[i]);
      rect(brush,left,top+1,2*r+1,r,layers[i]);
      rect(brush,left+1,top+1,r,1,layers[i+1]);
    }
  }
  for (let i=0;i<4200;i++) {
    const x = Math.floor(random()*width), y = Math.floor(random()*period);
    const z = elevation[y*width+x];
    if (z<3 || z%24>16) continue;
    const r = 2+Math.floor(random()*5);
    rect(brush,x+2,y+2,r+1,r,"#34213d84");
    rect(brush,x,y,r,r,"#774051");
    rect(brush,x,y,r,2,"#d57c54");
    rect(brush,x,y,r-1,1,"#eba769");
  }
  for (let i=0;i<500;i++) {
    const cx = random()*width, cy = random()*period;
    for (let j=0;j<18;j++) {
      const x = Math.floor(cx+random()*25-12), y = Math.floor(cy+random()*17-8);
      if (x<0 || x>=width || y<6 || y>=period-6) continue;
      const z = elevation[y*width+x];
      if (z>7 && z%24>9) pine(x,y,2+Math.floor(random()*5));
    }
  }

  function platform(x,y,direction) {
    brush.save();
    brush.translate(x,y);
    brush.scale(direction,1);
    for (let i=0;i<2;i++) {
      const top = i*35;
      rect(brush,0,top+4,92,8,"#10203d99");
      rect(brush,0,top,92,7,"#1b2643");
      rect(brush,0,top+1,92,3,"#68748a");
      rect(brush,0,top+1,92,1,"#adb0a1");
      for (let x=4;x<90;x+=11) {
        rect(brush,x,top,2,6,"#30354c");
        rect(brush,x,top,1,2,"#d0b37d");
      }
    }
    for (const [x,y,w,h] of [[18,-7,33,58],[60,8,19,27],[82,-3,13,48]]) {
      rect(brush,x+4,y+6,w,h,"#10132c91");
      rect(brush,x,y,w,h,"#17263d");
      rect(brush,x+1,y+1,w-3,h-3,"#646578");
      rect(brush,x+2,y+2,w-5,h-5,"#41435b");
      rect(brush,x+1,y+1,w-3,1,"#cdb693");
      for (let i=4;i<h-5;i+=5) {
        rect(brush,x+4,y+i,w-8,3,"#252a40");
        rect(brush,x+4,y+i,w-8,1,"#818595");
      }
      rect(brush,x+w-4,y+3,2,3,"#ffa64c");
      rect(brush,x+2,y+h-5,2,2,"#6ddbc4");
    }
    brush.restore();
  }
  for (const y of [326,980,1630,2190,2670,3490,3940]) {
    if (y%4) platform(0,y,1);
    if (y%5 || y===980 || y===3490) platform(width,y+46,-1);
  }

  const mist = surface(360,512);
  const sky = mist.getContext("2d");
  for (let y=0;y<512;y+=2) {
    for (let x=0;x<360;x+=2) {
      const density = noise(x,y,64)+noise(x,y,16)*.36+noise(x,y,8)*.18;
      if (density>.20 && y>45 && y<470) {
        sky.globalAlpha = Math.min(.14,(density-.2)*.46);
        rect(sky,x,y,2,2,"#cee2ea");
      }
    }
  }
  const sparkles = Array.from({length:350},()=>({
    x:Math.floor(random()*353), base:random()*512, phase:random()*Math.PI*2,
    speed:5+random()*16, length:2+Math.floor(random()*5)
  }));
  function landscape(ctx,scroll,time) {
    const offset = (-Math.floor(scroll))&(period-1);
    const height = Math.min(period-offset,448);
    ctx.drawImage(terrain,0,offset,width,height,0,0,width,height);
    if (height<448) ctx.drawImage(terrain,0,0,width,448-height,0,height,width,448-height);
    for (const {x,base,phase,speed,length} of sparkles) {
      const y = Math.floor(base+scroll+time*speed)&511;
      if (y>=448) continue;
      const z = elevation[((y+offset)&(period-1))*width+x];
      if (z>-2) continue;
      const light = Math.sin(time*2.8+phase);
      if (light<-.45) continue;
      const streak = Math.ceil(length*(.58+.38*light));
      rect(ctx,x,y,streak,1,z>-10 ? "#a7e8cf99" : "#5ac5d24a");
      if (light>.82) rect(ctx,x+3,y+2,streak-1,1,"#9de6e34d");
    }
    const drift = Math.floor(scroll*1.48)&511;
    ctx.drawImage(mist,0,drift-512);
    ctx.drawImage(mist,0,drift);
  }

  // Multi-layered gate frigate with recessed heat exchangers, swiveling drive
  // rings and forward lances. Bake the plating once, light the running parts live.
  const hull = surface(120,84);
  const pen = hull.getContext("2d");
  pen.translate(60,42);
  const plate = (points,color) => poly(pen,0,0,points,color);
  const panel = (x,y,w,h,color) => rect(pen,x,y,w,h,color);
  for (const direction of [-1,1]) {
    pen.save();
    pen.scale(direction,1);
    plate([[0,-35],[12,-35],[20,-22],[28,-22],[35,-34],[48,-34],[57,-19],[57,15],[50,27],[36,27],[28,17],[14,21],[8,38],[0,38]],ink.k);
    plate([[10,-19],[49,-19],[49,18],[11,16]],ink.b);
    for (let i=0;i<6;i++) {
      panel(15,-16+i*5,21,4,ink.d);
      panel(17,-16+i*5,20,1,ink.s);
      panel(19,-15+i*5,14,1,ink.m);
    }
    plate([[30,-22],[37,-31],[46,-31],[54,-18],[54,13],[48,23],[37,23],[30,14]],ink.m);
    plate([[32,-19],[38,-29],[46,-29],[52,-17],[52,9],[46,15],[36,15],[32,9]],ink.r);
    plate([[32,-19],[38,-29],[46,-29],[51,-19],[49,-15],[35,-15]],ink.o);
    panel(38,-30,8,2,ink.y);
    panel(35,-24,3,6,ink.a);
    panel(48,-21,2,5,ink.y);
    panel(35,-12,14,17,ink.k);
    for (let i=0;i<4;i++) {
      panel(36,-11+4*i,12,2,ink.b);
      panel(36,-11+4*i,11,1,ink.s);
      panel(38,-9+4*i,7,1,ink.o);
    }
    panel(34,7,16,5,ink.d);
    panel(34,7,16,1,ink.l);
    panel(37,10,10,17,ink.k);
    panel(38,11,8,13,ink.b);
    panel(39,12,2,12,ink.l);
    panel(43,12,1,12,ink.s);
    panel(38,20,8,2,ink.d);
    panel(39,24,6,2,ink.a);
    for (let i=0;i<3;i++) panel(52,-7+i*4,2,2,ink.a);
    plate([[0,-33],[11,-33],[19,-17],[19,17],[7,34],[0,34]],ink.s);
    plate([[1,-31],[10,-31],[17,-15],[17,15],[5,32],[1,32]],ink.d);
    plate([[4,-30],[10,-30],[16,-14],[13,-10],[7,-20]],ink.r);
    panel(10,-19,2,5,ink.a);
    for (let i=0;i<4;i++) {
      panel(14-i*2,14+4*i,5,3,ink.m);
      panel(14-i*2,14+4*i,5,1,ink.o);
    }
    pen.restore();
  }
  function boss(ctx,x,y,time,damaged) {
    x=Math.round(x);
    y=Math.round(y);
    ctx.drawImage(hull,x-60,y-42);
    if (damaged) {
      ctx.save();
      ctx.globalAlpha=.45;
      ctx.globalCompositeOperation="lighter";
      ctx.drawImage(hull,x-60,y-42);
      ctx.restore();
    }
    for (const side of [-1,1]) {
      const engine=x+42*side;
      rect(ctx,engine-4,y-33,8,4,"#ff7656");
      rect(ctx,engine-2,y-35,4,5,"#fff4be");
      rect(ctx,engine-2,y+24,4,2,Math.sin(time*9)>0 ? "#fff4be" : "#e93751");
    }
    const pulse = Math.sin(time*7)*.5+.5;
    for (let i=0;i<4;i++) {
      const size = [16,14,11,8][i];
      const color = [ink.k,ink.b,ink.m,ink.r][i];
      const corner = Math.floor(size*.42);
      poly(ctx,x,y,[[-corner,-size],[corner,-size],[size,-corner],[size,corner],[corner,size],
        [-corner,size],[-size,corner],[-size,-corner]],color);
    }
    for (let i=0;i<12;i++) {
      const angle = i*Math.PI/6+time*.76;
      rect(ctx,x+Math.cos(angle)*12-1,y+Math.sin(angle)*12-1,3,3,i%2 ? ink.o : ink.y);
    }
    rect(ctx,x-7,y-3,14,6,ink.o);
    rect(ctx,x-3,y-7,6,14,ink.o);
    rect(ctx,x-4,y-4,8,8,ink.a);
    rect(ctx,x-2,y-3,4,6,pulse>.3 ? ink.w : ink.y);
  }

  return {drawShip,landscape,boss,rect,poly};
})();
