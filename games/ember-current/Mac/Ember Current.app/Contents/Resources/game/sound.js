"use strict";

const Sound = (() => {
  let context, master, music, effects;
  let phase = "idle", song = "", cursor = 0, next = 0;
  let muted = false;
  try { muted = localStorage.getItem("ember-muted") === "1"; } catch {}

  const samples = {};
  const lastPlayed = {};
  const tau = 2 * Math.PI;
  const sampleRate = 22050;
  const outputLevel = .57;
  const sine = cycles => Math.sin(tau * cycles);
  const ratio = semitones => 2 ** (semitones / 12);

  // Render a small mono sample bank once. Notes transpose the recorded waveforms
  // with playback speed, including their attack, vibrato and decay.
  function sample(name, root, seconds, waveform) {
    const buffer = context.createBuffer(1, Math.ceil(seconds * sampleRate), sampleRate);
    const pcm = buffer.getChannelData(0);
    const pitch = 440 * ratio(root - 69);
    for (let i = 0; i < pcm.length; i++) {
      const time = i / sampleRate;
      const edge = Math.min(1, i / 28, (pcm.length - i) / 150);
      const value = waveform(time, time * pitch) * edge;
      pcm[i] = Math.round(Math.max(-1, Math.min(1, value)) * 127) / 127;
    }
    samples[name] = {buffer, root};
  }

  function buildBank() {
    let seed = 433491;
    const noise = () => {
      seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
      return seed / 2147483648 - 1;
    };
    const decay = (time, speed) => Math.exp(-time * speed);
    sample("bass", 36, 1.25, (t, p) => {
      const phase = p + .10 * (1 - decay(t, 85));
      const bite = .38 * decay(t, 17) + .12;
      return Math.tanh(1.2 * (sine(phase) + bite * (sine(2*phase) + .6*sine(3*phase) + .4*sine(5*phase)))) * decay(t, 2);
    });
    sample("lead", 69, 2.1, (t, p) => {
      const bend = p - .32 * (1 - decay(t, 85)) + .054 * sine(5.8*t) * Math.min(1, t*5);
      const brass = sine(bend) + .36*sine(bend*2) + .2*sine(bend*3) + .13*sine(bend*5);
      return (.57*brass + .25*sine(p*1.004-.25)) * (.65 + .35*decay(t, 10)) * decay(t, .48);
    });
    sample("bell", 72, 1.25, (t, p) =>
      (.68*sine(p + .18*decay(t, 16)*sine(3*p)) + .22*sine(2.005*p) + .1*sine(4.02*p)) * decay(t, 6));
    sample("pad", 60, 4.8, (t, p) => {
      const swell = Math.min(1, t*7) * (.72 + .21*sine(t*.89));
      return swell * (.38*sine(.996*p) + .36*sine(1.004*p) + .17*sine(2*p) + .09*sine(3*p));
    });
    sample("kick", 36, .48, t =>
      .92*sine(48*t + 3.8*(1-decay(t, 43))) * decay(t, 10) + .16*noise()*decay(t, 145));
    sample("snare", 36, .38, t =>
      .59*sine(174*t + .78*(1-decay(t, 62))) * decay(t, 23) + noise()*(.52*decay(t, 11) + .28*decay(t, 44)));
    let previous = 0;
    sample("hat", 36, .26, t => {
      const current = noise();
      const high = current - previous;
      previous = current;
      return (.42*high + .13*sine(6122*t)*sine(872*t)) * decay(t, 15);
    });
    sample("tom", 36, .46, t =>
      .84*sine(112*t + 1.05*(1-decay(t, 36)))*decay(t, 9) + .13*noise()*decay(t, 42));
    sample("laser", 36, .14, t => {
      const sweep = 151*t + 20*(1-decay(t, 33));
      return (.72*sine(sweep) + .23*sine(sweep*1.97) + .17*noise()) * decay(t, 29);
    });
    let rumble = 0;
    sample("blast", 36, 1.05, t => {
      const grit = noise();
      rumble += (grit - rumble) * (.08 + .36*decay(t, 13));
      const sub = sine(41*t + 3*(1-decay(t, 25)));
      return Math.tanh(2.7*rumble + .5*sub + .38*grit*decay(t, 13)) * decay(t, 4.9);
    });
    let wind = 0;
    sample("rush", 36, .48, t => {
      wind += (noise() - wind) * (.12 + .46*sine(t)**2);
      return (1.1*wind + .33*sine(74*t + 842*t*t)) * Math.min(1,t*14) * decay(t, 6);
    });
  }

  function wake() {
    if (!context) {
      const Audio = window.AudioContext || window.webkitAudioContext;
      if (!Audio) return;
      context = new Audio();
      master = context.createGain();
      music = context.createGain();
      effects = context.createGain();
      master.gain.value = muted ? 0 : outputLevel;
      music.gain.value = .72;
      effects.gain.value = .83;
      music.connect(master);
      effects.connect(master);
      const compressor = context.createDynamicsCompressor();
      compressor.threshold.value = -12;
      compressor.knee.value = 10;
      compressor.ratio.value = 5;
      compressor.attack.value = .003;
      compressor.release.value = .14;
      master.connect(compressor);
      compressor.connect(context.destination);
      buildBank();
    }
    if (context.state !== "running") context.resume().catch(() => {});
  }

  function play(bus, instrument, at, note, volume, pan = 0, length = Infinity) {
    const {buffer, root} = samples[instrument];
    const source = context.createBufferSource();
    source.buffer = buffer;
    const speed = ratio(note - root);
    source.playbackRate.value = speed;
    const gain = context.createGain();
    gain.gain.value = volume;
    const duration = Math.min(length, buffer.duration / speed);
    const release = Math.min(duration * .35, instrument === "pad" ? .25 : .045);
    gain.gain.setValueAtTime(volume, at + duration - release);
    gain.gain.linearRampToValueAtTime(0, at + duration);
    source.connect(gain);
    if (pan) {
      const stereo = context.createStereoPanner();
      stereo.pan.value = pan;
      gain.connect(stereo);
      stereo.connect(bus);
    } else {
      gain.connect(bus);
    }
    source.start(at);
    source.stop(at + duration);
  }

  // One chord per bar. Upper voices are voiced independently of the bass.
  const chords = {
    A: [33, 60, 64, 67, 71],
    F: [29, 60, 64, 65, 69],
    C: [36, 60, 64, 67, 74],
    G: [31, 59, 62, 67, 69],
    D: [38, 60, 62, 65, 69],
    E: [40, 59, 62, 64, 68],
    B: [34, 58, 62, 65, 69]
  };
  const flight = "AFCGAFDEFCGDFADEADFGAFDEAFCGAFDE";
  const boss = "AABFADBE";
  // Each melodic event holds its row, MIDI pitch and length in sixteenths.
  const phrases = [
    [[0,76,3],[3,72,2],[6,69,3],[10,72,2],[12,74,2],[14,76,2]],
    [[0,77,5],[6,76,2],[8,72,3],[12,69,3]],
    [[0,67,2],[3,72,3],[6,76,2],[8,79,5],[14,76,2]],
    [[0,74,4],[5,71,2],[8,67,3],[12,71,2],[14,74,2]],
    [[0,76,5],[6,79,2],[8,81,4],[12,79,2],[14,76,2]],
    [[0,77,3],[4,72,2],[7,69,4],[12,72,3]],
    [[0,74,4],[4,77,2],[6,76,2],[9,74,2],[12,69,3]],
    [[0,71,4],[6,68,2],[8,64,3],[12,68,2],[14,71,2]],
    [[0,69,6],[7,72,2],[10,76,3],[14,77,2]],
    [[0,79,5],[6,76,2],[8,74,2],[11,72,4]],
    [[0,71,3],[4,74,4],[8,79,4],[12,81,3]],
    [[0,77,6],[6,74,4],[12,72,2],[14,69,2]],
    [[0,72,4],[6,69,2],[8,65,6]],
    [[0,64,3],[4,69,2],[6,72,3],[10,76,5]],
    [[0,77,4],[6,76,2],[8,74,5],[14,72,2]],
    [[0,71,5],[6,68,2],[8,71,2],[10,74,2],[12,76,4]]
  ];
  const siege = [
    [[0,69,2],[3,69,2],[6,76,3],[10,72,2],[12,71,2],[14,69,2]],
    [[0,64,5],[6,69,2],[8,72,2],[11,76,2],[14,81,2]],
    [[0,82,4],[6,77,2],[8,74,3],[12,70,2],[14,74,2]],
    [[0,77,6],[8,76,2],[11,72,3]],
    [[0,81,3],[3,79,2],[6,76,4],[12,72,2],[14,76,2]],
    [[0,77,4],[4,74,3],[8,69,6]],
    [[0,70,3],[3,74,2],[6,77,3],[10,74,2],[12,70,4]],
    [[0,68,4],[4,71,2],[6,74,2],[8,76,4],[12,80,4]]
  ];

  function schedule(at, row, interval, combat) {
    const sequence = combat ? boss : flight;
    const bar = Math.floor(row / 16) % sequence.length;
    const beat = row % 16;
    const [root, ...upper] = chords[sequence[bar]];
    const bridge = !combat && bar >= 16 && bar < 24;
    const sparse = bridge && bar < 20;
    const chorus = !combat && bar >= 24;
    const fill = bar % 4 === 3 && beat >= 12;
    const pulse = combat ? [0,2,3,5,6,8,10,11,13,14] : [0,3,6,8,10,12,14];
    if (pulse.includes(beat) && (!sparse || beat%2 === 0)) {
      const octave = [3,10,14].includes(beat) ? 12 : 0;
      play(music,"bass",at,root+octave,octave ? .22 : .29,0,interval*(octave ? .92 : 1.88));
    }
    const kicks = sparse ? [0,10] : combat ? [0,3,6,8,10,14] : [0,6,8,11];
    if (kicks.includes(beat)) play(music,"kick",at,36,.49);
    if (beat === 12 || (beat === 4 && !sparse)) play(music,"snare",at,37,.34,-.09);
    if (fill && beat > 12) {
      play(music,"tom",at,43-(beat-12)*4,.28,(beat-14)*.5);
    } else if (beat%2 === 0 || combat || chorus) {
      const offbeat = beat%4 === 2;
      play(music,"hat",at,offbeat ? 35 : 39,offbeat ? .14 : .075,.32,offbeat ? .14 : .06);
    }
    if (beat === 0) {
      upper.forEach((note,i) => play(music,"pad",at,note,bridge ? .11 : .071,(i%2 ? .56 : -.56),interval*17));
      if (bar%8 === 0) play(music,"hat",at,20,.23,-.35);
    }
    if (beat%2 || bridge || combat) {
      const index = [0,1,2,3,2,1,3,1][(bridge || combat ? beat : beat>>1)%8];
      play(music,"bell",at,upper[index]+12,bridge ? .102 : .069,beat%4<2 ? .52 : -.52,interval*2.5);
    }
    const phrase = combat ? siege[bar] : phrases[bar < 16 ? bar : bar%8];
    const event = phrase.find(([start]) => start === beat);
    if (!event || sparse) return;
    const [,pitch,rows] = event;
    const note = bridge ? pitch-12 : pitch;
    play(music,bridge ? "bell" : "lead",at,note,.213,-.1,rows*interval);
    play(music,"lead",at+interval*3,note,.051,.48,rows*interval*.8);
    if (chorus || combat) play(music,"lead",at+.014,note-12,.093,.22,rows*interval);
  }

  function tick() {
    if (!context || context.state !== "running" || (phase !== "flight" && phase !== "boss")) return;
    const combat = phase === "boss";
    const interval = 15 / (combat ? 148 : 120);
    const now = context.currentTime;
    if (next < now) next = now + .015;
    while (next < now + .115) {
      if (!muted) schedule(next,cursor,interval,combat);
      next += interval;
      cursor++;
    }
  }

  function mode(nextPhase) {
    phase = nextPhase;
    const playing = phase === "flight" || phase === "boss";
    if (phase === "idle" || (playing && song !== phase)) {
      song = phase;
      cursor = 0;
    }
    if (!context) return;
    next = context.currentTime + .025;
    music.gain.setTargetAtTime(playing ? .72 : 0, context.currentTime, .023);
  }

  const calls = {
    power: [72,76,79,84],
    launch: [45,52,57,64,69],
    combo: [76,81],
    warning: [57,57,57],
    phase: [57,58,64,65],
    failed: [69,64,60,59,57,45],
    clear: [57,64,69,72,76,79,81,88]
  };

  function fx(name) {
    if (!context || muted) return;
    const at = context.currentTime + .003;
    // Bombs and spread shots can generate dozens of simultaneous impacts.
    const spacing = name === "burst" ? .048 : .032;
    if (at - lastPlayed[name] < spacing) return;
    lastPlayed[name] = at;
    const pan = Math.random() * .44 - .22;
    const drift = Math.random() * 3 - 1.5;
    if (calls[name]) {
      const slow = ["clear","failed","warning"].includes(name);
      calls[name].forEach((note,i) => {
        const start = at + i * (slow ? .145 : .059);
        play(effects,"bell",start,note,.28,i%2 ? .3 : -.3,.62);
        if (slow) play(effects,"lead",start,note-12,.17,0,.32);
      });
      return;
    }
    switch (name) {
      case "shot":
        play(effects,"laser",at,38+drift,.117,pan);
        break;
      case "impact":
        play(effects,"snare",at,44+drift,.16,pan,.08);
        break;
      case "volley":
        play(effects,"laser",at,21+drift,.14,pan);
        break;
      case "dash":
        play(effects,"rush",at,38,.33,-.29);
        play(effects,"rush",at+.032,41,.27,.29);
        break;
      case "burst":
        play(effects,"blast",at,40+drift,.37,pan);
        play(effects,"snare",at,34+drift,.14,-pan,.15);
        break;
      case "damage":
        play(effects,"blast",at,34,.53);
        play(effects,"laser",at,13,.28);
        break;
      case "bomb":
        play(effects,"rush",at,27,.35);
        play(effects,"blast",at+.04,34,.66,-.2);
        play(effects,"blast",at+.14,27,.47,.35);
        play(effects,"kick",at+.05,35,.52);
        break;
    }
  }

  function toggle() {
    wake();
    muted = !muted;
    try { localStorage.setItem("ember-muted", muted ? "1" : "0"); } catch {}
    if (context) master.gain.setTargetAtTime(muted ? 0 : outputLevel,context.currentTime,.014);
    return muted;
  }

  return {wake, mode, tick, fx, toggle, get muted(){return muted;}};
})();
