/* Reef: each session is a fish, each flight a small one, each machine a coral. The swimming is
   sea.c, compiled to WebAssembly; the drawing is here. */
import wasm from './sea.wasm';
let sea = null, floats = null, cv, g, box, labels, run, sees, W = 0, H = 0, back = null;
const own = new Map(), free = [], bubbles = [], jellies = new Map(), bottles = new Map();
let data = null, seen = null, corals = [], told = false;
const slot = key => { if (!own.has(key)) own.set(key, {i: free.pop()}); return own.get(key); };
const at = i => { const o = i * 10; return {x: floats[o], y: floats[o + 1], vx: floats[o + 2], vy: floats[o + 3], beat: floats[o + 4], size: floats[o + 5]}; };

const KINDS = [       // length to height, tail, fins, pattern
  {h: .62, tail: 'fork', fin: .55, marks: 'bands'}, {h: .42, tail: 'moon', fin: .25, marks: 'line'}, {h: .8, tail: 'fan', fin: .85, marks: 'bands'},
  {h: .52, tail: 'fan', fin: .4, marks: 'spots'}, {h: .36, tail: 'fork', fin: .3, marks: 'belly'}, {h: .68, tail: 'moon', fin: .6, marks: 'mask'}];
const COATS = [['#ff8a2b', '#fff3df', '#2a1712'], ['#2f7df0', '#ffd83d', '#0b1d49'], ['#ffd23f', '#fff6cf', '#2b2b2b'], ['#e8475f', '#ffd9c9', '#4a0f1f'], ['#35c0a5', '#e9fff4', '#0b3b38'],
  ['#8b63e8', '#ffc861', '#24124e'], ['#f3efe4', '#e6643c', '#22262c'], ['#5fd0ee', '#ffffff', '#0f3b52'], ['#ff6fa3', '#ffe9b0', '#5b1137'], ['#9bcf3f', '#f7ffd6', '#22400f']];

// A sleeping fish takes on the colour of the water.
const asleep = hex => { const n = parseInt(hex.slice(1), 16), w = [18, 78, 118]; return `rgb(${[n >> 16, n >> 8 & 255, n & 255].map((v, i) => Math.round(v * .34 + w[i] * .66)).join(',')})`; };
function fish(f, look, awake, t) {
  const L = f.size, dir = f.vx < 0 ? -1 : 1, h = L * look.k.h, wag = Math.sin(f.beat * 2) * (awake ? 1 : .35), [a, b, c] = awake ? look.coat : look.dim;
  g.save(); g.translate(f.x, f.y); g.scale(dir, 1); g.rotate(Math.max(-.4, Math.min(.4, Math.atan2(f.vy, Math.abs(f.vx) + 8))));
  const tx = -L * .46, sw = wag * L * .06;
  g.fillStyle = b;                                              // tail
  g.beginPath(); g.moveTo(tx + L * .06, 0);
  if (look.k.tail === 'fork') { g.quadraticCurveTo(tx - L * .1, -h * .1, tx - L * .27, -h * .52 + sw); g.quadraticCurveTo(tx - L * .13, sw, tx - L * .27, h * .52 + sw); }
  else if (look.k.tail === 'moon') { g.quadraticCurveTo(tx - L * .16, -h * .2, tx - L * .2, -h * .62 + sw); g.quadraticCurveTo(tx - L * .07, sw, tx - L * .2, h * .62 + sw); }
  else { g.bezierCurveTo(tx - L * .1, -h * .55, tx - L * .3, -h * .42 + sw, tx - L * .28, sw); g.bezierCurveTo(tx - L * .3, h * .42 + sw, tx - L * .1, h * .55, tx + L * .06, 0); }
  g.fill();
  g.fillStyle = a; g.globalAlpha *= .9;                          // fins above and below
  const up = look.k.fin * h;
  g.beginPath(); g.moveTo(L * .2, -h * .42); g.quadraticCurveTo(-L * .06, -h * .42 - up, -L * .34, -h * .3 - up * .3 + sw * .4); g.lineTo(-L * .3, -h * .16); g.fill();
  g.beginPath(); g.moveTo(L * .02, h * .43); g.quadraticCurveTo(-L * .16, h * .42 + up * .7, -L * .33, h * .26 + up * .3 + sw * .4); g.lineTo(-L * .28, h * .14); g.fill();
  g.globalAlpha = 1;
  const body = new Path2D(); body.moveTo(L * .5, h * .04);
  body.bezierCurveTo(L * .36, -h * .5, -L * .1, -h * .62, tx, -h * .09 + sw * .3); body.lineTo(tx, h * .09 + sw * .3); body.bezierCurveTo(-L * .1, h * .62, L * .36, h * .5, L * .5, h * .04);
  const shade = g.createLinearGradient(0, -h * .5, 0, h * .5); shade.addColorStop(0, a); shade.addColorStop(.62, a); shade.addColorStop(1, b); g.fillStyle = shade; g.fill(body);
  g.save(); g.clip(body);
  g.fillStyle = b;
  if (look.k.marks === 'bands') for (const x of [.17, -.12, -.36]) { g.fillStyle = c; g.beginPath(); g.ellipse(L * x, 0, L * .062, h * .7, .1, 0, 7); g.fill(); g.fillStyle = b; g.beginPath(); g.ellipse(L * x, 0, L * .04, h * .7, .1, 0, 7); g.fill(); }
  if (look.k.marks === 'line') { g.fillStyle = c; g.fillRect(-L * .5, -h * .1, L * .84, h * .13); g.fillStyle = b; g.fillRect(-L * .5, h * .03, L * .84, h * .07); }
  if (look.k.marks === 'spots') { g.fillStyle = c; for (let i = 0; i < 13; i++) { g.beginPath(); g.arc(L * (.24 - .72 * hash(i, 3)), h * (hash(i, 4) - .55) * .8, L * (.016 + .02 * hash(i, 5)), 0, 7); g.fill(); } }
  if (look.k.marks === 'mask') { g.fillStyle = c; g.beginPath(); g.ellipse(L * .5, 0, L * .2, h, 0, 0, 7); g.fill(); g.fillStyle = b; g.beginPath(); g.ellipse(-L * .5, 0, L * .2, h, 0, 0, 7); g.fill(); }
  g.fillStyle = 'rgba(255,255,255,.2)'; g.beginPath(); g.ellipse(L * .02, -h * .33, L * .36, h * .13, -.05, 0, 7); g.fill();
  g.restore();
  g.fillStyle = b; g.globalAlpha *= .85; g.beginPath(); g.moveTo(L * .12, h * .08); g.quadraticCurveTo(-L * .02, h * (.2 + .13 * wag), -L * .1, h * (.34 + .16 * wag)); g.quadraticCurveTo(L * .02, h * .34, L * .12, h * .08); g.fill();
  g.globalAlpha = 1;
  const ex = L * .31, ey = -h * .1, er = Math.max(2.2, L * .052);
  if (awake) { g.fillStyle = '#fff'; g.beginPath(); g.arc(ex, ey, er, 0, 7); g.fill(); g.fillStyle = '#101418'; g.beginPath(); g.arc(ex + er * .22, ey, er * .6, 0, 7); g.fill(); g.fillStyle = '#fff'; g.beginPath(); g.arc(ex + er * .42, ey - er * .26, er * .2, 0, 7); g.fill(); }
  else { g.strokeStyle = '#101418'; g.lineWidth = Math.max(1.3, L * .016); g.beginPath(); g.arc(ex, ey - er * .3, er, .4, 2.74); g.stroke(); }
  g.strokeStyle = c; g.lineWidth = Math.max(1, L * .012); g.beginPath(); g.arc(L * .455, h * .07, L * .035, .5, 2.3); g.stroke();
  g.restore();
}
function sprat(f, original) {
  const dir = f.vx < 0 ? -1 : 1, L = f.size, w = Math.sin(f.beat * 3) * L * .12;
  g.save(); g.translate(f.x, f.y); g.scale(dir, 1); g.rotate(Math.max(-.6, Math.min(.6, Math.atan2(f.vy, Math.abs(f.vx) + 8))));
  g.fillStyle = original ? '#ffb163' : '#8df0ff'; g.beginPath(); g.moveTo(L * .5, 0); g.quadraticCurveTo(0, -L * .3, -L * .34, 0); g.quadraticCurveTo(0, L * .3, L * .5, 0); g.moveTo(-L * .26, 0); g.lineTo(-L * .56, -L * .2 + w); g.lineTo(-L * .56, L * .2 + w); g.fill();
  g.fillStyle = '#10222c'; g.beginPath(); g.arc(L * .28, -L * .03, L * .055, 0, 7); g.fill(); g.restore();
}
function jelly(j, t) {
  const r = j.r, p = Math.sin(t * 1.5 + j.a) * .12, x = j.x, y = j.y;
  const halo = g.createRadialGradient(x, y, r * .3, x, y, r * 2.8); halo.addColorStop(0, 'rgba(255,72,58,.42)'); halo.addColorStop(1, 'rgba(255,72,58,0)'); g.fillStyle = halo; g.fillRect(x - r * 3, y - r * 3, r * 6, r * 6);
  g.lineCap = 'round';
  for (let i = 0; i < 9; i++) { const q = (i - 4) / 4; g.strokeStyle = `rgba(255,${130 + i % 2 * 60},110,${i % 2 ? .75 : .45})`; g.lineWidth = i % 2 ? 3.2 : 1.3; g.beginPath(); g.moveTo(x + q * r * .74, y + r * .1); for (let k = 1; k < 8; k++) g.lineTo(x + q * r * (.74 - k * .035) + Math.sin(t * 2 + k * .8 + i) * k * 1.7, y + r * .1 + k * r * (i % 2 ? .22 : .33)); g.stroke(); }
  const b = g.createLinearGradient(0, y - r, 0, y + r * .3); b.addColorStop(0, '#ffd0c0'); b.addColorStop(.45, '#ff5c4a'); b.addColorStop(1, '#c21f2c'); g.fillStyle = b;
  g.beginPath(); g.moveTo(x - r * (1 + p), y + r * .12); g.bezierCurveTo(x - r * 1.05, y - r * (1.25 - p), x + r * 1.05, y - r * (1.25 - p), x + r * (1 + p), y + r * .12); for (let i = 0; i < 6; i++) { const a = x + r * (1 + p) * (1 - (i + 1) / 3), m = x + r * (1 + p) * (1 - (i + .5) / 3); g.quadraticCurveTo(m, y + r * .36, a, y + r * .12); } g.fill();
  g.fillStyle = 'rgba(255,255,255,.45)'; g.beginPath(); g.ellipse(x - r * .35, y - r * .5, r * .2, r * .1, -.6, 0, 7); g.fill();
}
function bottle(b, t) {
  g.save(); g.translate(b.x, b.y + Math.sin(t * 1.1 + b.a) * 5); g.rotate(-.42 + Math.sin(t * .9 + b.a) * .1);
  g.fillStyle = 'rgba(190,255,215,.35)'; g.strokeStyle = '#d9ffe7'; g.lineWidth = 2; g.beginPath(); g.roundRect(-34, -13, 50, 26, 9); g.fill(); g.stroke(); g.beginPath(); g.roundRect(15, -6, 17, 12, 3); g.fill(); g.stroke();
  g.fillStyle = '#b98146'; g.fillRect(31, -5, 9, 10); g.fillStyle = '#fff1c4'; g.beginPath(); g.roundRect(-27, -8, 36, 16, 3); g.fill(); g.strokeStyle = '#a7854a'; g.lineWidth = 1.2; for (const y of [-3, 1, 5]) { g.beginPath(); g.moveTo(-22, y); g.lineTo(3, y); g.stroke(); } g.restore();
}
// Water, light and rock are painted once a size.
function backdrop() {
  back = document.createElement('canvas'); back.width = cv.width; back.height = cv.height; const b = back.getContext('2d'); b.scale(cv.width / W, cv.height / H);
  const w = b.createLinearGradient(0, 0, 0, H); [[0, '#7fe0e6'], [.1, '#2fb5cf'], [.38, '#0f7fae'], [.72, '#0a4b7c'], [1, '#08305a']].forEach(([o, c]) => w.addColorStop(o, c)); b.fillStyle = w; b.fillRect(0, 0, W, H);
  for (const [k, y, c] of [[1, .8, '#0c4a78'], [2, .87, '#0a3d66']]) { b.fillStyle = c; b.beginPath(); b.moveTo(0, H); for (let x = 0; x <= W; x += 8) b.lineTo(x, H * y - 34 * Math.sin(x * .006 * k + k * 2) - 24 * Math.sin(x * .017 + k) - 12 * hash(Math.floor(x / 40), k)); b.lineTo(W, H); b.fill(); }
  const s = b.createLinearGradient(0, H * .88, 0, H); s.addColorStop(0, '#d9c08c'); s.addColorStop(1, '#8b7753'); b.fillStyle = s; b.beginPath(); b.moveTo(0, H); for (let x = 0; x <= W; x += 6) b.lineTo(x, sand(x)); b.lineTo(W, H); b.fill();
  for (let i = 0; i < W * .8; i++) { b.fillStyle = `rgba(${i % 2 ? '255,240,200' : '70,50,30'},${.08 + .22 * hash(i, 5)})`; const x = hash(i, 1) * W; b.fillRect(x, sand(x) + 4 + hash(i, 2) * H * .1, 1.6, 1.3); }
}
const sand = x => H * .915 + 7 * Math.sin(x * .011) + 4 * Math.sin(x * .027 + 2);
function rays(t) {
  g.save(); g.globalCompositeOperation = 'screen';
  for (let i = 0; i < 7; i++) { const x = W * (i + .5) / 7 + Math.sin(t * .12 + i * 2) * 60, w = 40 + 50 * hash(i, 3), a = .05 + .05 * Math.sin(t * .4 + i * 1.7), l = g.createLinearGradient(0, 0, 0, H * .8); l.addColorStop(0, `rgba(220,255,250,${a * 1.7})`); l.addColorStop(1, 'rgba(220,255,250,0)'); g.fillStyle = l; g.beginPath(); g.moveTo(x - w * .4, 0); g.lineTo(x + w * .4, 0); g.lineTo(x + w * 1.5 - 170, H * .8); g.lineTo(x - w * 1.5 - 170, H * .8); g.fill(); }
  g.restore();
}
function kelp(x, tall, t, k) {
  const y = sand(x) + 5; g.strokeStyle = k % 2 ? '#1f7a53' : '#2f9a5e'; g.fillStyle = k % 3 ? '#3aa765' : '#6fbf4f'; g.lineWidth = 4; g.lineCap = 'round'; g.beginPath(); g.moveTo(x, y); let px = x;
  const n = Math.ceil(tall / 22), pts = []; for (let i = 1; i <= n; i++) { px = x + Math.sin(t * .7 + i * .33 + k) * i * 2.5; pts.push([px, y - i * 22]); g.lineTo(px, y - i * 22); } g.stroke();
  pts.forEach(([a, b], i) => { const d = i % 2 ? 1 : -1; g.beginPath(); g.moveTo(a, b); g.quadraticCurveTo(a + d * 15, b - 15, a + d * 25, b - 5 + Math.sin(t + i) * 3); g.quadraticCurveTo(a + d * 14, b + 3, a, b); g.fill(); });
}
// A machine: one branch a seat, its tip alight when something flies there.
function coral(c, t) {
  const {x, m} = c, y = sand(x) + 7, n = Math.max(1, m.seats, m.flying), hue = m.lost ? '#d9d6cf' : c.colour;
  g.lineCap = 'round';
  for (let i = 0; i < n; i++) {
    const a = -Math.PI / 2 + (n > 1 ? (i / (n - 1) - .5) * 2.15 : 0), l = (46 + 26 * hash(m.name + i, 2)) * c.k, sway = Math.sin(t * .8 + i) * 1.5, ex = x + Math.cos(a) * l + sway, ey = y + Math.sin(a) * l;
    g.strokeStyle = hue; g.lineWidth = 8 * c.k; g.beginPath(); g.moveTo(x, y); g.quadraticCurveTo(x + Math.cos(a) * l * .25, y - l * .5, ex, ey); g.stroke();
    if (m.seats && i < m.flying && !m.lost) { const r = 15 * c.k, q = g.createRadialGradient(ex, ey, 1, ex, ey, r); q.addColorStop(0, 'rgba(255,252,200,.95)'); q.addColorStop(.3, 'rgba(255,240,140,.6)'); q.addColorStop(1, 'rgba(255,240,140,0)'); g.fillStyle = q; g.fillRect(ex - r, ey - r, r * 2, r * 2); g.fillStyle = '#fffbe0'; g.beginPath(); g.arc(ex, ey, 4 * c.k, 0, 7); g.fill(); }
    else { g.fillStyle = '#0b2e4d88'; g.beginPath(); g.arc(ex, ey, 2.6 * c.k, 0, 7); g.fill(); }
  }
}
function start(root) {
  box = root; root.innerHTML = '<canvas aria-hidden="true"></canvas><div class="labels"></div><div class="say"></div><p class="key">Big fish are sessions, small ones are flights: <i class="o"></i>on the original server, <i class="u"></i>on ours. Corals are machines, with a light for each seat in use. A jellyfish is trouble; a bottle is a question for you. Who rests lies near the sand.</p>';
  cv = root.querySelector('canvas'); g = cv.getContext('2d'); labels = root.querySelector('.labels');
  sea = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports; floats = new Float32Array(sea.memory.buffer, sea.shoal(), sea.most() * 10);
  free.length = 0; for (let i = sea.most() - 1; i >= 0; i--) free.push(i);
  sees = new ResizeObserver(fit); sees.observe(root); fit(); run = loop(paint);
}
function fit() {
  if (!box.clientWidth) return; W = box.clientWidth; H = box.clientHeight; const k = Math.min(devicePixelRatio, 1.6); cv.width = W * k; cv.height = H * k; g.setTransform(k, 0, 0, k, 0, 0); const s = box.querySelector('.say').getBoundingClientRect(), b = box.getBoundingClientRect(); sea.sea(W, H, W < 700 ? W * 2 : s.right - b.left + 10, s.height ? s.bottom - b.top + 14 : H * .32); backdrop(); if (data) grow(data); run?.once();
}
function grow(d) {
  const ms = d.machines.filter(m => m.seats || m.lost), k = W < 700 ? .62 : 1;
  corals = ms.map((m, i) => ({m, x: W * (i + .5) / ms.length, k, colour: ['#e8607a', '#f0a04b', '#b07be0', '#e6d06a', '#5cc7b0', '#ee7f5b', '#d774b8', '#8fc7f0'][i % 8]}));
}
function tell(d) {
  data = d; const most = Math.max(1, ...d.sessions.map(s => s.recent)), k = Math.max(.52, Math.min(1.15, W / 1250));
  const alive = new Set();
  d.sessions.forEach((s, i) => {
    const o = slot(s.key), awake = s.state === 'working' || s.state === 'waiting'; alive.add(s.key); if (o.i === undefined) return;
    o.s = s; o.awake = awake; o.look ||= {k: KINDS[Math.floor(hash(s.name, 31) * KINDS.length)], coat: COATS[Math.floor(hash(s.name, 32) * COATS.length)]}; o.look.dim ||= o.look.coat.map(asleep);
    sea.about(o.i, (62 + 62 * Math.sqrt(s.recent / most)) * k, awake ? (W < 700 ? .34 : .2) + (W < 700 ? .34 : .44) * ((i * .618) % 1) : .79 + .03 * (i % 2), awake ? .3 + .7 * s.recent / most : 0, -2);
    o.tag ||= labels.appendChild(node(`<button type="button" class="tag3" ${opens(s.key)}><b>${esc(s.name)}</b><small></small></button>`));
    o.tag.className = 'tag3 ' + s.state; o.tag.lastChild.textContent = s.state === 'stuck' ? 'no answer' : s.state === 'waiting' ? 'waits for you' : s.flying ? `${s.flying} flying` : '';
  });
  d.fly.slice(0, 150).forEach(f => { const o = slot('fl:' + f.key), lead = d.sessions.find(s => s.name === f.who); alive.add('fl:' + f.key); if (o.i === undefined) return; o.f = f; sea.about(o.i, 17 * Math.max(.8, k), .26 + .34 * hash(f.who, 6), .6, lead ? own.get(lead.key).i ?? -1 : -1); });
  for (const [key, o] of own) if (!alive.has(key)) { if (o.i !== undefined) { sea.gone(o.i); free.push(o.i); } o.tag?.remove(); own.delete(key); }
  const slow = d.broken.filter(a => a.key.startsWith('stuck:')), bad = [...d.broken.filter(a => slow.length < 2 || !slow.includes(a)), ...(slow.length > 1 ? [{key: 'slow', sheet: 'need', title: `${slow.length} flights run far too long`}] : [])].slice(0, 5);
  const put = (map, list, make) => { list.forEach((a, i) => { let o = map.get(a.key); if (!o) map.set(a.key, o = {a: hash(a.key) * 6, tag: labels.appendChild(node(`<button type="button" class="tag3 trouble" ${opens(a.sheet)}><b>${esc(a.title)}</b></button>`))}); make(o, i, a); }); const on = new Set(list.map(a => a.key)); for (const [k2, o] of map) if (!on.has(k2)) { o.tag.remove(); map.delete(k2); } };
  put(jellies, bad, (o, i) => { o.hx = W * (W < 700 ? .5 + .26 * (i % 2 ? 1 : -1) : .7 - .19 * i); o.hy = H * ((W < 700 ? .34 : .2) + .13 * (i % 2)); o.r = 46 * k; });
  put(bottles, d.you.slice(0, 3), (o, i) => { o.x = W * (.5 + .22 * i); o.y = H * .085; o.tag.classList.add('you'); });
  grow(d);
  // A flight that has just come home sends up bubbles.
  const keys = new Set(d.recent.map(r => r.key)); if (seen) for (const r of d.recent) if (!seen.has(r.key)) { const c = corals[Math.floor(hash(r.key) * corals.length)]; if (c) for (let i = 0; i < 16; i++) bubbles.push({x: c.x + 30 * (Math.random() - .5), y: sand(c.x) - 30 - 60 * Math.random(), r: 2 + 6 * Math.random(), a: Math.random() * 6}); } seen = keys;
  box.querySelector('.say').innerHTML = `<h2>${esc(gist(d))}</h2><p><button type="button" ${opens('sess')}>${d.working} of ${d.sessions.length} sessions swim</button><button type="button" ${opens('air')}>${d.fly.length} flights out, ${d.waiting.length} waiting</button><button type="button" ${opens('prog')}>${d.closed ?? '–'} of ${d.checks ?? '–'} checks closed</button>${d.battle ? `<button type="button" ${opens('battle')}>${esc(battleWord(d.battle))}</button>` : ''}<button type="button" ${opens('cap')}>the corals</button></p>`;
  if (!told) { told = true; fit(); for (let i = 0; i < 240; i++) sea.step(i / 30, 1 / 30); }   // they have found their places before anybody looks
  run?.once();
}
const tagAt = (tag, x, y) => { const e = tag.classList.contains("trouble") ? Math.min(W / 2, 112) : 50; tag.style.transform = `translate(${Math.max(e, Math.min(W - e, x)).toFixed(1)}px, ${y.toFixed(1)}px) translate(-50%, 0)`; };
function paint(t, dt) {
  if (!data || !back) return;
  sea.step(t, dt); g.drawImage(back, 0, 0, W, H); rays(t);
  const n = Math.round(W / 105); for (let i = 0; i < n; i++) kelp(W * (i + .5) / n + 40 * (hash(i, 2) - .5), (H * .14 + H * .3 * hash(i, 1) ** 2), t, i);
  corals.forEach(c => coral(c, t));
  const list = [...own.values()].filter(o => o.i !== undefined).map(o => ({o, f: at(o.i)}));
  list.filter(x => x.o.f).forEach(x => sprat(x.f, x.o.f.original));
  list.filter(x => x.o.s).sort((a, b) => a.f.size - b.f.size).forEach(({o, f}) => { fish(f, o.look, o.awake, t); tagAt(o.tag, f.x, f.y + f.size * o.look.k.h * .5 + 7); });
  if (Math.random() < dt * 2) bubbles.push({x: Math.random() * W, y: H * .9, r: 1.5 + 2.5 * Math.random(), a: Math.random() * 6});
  g.lineWidth = 1.2; for (let i = bubbles.length - 1; i >= 0; i--) { const b = bubbles[i]; b.y -= dt * (34 + b.r * 9); b.x += Math.sin(t * 2 + b.a) * .5; if (b.y < 8) { bubbles.splice(i, 1); continue; } g.strokeStyle = 'rgba(230,255,255,.75)'; g.beginPath(); g.arc(b.x, b.y, b.r, 0, 7); g.stroke(); g.fillStyle = 'rgba(255,255,255,.7)'; g.beginPath(); g.arc(b.x - b.r * .35, b.y - b.r * .35, b.r * .22, 0, 7); g.fill(); }
  for (const j of jellies.values()) { j.x = j.hx + Math.sin(t * .21 + j.a) * 34; j.y = j.hy + Math.sin(t * .5 + j.a) * 13; jelly(j, t); tagAt(j.tag, j.x, j.y + j.r * 2.1); }
  for (const b of bottles.values()) { bottle(b, t); tagAt(b.tag, b.x, b.y + 24); }
}
Design.add('reef', {
  mount(root) { try { start(root); } catch (e) { sea = null; root.innerHTML = '<p class="quiet">This browser cannot run the reef. Please pick another design.</p>'; console.warn(e.message); } },
  update(d) { if (sea) tell(d); },
  stop() { run?.stop(); sees?.disconnect(); own.clear(); jellies.clear(); bottles.clear(); bubbles.length = 0; told = false; sea = seen = data = back = run = null; },
});
