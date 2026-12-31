"use strict";

const canvas = document.getElementById("field");
const ctx = canvas.getContext("2d", {alpha:false});
ctx.imageSmoothingEnabled = false;
const W = canvas.width, H = canvas.height;
const ui = Object.fromEntries(["score","best","hull","pulse","sector","route-fill","distance","overlay",
  "eyebrow","headline","briefing","action","status","notice","boss-meter","boss-health","sound","sound-label"]
  .map(id => [id,document.getElementById(id)]));
const keys = new Set();
const movement = new Set(["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","KeyA","KeyD","KeyW","KeyS"]);
const pointer = {active:false, firing:false, x:W/2, y:H-60};
const clamp = (n,low,high) => Math.max(low,Math.min(high,n));
const choice = array => array[Math.floor(Math.random()*array.length)];
const formatScore = n => String(n).padStart(6,"0");
const sparkColors = ["#fff5ad","#ffcc70","#ff935e","#ec526d","#9f4080","#74e3d7"];
const waves = [
  [.55,"scout",153,5,28,1], [3.5,"scout",265,5,29,-1], [6,"scout",96,5,30,1], [9,"dart",108,3,34,1],
  [10.8,"dart",254,3,34,-1], [13,"turret",50,1,0,1], [14.5,"gunship",245,2,55,-1],
  [18,"scout",90,6,22,1], [20,"scout",274,6,23,-1], [22,"turret",301,2,43,1],
  [24,"dart",146,5,27,1], [27,"gunship",103,2,53,1], [27.7,"gunship",265,2,53,-1],
  [31,"scout",58,6,29,1], [32.5,"scout",304,6,29,-1], [35,"turret",53,2,44,1],
  [37,"dart",169,5,23,-1], [39,"gunship",211,3,47,-1], [42,"scout",267,7,28,-1],
  [44,"dart",114,5,24,1], [45.5,"dart",260,5,24,-1], [48,"turret",303,2,50,1],
  [50,"gunship",93,2,50,1], [51,"gunship",271,2,50,-1], [54,"scout",77,6,26,1],
  [55,"scout",288,6,26,-1], [58,"dart",181,5,26,1], [60,"scout",180,7,38,1]
];
const drops = [[3,180,"power"],[11,157,"power"],[25,220,"power"],[37,148,"hull"],[47,207,"bomb"],[55,180,"hull"],[58,180,"power"]];
const bossTime = 64;
const enemyData = {
  scout:{hp:1, speed:69, radius:9, score:100, scale:1.45},
  dart:{hp:2, speed:94, radius:9, score:170, scale:1.55},
  gunship:{hp:7, speed:46, radius:15, score:440, scale:1.85},
  turret:{hp:5, speed:47, radius:12, score:310, scale:1.75}
};
let state = "title", game, sceneTime = 0, scroll = 1355, best = 0;
let lastFrame = 0, accumulator = 0;
const step = 1 / 120;

const arcadeButton = document.getElementById("arcade");
const aceButton = document.getElementById("ace");
let aceMode = false;
function bestKey() {
  return aceMode ? "ember-best-ace" : "ember-best";
}

function selectMode(ace) {
  if (state==="playing" || state==="paused") return;
  aceMode = ace;
  arcadeButton.blur();
  aceButton.blur();
  arcadeButton.setAttribute("aria-pressed",String(!ace));
  aceButton.setAttribute("aria-pressed",String(ace));
  best = 0;
  try { best = Number(localStorage.getItem(bestKey())) || 0; } catch {}
  game = freshGame();
  path();
  refresh();
  screen("title");
  if (ace) ui.briefing.innerHTML = "Faster volleys. Reinforced floodgate.<br>Double points for every kill.";
}
arcadeButton.onclick = () => selectMode(false);
aceButton.onclick = () => selectMode(true);

function freshGame() {
  return {
    time:0, wave:0, drop:0, kills:0, score:0, bomb:2, power:1,
    hull:3, shot:0, hit:0, flash:0, shake:0, clearing:0,
    noticeTime:0, boss:null, sector:0,
    dashCooldown:0, dashTime:0, dashX:0, dashY:0, bank:0, trail:[],
    combo:0, comboTime:0, multiplier:1, overdrive:0, labels:[],
    ship:{x:W/2,y:H-58}, enemies:[], shots:[], hostile:[], pickups:[], particles:[], rings:[]
  };
}
game = freshGame();

function refresh() {
  ui.score.textContent = formatScore(game.score);
  ui.best.textContent = formatScore(Math.max(best,game.score));
  ui.pulse.textContent = "× " + game.bomb;
  [...ui.hull.children].forEach((pip,i)=>pip.classList.toggle("lost",i >= game.hull));
  ui.hull.setAttribute("aria-label",game.hull + " hull points");
  ui["sound-label"].textContent = Sound.muted ? "SOUND OFF" : "SOUND ON";
  ui.sound.setAttribute("aria-pressed",String(Sound.muted));
}

function note(message, length = 1.9) {
  ui.notice.textContent = message;
  game.noticeTime = length;
}

function path() {
  const sections = ["Bluewater<br>Trench","Cinder<br>Terraces","Floodgate<br>Approach","The<br>Floodgate"];
  const percent = state === "clear" ? 100 : Math.min(99, game.boss ? 91 + Math.floor(9 * (1 - game.boss.hp/game.boss.max)) : Math.floor(game.time / bossTime * 91));
  ui.sector.innerHTML = sections[game.sector];
  ui["route-fill"].style.width = percent + "%";
  ui.distance.textContent = game.boss && state !== "clear" ? "HOSTILE CONTACT" : percent + "% CLEARED";
}

function screen(next) {
  state = next;
  arcadeButton.disabled = aceButton.disabled = next==="playing" || next==="paused";
  const screens = {
    title:["THE CINDER RUN","EMBER","CURRENT","Follow the bluewater trench.<br>Break the siege at the floodgate.","LAUNCH SORTIE","AWAITING LAUNCH"],
    paused:["SORTIE ON HOLD","FLIGHT","PAUSED","The floodgate can wait.","RESUME FLIGHT","FLIGHT PAUSED"],
    failed:["SIGNAL LOST","HULL","BREACHED",formatScore(game.score)+" points · "+game.kills+" targets down","RETRY SORTIE","SORTIE ENDED"],
    clear:["FLOODGATE SECURED","SORTIE","COMPLETE",formatScore(game.score)+" points · "+game.kills+" targets down","FLY AGAIN","SORTIE COMPLETE"]
  };
  ui.overlay.hidden = next === "playing";
  ui.notice.hidden = next !== "playing";
  ui["boss-meter"].hidden = next !== "playing" || !game.boss || !!game.clearing;
  if (next === "playing") {
    ui.status.textContent = game.boss ? "LOCKKEEPER ENGAGED" : "SORTIE IN PROGRESS";
    ui.action.blur();
    Sound.mode(game.boss ? "boss" : "flight");
    return;
  }
  const [eyebrow, top, bottom, copy, button, status] = screens[next];
  ui.eyebrow.textContent = eyebrow;
  ui.headline.children[0].textContent = top;
  ui.headline.children[1].textContent = bottom;
  ui.headline.classList.toggle("compact",next !== "title");
  ui.briefing.innerHTML = copy;
  ui.action.innerHTML = button + " <span>↵</span>";
  ui.status.textContent = status;
  Sound.mode(next === "title" ? "idle" : "paused");
  if (next !== "title") ui.action.focus({preventScroll:true});
}

function begin() {
  Sound.wake();
  if (state === "paused") {
    screen("playing");
    return;
  }
  game = freshGame();
  pointer.active = false;
  pointer.firing = false;
  scroll = 0;
  ui.notice.textContent = "";
  ui["boss-meter"].hidden = true;
  Sound.mode("idle");
  screen("playing");
  refresh();
  path();
  note("BLUEWATER TRENCH");
  Sound.fx("launch");
}

function pause() {
  if (state !== "playing") return;
  keys.clear();
  pointer.active = false;
  pointer.firing = false;
  screen("paused");
}

function points(amount) {
  game.score += amount;
  if (game.score > best) {
    best = game.score;
    try { localStorage.setItem(bestKey(),String(best)); } catch {}
  }
  refresh();
}

function boom(x,y,strength = 1) {
  game.shake = Math.max(game.shake,.105 * strength);
  game.rings.push({x,y,age:0,length:.28+strength*.10,size:17*strength,color:"#ffc475"});
  for (let i=0;i<14*strength;i++) {
    const angle = Math.random()*Math.PI*2;
    const velocity = 13 + Math.random()*75*strength;
    const age = .21 + Math.random()*.49;
    game.particles.push({x,y,vx:Math.cos(angle)*velocity,vy:Math.sin(angle)*velocity,
      age,length:age,color:choice(sparkColors),size:1+Math.floor(Math.random()*3*strength)});
  }
  for (let i=0;i<3*strength;i++) {
    const age = .45 + Math.random()*.45;
    game.particles.push({x:x-10+Math.random()*20,y,vx:Math.random()*24-12,vy:8+Math.random()*20,
      age,length:age,color:choice(["#51466e","#6b5168","#9a546c"]),size:5+Math.random()*7});
  }
}

function pickup(x,y,kind) {
  game.pickups.push({x,y,kind,age:0,origin:x});
}

function label(x,y,text,color="#ffefad") {
  game.labels.push({x:clamp(x,36,W-36),y,text,color,life:.78});
}

function down(enemy) {
  if (enemy.dead) return;
  enemy.dead = true;
  game.kills++;
  game.combo++;
  game.comboTime = 2.7;
  const nextMultiplier = Math.min(5,1+Math.floor(game.combo/3));
  if (nextMultiplier > game.multiplier) {
    game.multiplier = nextMultiplier;
    label(enemy.x,enemy.y-18,"×"+nextMultiplier+" CHAIN","#95fff3");
    Sound.fx("combo");
  }
  const value = enemy.score * game.multiplier * (aceMode ? 2 : 1);
  label(enemy.x,enemy.y,"+"+value);
  points(value);
  boom(enemy.x,enemy.y,enemy.kind==="gunship" ? 1.55 : 1);
  Sound.fx("burst");
  if (game.kills%10===0) {
    const reward = game.power<3 || game.kills%20===0 ? "power" : "bomb";
    pickup(enemy.x,enemy.y,reward);
  }
}

function bossDown() {
  const enemy = game.boss;
  if (!enemy || game.clearing) return;
  enemy.hp = 0;
  game.clearing = 2.4;
  ui["boss-meter"].hidden = true;
  game.enemies.length = 0;
  game.pickups.length = 0;
  game.shots.length = 0;
  game.hostile.length = 0;
  game.kills++;
  for (const [x,y,s] of [[0,0,2.6],[-32,-15,1.6],[36,7,1.4],[-16,24,1.4]]) boom(enemy.x+x,enemy.y+y,s);
  game.flash = .4;
  points(5000 + game.hull * 1000);
  Sound.fx("bomb");
  note("LOCKKEEPER DESTROYED",2.35);
}

function pulse() {
  if (!game.bomb || game.clearing) return;
  game.bomb--;
  game.hit = Math.max(game.hit,.55);
  if (game.boss) game.boss.beam = null;
  game.flash = .42;
  game.shake = .42;
  game.rings.push({x:game.ship.x,y:game.ship.y,age:0,length:.55,size:500,color:"#a0ffe4"});
  game.hostile.length = 0;
  for (const enemy of game.enemies) {
    if (enemy.y > -5 && enemy.y < H+10) down(enemy);
  }
  if (game.boss && game.boss.y > 20) {
    game.boss.hp -= 25;
    game.boss.hit = .3;
    if (game.boss.hp <= 0) bossDown();
  }
  refresh();
  Sound.fx("bomb");
}

function hurt() {
  if (game.hit || game.clearing || state !== "playing") return;
  game.comboTime = 0;
  game.combo = 0;
  game.multiplier = 1;
  game.overdrive = 0;
  game.hull--;
  game.hit = 2.1;
  game.flash = .13;
  boom(game.ship.x,game.ship.y,game.hull ? .75 : 1.8);
  Sound.fx("damage");
  if (game.hull === 0) {
    ui["boss-meter"].hidden = true;
    screen("failed");
    Sound.fx("failed");
  } else {
    game.power = Math.max(1,game.power-1);
    note("HULL DAMAGED",1.15);
  }
  refresh();
}

function fire() {
  const {x,y} = game.ship;
  const speeds = game.overdrive ? [-122,-42,0,42,122] :
    game.power === 1 ? [0] : game.power === 2 ? [-6,6] : [-65,0,65];
  for (const [index,vx] of speeds.entries()) {
    const offset = (index-(speeds.length-1)/2)*6;
    game.shots.push({x:x+offset,y:y-11,vx,vy:-510,hot:game.overdrive>0});
  }
  game.shot = game.overdrive ? .078 : .11;
  Sound.fx("shot");
}

function aimed(x,y,speed,count=1,spread=.18,kind="ember") {
  const direction = Math.atan2(game.ship.y-y,game.ship.x-x);
  for (let i=0;i<count;i++) {
    const angle=direction + (i-(count-1)/2)*spread;
    game.hostile.push({x,y,vx:Math.cos(angle)*speed,vy:Math.sin(angle)*speed,kind});
  }
}

function spawn([time,kind,origin,count,gap,side]) {
  for (let i=0;i<count;i++) {
    const data = enemyData[kind];
    const rank = i-(count-1)/2;
    const weaving = kind==="scout" && time>=18 && time<60;
    const x = clamp(origin+rank*gap,23,W-23);
    const y = weaving ? -18-i*26 : -18-Math.abs(rank)*20;
    game.enemies.push({kind,origin:x,x,y,baseY:y,time:0,side,index:i,weaving,
      ...data,reload:1.2+i*.29,hit:0,dead:false});
  }
}

function enemyStep(enemy,dt) {
  if (enemy.dead) return;
  enemy.time += dt;
  enemy.hit = Math.max(0,enemy.hit-dt);
  enemy.y += enemy.speed*dt;
  const t = enemy.time;
  if (enemy.weaving) {
    // Followers retrace their leader's path a fraction of a second behind.
    enemy.x = W/2 - enemy.side*128*Math.cos(enemy.y*.015);
  } else if (enemy.kind==="scout") {
    enemy.x = enemy.origin + Math.sin(t*1.6)*27*enemy.side;
  } else if (enemy.kind==="dart") {
    enemy.x = enemy.origin + (1-Math.cos(t*1.27))*enemy.side*57;
    enemy.y = enemy.baseY + t*enemy.speed - 22*Math.sin(t*2);
  } else if (enemy.kind==="gunship") {
    enemy.x = enemy.origin + Math.sin(t*1.4)*26*enemy.side;
  }
  enemy.x = clamp(enemy.x,14,W-14);
  if (enemy.kind==="scout" && (!enemy.weaving || enemy.index%2===0)) return;
  enemy.reload -= dt*(aceMode ? 1.3 : 1);
  if (enemy.reload>0 || enemy.y<14 || enemy.y>H-82) return;
  if (nearby(enemy,game.ship,76)) {
    enemy.reload = .45;
    return;
  }
  if (enemy.kind==="gunship") {
    aimed(enemy.x,enemy.y+7,109,3,.31,"rose");
    enemy.reload = 2.85;
  } else {
    aimed(enemy.x,enemy.y+4,enemy.kind==="dart" ? 128 : 111);
    enemy.reload = enemy.kind==="scout" ? 5 : 3;
  }
}

function bossStep(dt) {
  const boss = game.boss;
  if (!boss || game.clearing) return;
  boss.hit = Math.max(0,boss.hit-dt);
  boss.age += dt;
  boss.x = W/2 + Math.sin(boss.age*.78)*89*Math.min(1,boss.age/4);
  boss.y = Math.min(88+Math.sin(boss.age*1.85)*11,boss.y+dt*55);
  if (boss.y<51) return;
  const phase = boss.hp < boss.max*.33 ? 3 : boss.hp < boss.max*.68 ? 2 : 1;
  if (phase>boss.phase) {
    boss.phase = phase;
    boss.reload = .53;
    boss.cycle = 0;
    boss.beam = null;
    game.hostile.length = 0;
    boom(boss.x+(phase===2 ? -36 : 36),boss.y);
    Sound.fx("phase");
    note(phase===2 ? "BEAM ONLINE" : "CORE EXPOSED",1.15);
    if (phase===2 && game.hull<3) pickup(boss.x,boss.y+30,"hull");
  }
  if (boss.beam) {
    const beam = boss.beam;
    const previous = beam.timer;
    beam.timer -= dt;
    if (previous>.42 && beam.timer<=.42) {
      Sound.fx("volley");
      game.shake = .18;
    }
    if (beam.timer<=.42 && game.ship.y>boss.y+25 && Math.abs(game.ship.x-beam.x)<12) hurt();
    if (beam.timer<=0) boss.beam = null;
  }
  boss.reload -= dt*(aceMode && !boss.beam ? 1.23 : 1);
  if (boss.reload>0) return;
  boss.cycle++;
  if (phase>=2 && boss.cycle%4===1) {
    boss.beam = {x:game.ship.x,timer:1.55};
    Sound.fx("warning");
    boss.reload = 1.78;
    return;
  }
  Sound.fx("volley");
  if (boss.cycle%2===0) {
    const swing = Math.sin(boss.cycle*2.3)*.24;
    for (let i=-5;i<=5;i++) {
      const angle = Math.PI/2 + swing + i*.19;
      game.hostile.push({x:boss.x,y:boss.y+29,vx:Math.cos(angle)*132,vy:Math.sin(angle)*132,kind:"rose"});
    }
  } else {
    for (const offset of [-42,42]) aimed(boss.x+offset,boss.y+19,phase===3 ? 158 : 132,3,.25);
  }
  boss.reload = phase===3 ? .77 : 1.1;
}

function steering() {
  const x = Number(keys.has("ArrowRight") || keys.has("KeyD")) - Number(keys.has("ArrowLeft") || keys.has("KeyA"));
  const y = Number(keys.has("ArrowDown") || keys.has("KeyS")) - Number(keys.has("ArrowUp") || keys.has("KeyW"));
  if (x || y) return {x,y,speed:244};
  if (pointer.active) return {x:pointer.x-game.ship.x,y:pointer.y-game.ship.y,speed:490,pointing:true};
  return {x:0,y:0,speed:0};
}

function dash() {
  if (state!=="playing" || game.dashCooldown || game.clearing) return;
  const {x,y} = steering();
  const distance = Math.hypot(x,y);
  game.dashX = distance>.5 ? x/distance : 0;
  game.dashY = distance>.5 ? y/distance : -1;
  game.dashCooldown = 2.4;
  game.dashTime = .14;
  game.hit = Math.max(game.hit,.30);
  pointer.active = false;
  game.rings.push({...game.ship,age:0,length:.24,size:32,color:"#5df7ff"});
  Sound.fx("dash");
}

function pilot(dt) {
  const ship = game.ship;
  const initialX = ship.x;
  if (game.dashTime>0) {
    if (Math.floor(game.dashTime*50)!==Math.floor((game.dashTime-dt)*50)) {
      game.trail.push({...ship,life:.18});
    }
    game.dashTime = Math.max(0,game.dashTime-dt);
    ship.x += game.dashX*625*dt;
    ship.y += game.dashY*625*dt;
  } else {
    const {x,y,speed,pointing} = steering();
    const distance = Math.hypot(x,y);
    if (distance) {
      const travel = pointing ? Math.min(distance,speed*dt) : speed*dt;
      ship.x += x*travel/distance;
      ship.y += y*travel/distance;
    }
  }
  ship.x = clamp(ship.x,14,W-14);
  ship.y = clamp(ship.y,19,H-16);
  game.bank += (clamp((ship.x-initialX)/(dt*244),-1,1)-game.bank)*dt*18;
  if (!game.shot && (keys.has("Space") || keys.has("KeyZ") || pointer.firing)) fire();
}

function nearby(a,b,radius) {
  return (a.x-b.x)**2+(a.y-b.y)**2 < radius**2;
}

function update(dt) {
  game.trail = game.trail.filter(ghost => (ghost.life-=dt)>0);
  game.labels = game.labels.filter(item => (item.life-=dt)>0);
  game.flash = Math.max(0,game.flash-dt);
  game.shake = Math.max(0,game.shake-dt);
  game.rings = game.rings.filter(ring => (ring.age += dt) < ring.length);
  for (const particle of game.particles) {
    particle.x += particle.vx*dt;
    particle.y += particle.vy*dt;
    particle.vx *= Math.pow(.38,dt);
    particle.vy *= Math.pow(.40,dt);
  }
  game.particles = game.particles.filter(particle => (particle.age -= dt) > 0);
  if (state !== "playing") return;
  if (game.clearing) {
    game.clearing -= dt;
    game.ship.y -= dt*(2.4-game.clearing)*200;
    if (game.clearing <= 0) {
      ui["boss-meter"].hidden = true;
      ui.notice.textContent = "";
      screen("clear");
      Sound.fx("clear");
      path();
    }
    return;
  }
  game.time += dt;
  game.dashCooldown = Math.max(0,game.dashCooldown-dt);
  game.overdrive = Math.max(0,game.overdrive-dt);
  if (game.comboTime>0 && (game.comboTime-=dt)<=0) {
    game.comboTime = 0;
    game.combo = 0;
    game.multiplier = 1;
  }
  game.hit = Math.max(0,game.hit-dt);
  game.shot = Math.max(0,game.shot-dt);
  if (game.noticeTime > 0 && (game.noticeTime-=dt)<=0) ui.notice.textContent="";
  const nextSector = game.time >= bossTime ? 3 : game.time >= 43 ? 2 : game.time >= 21 ? 1 : 0;
  if (nextSector !== game.sector) {
    game.sector = nextSector;
    if (nextSector < 3) note(nextSector === 1 ? "CINDER TERRACES" : "FLOODGATE APPROACH");
  }
  if (Math.floor(game.time*4) !== Math.floor((game.time-dt)*4)) path();
  while (waves[game.wave] && waves[game.wave][0]<=game.time) spawn(waves[game.wave++]);
  while (drops[game.drop] && drops[game.drop][0]<=game.time) {
    const [,x,kind] = drops[game.drop++];
    pickup(x,-12,kind);
  }
  if (game.time >= bossTime && !game.boss) {
    const health = aceMode ? 315 : 240;
    game.boss = {x:W/2,y:-52,hp:health,max:health,phase:1,beam:null,age:0,reload:1.0,cycle:0,hit:0};
    ui["boss-meter"].hidden = false;
    ui.status.textContent = "LOCKKEEPER ENGAGED";
    Sound.mode("boss");
    Sound.fx("warning");
    note("WARNING · LOCKKEEPER",2.7);
  }

  const ship = game.ship;
  pilot(dt);

  for (const enemy of game.enemies) enemyStep(enemy,dt);
  bossStep(dt);
  if (state!=="playing") return;
  const boss = game.boss;
  if (boss) ui["boss-health"].value = Math.max(0,boss.hp/boss.max);
  for (const shot of game.shots) {
    shot.x += shot.vx*dt;
    shot.y += shot.vy*dt;
    for (const enemy of game.enemies) {
      if (enemy.dead || !nearby(shot,enemy,enemy.radius)) continue;
      shot.dead = true;
      enemy.hit = .08;
      if (--enemy.hp === 0) down(enemy);
      break;
    }
    if (!shot.dead && boss && boss.y > -8 && Math.abs(shot.x-boss.x)<49 && Math.abs(shot.y-boss.y)<30) {
      shot.dead = true;
      boss.hit = .065;
      const core = Math.abs(shot.x-boss.x)<12;
      const damage = boss.phase===3 && core ? 2 : 1;
      boss.hp -= shot.hot && !core ? .5 : damage;
      if (boss.hp<=0) {
        bossDown();
        return;
      }
    }
  }
  if (game.clearing) return;
  game.shots = game.shots.filter(shot=>!shot.dead && shot.y>-12 && shot.x>-12 && shot.x<W+12);
  const projectileTime = dt*(aceMode ? 1.24 : 1);
  for (const shot of game.hostile) {
    shot.x += shot.vx*projectileTime;
    shot.y += shot.vy*projectileTime;
    if (nearby(shot,ship,shot.kind === "rose" ? 9 : 8)) {
      shot.dead = true;
      hurt();
    }
  }
  game.hostile = game.hostile.filter(shot=>!shot.dead && shot.y<H+20 && shot.y>-22 && shot.x>-22 && shot.x<W+22);
  if (state !== "playing") return;
  for (const enemy of game.enemies) {
    if (enemy.dead || enemy.kind==="turret" || !nearby(enemy,ship,enemy.radius+4)) continue;
    if (!game.hit) {
      down(enemy);
      hurt();
    }
  }
  if (boss && Math.abs(ship.x-boss.x)<54 && Math.abs(ship.y-boss.y)<31) hurt();
  if (state !== "playing") return;
  game.enemies = game.enemies.filter(enemy=>!enemy.dead && enemy.y<H+38);
  for (const item of game.pickups) {
    item.age += dt;
    item.y += 50*dt;
    item.x = item.origin + Math.sin(item.age*3.4)*11;
    if (nearby(item,ship,52)) {
      item.origin += (ship.x-item.x)*dt*11;
      item.y += (ship.y-item.y)*dt*11;
    }
    if (!nearby(item,ship,18)) continue;
    game.rings.push({...ship,age:0,length:.37,size:36,color:"#91ffe8"});
    item.dead = true;
    if (item.kind==="hull") {
      note(game.hull===3 ? "HULL AT MAX" : "HULL PATCHED");
      game.hull = Math.min(3,game.hull+1);
    } else if (item.kind==="bomb") {
      note(game.bomb===5 ? "PULSE AT MAX" : "PULSE CHARGED");
      game.bomb = Math.min(5,game.bomb+1);
    } else if (game.power===3) {
      game.overdrive = 8;
      note("OVERDRIVE");
    } else {
      game.power = Math.min(3,game.power+1);
      note(game.power===3 ? "SPREAD CANNON" : "TWIN CANNON");
    }
    points(250);
    Sound.fx("power");
  }
  game.pickups = game.pickups.filter(item=>!item.dead && item.y<H+20);
}

function drawPlayer(x,y,t) {
  const flame = Math.floor(5 + (Math.sin(t*92)*.5+.5)*8);
  for (const offset of [-7,7]) {
    Art.rect(ctx,x+offset-2,y+11,4,flame,"#dc795d");
    Art.rect(ctx,x+offset-1,y+10,2,flame-2,"#ffe3a0");
    Art.rect(ctx,x+offset,y+12+flame,1,2,"#ffad72");
  }
  for (const side of [-7,7]) {
    glow(x+side,y+16,12,game.overdrive ? "amber" : "cyan");
    Art.rect(ctx,x+side-1,y+11,2,flame-1,"#eeffff");
  }
  Art.drawShip(ctx,"player",x,y,1.75,game.bank);
  if (game.shot>.062) glow(x,y-13,11,game.overdrive ? "amber" : "cyan");
}

function drawPickup(item) {
  const {x,y,kind,age} = item;
  const color = {power:"#9dfff0",bomb:"#ffc681",hull:"#ffa4c7"}[kind];
  glow(x,y,19+Math.sin(age*6)*3,kind==="power" ? "cyan" : "amber");
  Art.poly(ctx,x,y,[[0,-11],[11,0],[0,11],[-11,0]],color);
  Art.poly(ctx,x,y,[[0,-8],[8,0],[0,8],[-8,0]],"#26334b");
  if (kind === "hull") {
    Art.rect(ctx,x-1,y-4,3,9,color);
    Art.rect(ctx,x-4,y-1,9,3,color);
  } else if (kind === "bomb") {
    Art.rect(ctx,x-2,y-2,5,5,color);
    Art.rect(ctx,x+2,y-5,2,3,color);
    Art.rect(ctx,x-3,y-1,7,3,color);
  } else {
    Art.poly(ctx,x,y,[[1,-6],[-4,1],[0,1],[-1,6],[4,-1],[0,-1]],color);
  }
  if (Math.sin(age*12)>0) Art.rect(ctx,x-1,y-12,3,2,"#fff3d5");
}

const lights = {};
for (const [name,color] of Object.entries({cyan:"#20dfff",amber:"#ff8027",rose:"#ff3578"})) {
  const tile = document.createElement("canvas");
  tile.width = tile.height = 64;
  const pen = tile.getContext("2d");
  const fade = pen.createRadialGradient(32,32,0,32,32,32);
  fade.addColorStop(0,color+"e0");
  fade.addColorStop(.38,color+"64");
  fade.addColorStop(1,color+"00");
  pen.fillStyle = fade;
  pen.fillRect(0,0,64,64);
  lights[name] = tile;
}

function glow(x,y,radius,color) {
  ctx.globalCompositeOperation = "lighter";
  ctx.drawImage(lights[color],x-radius,y-radius,2*radius,2*radius);
  ctx.globalCompositeOperation = "source-over";
}

function beamEffect(boss) {
  const {x,timer} = boss.beam;
  const top = Math.round(boss.y+25);
  ctx.strokeStyle = "#ff3d69";
  ctx.lineWidth = 2;
  ctx.beginPath();
  ctx.moveTo(boss.x,boss.y+14);
  ctx.lineTo(x,top);
  ctx.stroke();
  if (timer>.42) {
    const inset = Math.ceil(8+(timer-.42)*12);
    for (const side of [-1,1]) {
      for (let y=top;y<H;y+=12) {
        Art.rect(ctx,x+inset*side,y,1,7,"#ff879e");
      }
    }
    ctx.globalAlpha = .27;
    Art.rect(ctx,x-8,top,16,H,"#ff366b");
    ctx.globalAlpha = 1;
  } else {
    Art.rect(ctx,x-10,top,21,H,"#bb1658");
    Art.rect(ctx,x-8,top,17,H,"#ff445f");
    Art.rect(ctx,x-5,top,11,H,"#ffffcf");
    for (let y=top;y<H;y+=21) glow(x,y,31,"rose");
  }
  glow(x,top,20,"rose");
}

function drawEffects() {
  for (const ring of game.rings) {
    const fraction = ring.age/ring.length;
    const radius = ring.size*Math.pow(fraction,.78);
    const pulse = ring.size>100;
    ctx.globalAlpha = 1-fraction;
    ctx.strokeStyle = ring.color;
    ctx.lineWidth = Math.max(1,(pulse ? 14 : 3)*(1-fraction));
    ctx.beginPath();
    ctx.arc(ring.x,ring.y,radius,0,2*Math.PI);
    ctx.stroke();
    if (ring.color==="#ffc475") {
      glow(ring.x,ring.y,ring.size*1.6,"amber");
      const size = (1-fraction)*ring.size;
      Art.rect(ctx,ring.x-size,ring.y-1,Math.ceil(size*2),2,"#ffffb0");
      Art.rect(ctx,ring.x-1,ring.y-size/2,2,Math.ceil(size),"#ffed98");
    }
  }
  for (const particle of game.particles) {
    ctx.globalAlpha = Math.min(1,particle.age/particle.length*1.65);
    const size = Math.max(1,Math.round(particle.size*ctx.globalAlpha));
    if (size>4) ctx.globalAlpha *= .5;
    Art.rect(ctx,particle.x,particle.y,size,size,particle.color);
  }
  ctx.font = "bold 9px monospace";
  ctx.textAlign = "center";
  for (const item of game.labels) {
    ctx.globalAlpha = Math.min(1,item.life*3);
    const y = Math.round(item.y+item.life*32-32);
    const x = Math.round(item.x);
    ctx.strokeStyle = "#10213a";
    ctx.lineWidth = 2;
    ctx.strokeText(item.text,x,y);
    ctx.fillStyle = item.color;
    ctx.fillText(item.text,x,y);
  }
  ctx.globalAlpha = 1;
}

function draw() {
  const scene = state === "title";
  const movementTime = scene ? sceneTime : game.time;
  Art.landscape(ctx,scroll,movementTime);
  ctx.save();
  if (game.shake > 0 && state !== "paused") {
    const amplitude = Math.min(4,game.shake*13);
    ctx.translate(Math.round(Math.sin(sceneTime*153)*amplitude),Math.round(Math.cos(sceneTime*110)*amplitude));
  }
  if (scene) {
    for (let i=0;i<5;i++) {
      const x = 166+(i-2)*30+Math.cos(sceneTime*1.2)*12;
      const y = 50+Math.abs(i-2)*16+(Math.sin(sceneTime*2+i)*3);
      Art.drawShip(ctx,"scout",x,y,1.55);
    }
    drawPlayer(W/2+Math.sin(sceneTime*1.3)*10,H-48+Math.cos(sceneTime*2)*3,sceneTime);
  }
  for (const item of game.pickups) drawPickup(item);
  for (const enemy of game.enemies) {
    if (enemy.dead) continue;
    Art.drawShip(ctx,enemy.kind,enemy.x,enemy.y,enemy.scale);
    if (enemy.hit>0) glow(enemy.x,enemy.y,enemy.radius*1.5,"amber");
    if (enemy.reload<.33 && enemy.reload>0) glow(enemy.x,enemy.y+7,7,"rose");
  }
  const boss = game.boss;
  if (boss && !game.clearing && boss.hp>0) {
    Art.boss(ctx,boss.x,boss.y,game.time,boss.hit>0);
    if (boss.phase===3) glow(boss.x,boss.y,17+5*Math.sin(sceneTime*14),"amber");
    if (boss.beam) beamEffect(boss);
  }
  for (const shot of game.shots) {
    glow(shot.x,shot.y+4,8,shot.hot ? "amber" : "cyan");
    Art.rect(ctx,shot.x-1,shot.y,3,12,shot.hot ? "#ffad42" : "#3cd8fe");
    Art.rect(ctx,shot.x,shot.y,1,9,"#f5ffff");
  }
  drawEffects();
  for (const ghost of game.trail) {
    ctx.globalAlpha = ghost.life*2.9;
    Art.drawShip(ctx,"player",ghost.x,ghost.y,1.75,game.bank);
    glow(ghost.x,ghost.y,19,"cyan");
  }
  ctx.globalAlpha = 1;
  if (!scene && game.hull>0) {
    const {x,y} = game.ship;
    if (game.hit) {
      glow(x,y,24,"cyan");
      ctx.strokeStyle = "#7efefe";
      ctx.lineWidth = 1;
      ctx.globalAlpha = .65+.28*Math.sin(sceneTime*26);
      ctx.beginPath();
      ctx.arc(x,y,18,0,2*Math.PI);
      ctx.stroke();
    }
    drawPlayer(x,y,sceneTime);
    ctx.globalAlpha = 1;
  }
  // Incoming fire stays legible even over a chain explosion.
  for (const shot of game.hostile) {
    const rose = shot.kind==="rose";
    glow(shot.x,shot.y,10,rose ? "rose" : "amber");
    Art.rect(ctx,shot.x-3,shot.y-2,7,5,"#571334");
    Art.rect(ctx,shot.x-2,shot.y-3,5,7,"#571334");
    Art.rect(ctx,shot.x-2,shot.y-2,5,5,rose ? "#ff397d" : "#ff662e");
    Art.rect(ctx,shot.x-1,shot.y-1,3,3,rose ? "#ffe2fb" : "#ffef84");
  }
  ctx.restore();
  if (game.flash > 0) {
    ctx.globalAlpha = Math.min(.32,game.flash*.8);
    Art.rect(ctx,0,0,W,H,"#d1fff2");
    ctx.globalAlpha = 1;
  }
}

function frame(now) {
  const elapsed = Math.min(.05,(now-(lastFrame || now))/1000);
  lastFrame = now;
  if (state !== "paused") {
    sceneTime += elapsed;
    if (state === "title" || state === "playing") scroll += elapsed*(state === "title" ? 29 : 47);
    accumulator += elapsed;
    while (accumulator >= step) {
      update(step);
      accumulator -= step;
    }
  }
  Sound.tick();
  draw();
  requestAnimationFrame(frame);
}

const gameKeys = new Set([...movement,"Digit1","Digit2","ShiftLeft","ShiftRight","Space","KeyZ","KeyX","KeyM","Escape","KeyP","Enter"]);
window.addEventListener("keydown",event=>{
  if (event.metaKey || event.ctrlKey || event.altKey || !gameKeys.has(event.code)) return;
  if (event.target.closest?.("#modes") && ["Space","Enter"].includes(event.code)) return;
  if (event.target === ui.sound && ["Space","Enter"].includes(event.code)) return;
  event.preventDefault();
  keys.add(event.code);
  if (movement.has(event.code)) pointer.active = false;
  if (event.repeat) return;
  if (event.code === "Digit1" || event.code === "Digit2") {
    selectMode(event.code === "Digit2");
  } else if (event.code === "ShiftLeft" || event.code === "ShiftRight") {
    dash();
  } else if (event.code === "KeyM") {
    Sound.toggle();
    refresh();
  } else if (event.code === "Enter" && state !== "playing") {
    begin();
  } else if (event.code === "Escape" || event.code === "KeyP") {
    if (state === "playing") pause();
    else if (state === "paused") begin();
  } else if (event.code === "KeyX" && state === "playing") pulse();
});
window.addEventListener("keyup",event=>keys.delete(event.code));

window.addEventListener("blur",()=>{
  keys.clear();
  pointer.active = false;
  pointer.firing = false;
  pause();
});
document.addEventListener("visibilitychange",()=>{
  if (document.hidden) pause();
});

const playfield = canvas.parentElement;
canvas.style.touchAction = "none";
function setPointer(event) {
  const area = canvas.getBoundingClientRect();
  const x = (event.clientX-area.left)*W/area.width;
  const y = (event.clientY-area.top)*H/area.height;
  if (event.type === "pointermove" && Math.hypot(x-pointer.x,y-pointer.y)<1.2) return;
  pointer.x = x;
  pointer.y = y;
  pointer.active = true;
}
playfield.addEventListener("pointermove",event=>{
  if (state === "playing") setPointer(event);
});
playfield.addEventListener("contextmenu",event=>event.preventDefault());
playfield.addEventListener("mousedown",event=>{
  // Secondary mouse presses during a primary press do not emit pointerdown.
  if (state==="playing" && event.button===2) {
    event.preventDefault();
    setPointer(event);
    dash();
  }
});
playfield.addEventListener("mouseup",event=>{
  if (event.button===0) pointer.firing = false;
});
playfield.addEventListener("pointerdown",event=>{
  if (state !== "playing" || event.button !== 0) return;
  event.preventDefault();
  Sound.wake();
  setPointer(event);
  pointer.firing = true;
  playfield.setPointerCapture(event.pointerId);
  if (!game.shot && !game.clearing) fire();
});
function stopPointer(event) {
  pointer.firing = false;
  if (event.type === "pointerleave" || event.pointerType === "touch") pointer.active = false;
}
playfield.addEventListener("pointerleave",stopPointer);
window.addEventListener("pointerup",stopPointer);
window.addEventListener("pointercancel",stopPointer);
ui.action.addEventListener("click",begin);
ui.sound.addEventListener("click",()=>{
  Sound.toggle();
  refresh();
  ui.sound.blur();
  if (state !== "playing") ui.action.focus({preventScroll:true});
});

selectMode(false);
requestAnimationFrame(frame);
