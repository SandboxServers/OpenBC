'use strict';
/* Battles: one flight out of the telemetry, flown again. Where the ships were, who hit whom,
   and what the server and the network did meanwhile; live while the flight still sends.
   Positions are what the server had, a fifth of a second apart, and drawn straight between. */
const FACE = ['front', 'rear', 'top', 'bottom', 'left', 'right'];
const HUE = ['#338ced', '#e76624', '#00a888', '#d28e05', '#e24d8b', '#0aac23', '#9887ef', '#eb6263'];
const B = {run: null, d: null, t: 0, play: true, speed: 1, follow: null, yaw: -.7, pitch: .62, zoom: 1, live: false, asked: 0, error: '', centre: [0, 0, 0], far: 60, on: false, seek: false};
const PART = ['timers', 'ships', 'world', 'torpedoes', 'sending updates', 'respawn', 'sending the rest', 'telemetry'];
const runOf = () => { try { return decodeURIComponent(location.hash.split('/').slice(1).join('/')); } catch { return ''; } };
const big = n => n == null ? '–' : n >= 1e6 ? (n / 1e6).toFixed(1) + ' M' : n >= 1e4 ? Math.round(n / 1e3) + ' k' : Math.round(n).toLocaleString();
const mmss = t => { const s = Math.floor(Math.max(0, t)), two = n => String(n).padStart(2, '0'); return s < 3600 ? `${Math.floor(s / 60)}:${two(s % 60)}` : `${Math.floor(s / 3600)}:${two(Math.floor(s / 60) % 60)}:${two(s % 60)}`; };
const whoOf = s => B.d.players?.find(p => p.key === (s.player ?? s.key))?.who || '';
const classWord = c => B.d.modded ? c : ship(c);            // a mod's ship is never called by a stock ship's name
const shipName = s => whoOf(s) ? `${whoOf(s)}${s.class ? `, ${classWord(s.class)}` : ''}` : (s.name || s.class || 'ship ' + s.key) + (s.slot != null ? ' ' + s.slot : s.name && s.class ? `, ${s.class}` : '');
const byKey = k => B.d.ships.find(s => s.key === k);
const playerOf = k => B.d.players.find(p => p.key === (byKey(k)?.player ?? k));
const nameOf = k => { const p = playerOf(k); return p?.who ? p.who + (p.classes.length === 1 ? ` (${classWord(p.classes[0])})` : '') : p ? (p.name || p.classes.join('/') || 'ship ' + p.key) + (p.slot != null ? ' ' + p.slot : '') : 'nobody'; };
// A player keeps the mark from ship to ship. Eight colours can be told apart; the seats from nine on have them again, hollow.
const seatOf = k => { const p = playerOf(k); return p?.slot > 0 ? p.slot - 1 : Math.max(0, B.d.players.indexOf(p)); };
const hueOf = k => HUE[seatOf(k) % 8], hollow = k => seatOf(k) % 16 > 7;
const swatch = k => `<i style="${hollow(k) ? `background:none;box-shadow:inset 0 0 0 2.5px ${hueOf(k)}` : `background:${hueOf(k)}`}"></i>`;
const modWord = m => m === 'unnamed' ? 'an unnamed mod' : m;
const runWord = r => `${r.scene || r.run}${r.modded ? ` (modded: ${modWord(r.modded)})` : ''}`;
const serverWord = s => s === 'ours' ? 'our server' : 'the original';
const TRACK_FILE = 'from the server’s track file, without its messages';
const battleRuns = () => S.battles?.runs || [];
const latest = () => battleRuns().find(r => r.live) || battleRuns().find(r => r.hits) || battleRuns()[0];

/* ---------- the front page: what the flights tell right now ---------- */
function pulsePanel(full) {
  const b = S.battles;
  if (!b) return S.sources.battles ? panel('p-pulse', 'Out of the flights', 'battles', '<p class="quiet">Not read yet.</p>') : '';
  const at = Math.floor(now() / 60) * 60, by = new Map(b.minutes), hour = Array.from({length: 60}, (_, i) => by.get(at - (59 - i) * 60) || 0), sum = hour.reduce((a, x) => a + x, 0);
  const live = b.runs.filter(r => r.live), day = Object.values(b.day).reduce((n, e) => { for (const k in e) n[k] = (n[k] || 0) + e[k]; return n; }, {}), l = latest();
  return panel('p-pulse', 'Out of the flights', 'battles', `<div class="sum"><div class="stat"><b class="num">${live.length}</b><span>sending now</span></div><div class="stat"><b class="num">${big(day.hit)}</b><span>hits in a day</span></div>
    <div class="stat"><b class="num">${big(b.lost_day)}</b><span>ships lost</span></div><div class="stat grow">${spark(hour, 'g', `${sum} rows of telemetry in the last hour`)}<span>${sum ? `${big(sum)} rows in the last hour, minute by minute` : `nothing in the last hour${b.runs[0] ? `, last ${dur(now() - b.runs[0].last)} ago` : ''}`}</span></div></div>
    ${l ? `<p><a href="#battle/${encodeURIComponent(l.run)}">${l.live ? '● Watch' : 'Replay'} ${esc(runWord(l))}</a> <span class="dim">on ${serverWord(l.server)}${l.hits != null ? `, ${plural(l.hits, 'hit')}, ${plural(l.lost, 'ship')} lost` : ''}</span></p>` : ''}${full && b.report ? `<h3>What stood out in ${b.report.part ? "the first minutes of " : ""}the last battle</h3><ul class="bfind">${b.report.findings.map(([t, from]) => `<li>${esc(t)} <span class="faint">${esc(from)}</span></li>`).join('')}</ul>` : ''}`);
}

/* ---------- the page ---------- */
function battleView() {
  const runs = battleRuns();
  if (!S.battles) return panel('', 'Battles', 'battles', `<p class="quiet">${S.sources.battles ? 'Not read yet.' : 'No telemetry store is set up.'}</p>`);
  if (!runs.length) return panel('', 'Battles', 'battles', '<p class="quiet">No flight has told of its ships yet.</p>');
  // The shell stays the same while a flight is open; what is in it is kept up by battleMount.
  return `<div class="battle" id="battle"><section class="stagebox"><div class="stagetop"><label>Flight <select id="bpick"></select></label><label hidden>Part <select id="bpart"></select></label><label hidden>Seen by <select id="bby"></select></label><span id="bwhat"></span></div>
      <div id="stage"><canvas aria-label="The battle from above and behind. Drag to turn it, scroll to come closer, click a ship to follow it."></canvas><div id="btags"></div><p id="bsay" role="status"></p></div>
      <div class="play"><button type="button" id="bplay"></button><button type="button" id="bprev" aria-label="Previous event">‹ event</button><button type="button" id="bnext" aria-label="Next event">event ›</button><span id="bclock" class="num"></span><div class="line"><canvas></canvas><input type="range" id="bseek" min="0" max="1000" step="1" aria-label="Time in the flight"></div>
        <label class="spd">Speed <select id="bspeed"><option value="1">1×</option><option value="4">4×</option><option value="16">16×</option></select></label><button type="button" id="blive" hidden>go live</button></div>
      <div id="bstory"></div><details class="fold" data-k="b:read"><summary><span>How do I read this?</span></summary><div class="body"><p>Each arrow is a ship and points where it flies. The ring round it is its shields: a bright side is strong, a thin one is weak. A round dot is a ship whose heading is not on record; its shields are in the list. A line from ship to ship is a beam, a dot is a torpedo or a pulse. The bar under a name is the hull.</p><p>Drag to turn the view, scroll or use + and − to come closer. Space plays and pauses, the arrow keys go five seconds. The buttons and the lists do the same without a mouse.</p></div></details></section>
    <div id="bships"></div><div id="bseen"></div><div id="bmore"></div></div>`;
}
let bframe = 0, blast = 0;
function battleMount() {
  const box = $('#battle'); if (!box) return;
  const runs = battleRuns(), want = runOf() || latest()?.run;
  const pick = $('#bpick'), opts = runs.map(r => `<option value="${esc(r.run)}">${r.live ? '● ' : ''}${esc(r.run)}${r.scene && !r.run.includes(r.scene) ? ` (${esc(r.scene)})` : ''} · ${r.server === 'ours' ? 'ours' : 'original'}${r.track ? ', track file' : ''}${r.modded ? ` · modded: ${esc(modWord(r.modded))}` : ''} · ${dur(now() - r.started)} ago</option>`).join('');
  const bare = opts.replace(/· [^·]* ago/g, '');
  if (pick.dataset.of !== bare) { pick.innerHTML = opts; pick.dataset.of = bare; pick.value = want; }
  if (!box.dataset.on) { box.dataset.on = 1; battleHands(box); seenHands(box); if (B.d && B.run === want) { battleFill(); seenFill(); } }
  if (B.run !== want || B.as !== me.signed_in) battleLoad(want);         // names need a sign-in: asked anew after one
  else if (!B.d && B.error && Date.now() > B.again) battleLoad(want);
  seenMount();
  if (!bframe) bframe = requestAnimationFrame(battleLoop);
}
// Whether what is shown grows: a part picked by hand is a replay, also while its flight goes on.
const growing = () => !!B.d?.live && B.d.part == null;
async function battleLoad(run, part = null) {
  const as = me.signed_in;
  Object.assign(B, {run, as, part, whole: 0, d: null, error: '', follow: null, asked: Date.now()});
  $('#bsay').textContent = 'Loading the battle…'; $('#bships').innerHTML = $('#bmore').innerHTML = $('#bseen').innerHTML = $('#btags').innerHTML = $('#bwhat').innerHTML = ''; $('#bships').dataset.was = ''; $('#bstory').innerHTML = $('#bstory').dataset.was = '';
  $('#bpick').value = run;
  try {
    const d = await api('api/battle?run=' + encodeURIComponent(run) + (part == null ? '' : '&part=' + part));
    if (B.run !== run || B.as !== as || B.part !== part) return;
    battleTake(d); B.live = growing(); B.t = B.live ? B.end : B.start; B.play = B.live || !still();
    battleView3(); battleFill(); seenMount();
  } catch (e) { if (B.run === run && B.as === as && $('#bsay')) { B.error = e.message; B.again = Date.now() + 10000; $('#bsay').textContent = 'This battle cannot be shown just now: ' + e.message; } }
}
function battleTake(d) {
  B.d = d; B.shot = new Map();
  d.ships.forEach(s => s.rows.forEach(r => { r[0] *= d.step; }));
  d.shots.forEach(s => B.shot.set(s[1], {from: s[2], path: [[s[0], s[4], s[5], s[6]]], end: null}));
  battlePaths(d); battleEnds();
}
function battlePaths(d) {
  d.flying.forEach(f => { let s = B.shot.get(f[1]); if (!s) B.shot.set(f[1], s = {from: 0, path: [], end: null}); s.path.push([f[0], f[2], f[3], f[4]]); });
  d.landed.forEach(l => { const s = B.shot.get(l[1]); if (s) { s.path.push([l[0], l[3], l[4], l[5]]); s.end = l; } });
  B.shot.forEach(s => s.path.sort((a, b) => a[0] - b[0]));
}
function battleEnds() {
  const all = B.d.ships.filter(s => s.rows.length);
  B.zero = B.d.parts ? 0 : null; B.start = Math.min(...all.map(s => s.rows[0][0])); B.end = Math.max(...all.map(s => s.rows[s.rows.length - 1][0])); B.zero ??= B.start;
}
// More of a flight that still sends: added to what is here.
async function battleMoreRows() {
  const run = B.run, as = B.as, other = () => B.run !== run || B.as !== as || B.part != null || !B.d, whole = Date.now() - B.whole > 20000 || !B.whole;
  B.asked = Date.now();
  try {
    if (whole) {
      let d = await api('api/battle?run=' + encodeURIComponent(run)); if (other()) return;
      const stay = B.d.part ?? d.parts - 1;       // a long one that ended stays at its last minutes, not at its first
      if (!d.live && d.parts && d.part !== stay) { d = await api(`api/battle?run=${encodeURIComponent(run)}&part=${stay}`); if (other()) return; }
      B.whole = Date.now(); battleTake(d); if (!d.live) B.live = false; if (B.t < B.start || B.t > B.end) B.t = d.live ? B.end : B.start;
      battleFill(); return;
    }
    const from = Math.max(0, B.end - B.d.step), m = await api(`api/battle?run=${encodeURIComponent(run)}&since=${from.toFixed(1)}`);
    if (other()) return;
    if (!m.live) { B.whole = B.asked = 0; return; }         // over: once more the whole of it, with its sums
    if (m.step !== B.d.step) { B.whole = 0; return; }
    m.ships.forEach(n => {
      let s = byKey(n.key); const full = B.d.full[n.key];
      if (!s || !full) { B.whole = 0; return; }
      const last = s.rows.length ? s.rows[s.rows.length - 1][0] : -1;
      n.rows.forEach(r => { r[0] *= m.step; if (r[0] <= last) return; for (let i = 0; i < 8; i++) r[10 + i] = full[i] && r[10 + i] >= 0 ? Math.min(100, 100 * r[10 + i] / full[i]) : null; s.rows.push(r); });
    });
    for (const k of ['hits', 'marks', 'shots', 'landed']) { const have = new Set(B.d[k].slice(-300).map(String)), more = m[k].filter(r => !have.has(String(r))); B.d[k].push(...more); m[k] = more; }
    m.shots.forEach(s => B.shot.set(s[1], {from: s[2], path: [[s[0], s[4], s[5], s[6]]], end: null}));
    battlePaths(m); battleEnds(); B.d.live = m.live; battleLine();
  } catch { /* the next turn asks again; the age on the page tells how old this is */ }
}

/* ---------- where things are at a moment ---------- */
function at(rows, t) {          // the place in a sorted list, and how far to the next
  let a = 0, b = rows.length - 1;
  if (b < 0 || t < rows[0][0]) return null;
  while (a < b) { const m = (a + b + 1) >> 1; if (rows[m][0] <= t) a = m; else b = m - 1; }
  const r = rows[a], n = rows[a + 1], gap = n ? n[0] - r[0] : 0;
  return {r, n: n || r, f: n && gap < 8 * B.d.step + .5 ? Math.min(1, (t - r[0]) / (gap || 1)) : 0, old: t - r[0]};
}
const mix = (p, i) => p.r[i] + (p.n[i] - p.r[i]) * p.f;
function shipAt(s, t) {
  const p = at(s.rows, t); if (!p || p.old > 2 + 2 * B.d.step) return null;
  const jump = Math.hypot(p.n[1] - p.r[1], p.n[2] - p.r[2], p.n[3] - p.r[3]) > 30 * Math.max(1, B.d.step); if (jump) p.f = 0;       // set to another place, not flown there
  return {x: mix(p, 1), y: mix(p, 2), z: mix(p, 3), f: [mix(p, 4), mix(p, 5), mix(p, 6)], speed: p.r[7], cloak: p.r[8], dying: p.r[9], hull: p.r[10], shields: p.r.slice(11, 17), battery: p.r[17]};
}
const systemsTold = k => !!B.d.systems?.[k]?.length;
function systemsAt(k, t) {
  const now_ = {}; for (const [at_, what] of B.d.systems?.[k] || []) { if (at_ > t) break; Object.assign(now_, what); }
  return now_;
}

/* ---------- the stage ---------- */
function battleView3() {
  const p = B.d.ships.flatMap(s => s.rows.filter((_, i) => i % 9 === 0).map(r => [r[1], r[2], r[3]])); if (!p.length) return;
  const mid = i => { const v = p.map(q => q[i]).sort((a, b) => a - b); return v[v.length >> 1]; }; B.centre = [mid(0), mid(1), mid(2)];
  const away = p.map(q => Math.hypot(q[0] - B.centre[0], q[1] - B.centre[1], q[2] - B.centre[2])).sort((a, b) => a - b); B.far = Math.max(12, away[Math.floor(away.length * .9)]); B.zoom = 1; B.eye = [...B.centre];
}
function battleLoop(ms) {
  bframe = 0;
  const box = $('#battle'); if (!box) return;
  bframe = requestAnimationFrame(battleLoop);
  if (document.hidden || ms - blast < 30) return;
  const dt = Math.min(.1, (ms - blast) / 1000); blast = ms;
  if (!B.d) return;
  if (!B.d.over && B.d.part == null && Date.now() - B.asked > (B.d.live ? 2000 : 15000)) battleMoreRows();       // silent is not over: rows may come again
  const was = B.t;
  if (B.play && !B.seek) {
    if (B.live) { const to = B.end - 1; B.t = Math.abs(to - B.t) > 12 ? to : B.t + dt * Math.max(.2, 1 + (to - B.t) * .15); }
    else { B.t += dt * B.speed; if (B.t >= B.end) { B.t = B.end; B.play = growing(); if (B.play) B.live = true; battleButtons(); } }
  }
  battlePaint(was); battleWords();
}
// The colours of the display, read once and again when it changes.
const look3 = () => B.look ||= (css => ({field: css.getPropertyValue('--field').trim() || '#070b12', ring: css.getPropertyValue('--fieldring').trim() || '#8fb4e024'}))(getComputedStyle(document.documentElement));
function battlePaint() {
  const cv = $('#stage canvas'), w = cv.clientWidth, h = cv.clientHeight, k = Math.min(devicePixelRatio, 2); if (!w) return;
  if (cv.width !== Math.round(w * k) || cv.height !== Math.round(h * k)) { cv.width = Math.round(w * k); cv.height = Math.round(h * k); }
  const g = cv.getContext('2d'); g.setTransform(k, 0, 0, k, 0, 0); g.fillStyle = look3().field; g.fillRect(0, 0, w, h);
  const here = B.d.ships.map(s => [s, shipAt(s, B.t)]).filter(x => x[1]);
  const f = here.find(x => x[0].key === B.follow), aim = f ? [f[1].x, f[1].y, f[1].z] : B.centre;
  B.eye = B.eye.map((v, i) => v + (aim[i] - v) * .12);
  const cy = Math.cos(B.yaw), sy = Math.sin(B.yaw), cp = Math.cos(B.pitch), sp = Math.sin(B.pitch), dist = B.far * 3.1 / B.zoom, lens = Math.min(w, h * 1.5) * 1.25;
  const see = (x, y, z) => { x -= B.eye[0]; y -= B.eye[1]; z -= B.eye[2]; const a = x * cy - y * sy, b = x * sy + y * cy, d = b * cp - z * sp + dist, u = b * sp + z * cp; return d > dist * .03 ? [w / 2 + a / d * lens, h / 2 - u / d * lens, lens / d] : null; };
  const line = (a, b) => { if (a && b) { g.beginPath(); g.moveTo(a[0], a[1]); g.lineTo(b[0], b[1]); g.stroke(); } };
  // The plane of the middle, with rings: what height and distance are read from.
  const ring = [10, 25, 50, 100, 200, 400].filter(r => r < B.far * 3); g.lineWidth = 1;
  for (const r of ring.slice(-4)) { g.strokeStyle = look3().ring; g.beginPath(); let on = false; for (let i = 0; i <= 72; i++) { const p = see(B.centre[0] + r * Math.cos(i / 36 * Math.PI), B.centre[1] + r * Math.sin(i / 36 * Math.PI), B.centre[2]); if (!p) { on = false; continue; } on ? g.lineTo(p[0], p[1]) : g.moveTo(p[0], p[1]); on = true; } g.stroke();
    const l = see(B.centre[0] + r, B.centre[1], B.centre[2]); if (l) { g.fillStyle = '#8fb4e08c'; g.font = '11px system-ui, sans-serif'; g.fillText(r, l[0] + 3, l[1]); } }
  // The way each ship came, for twelve seconds.
  for (const [s] of here) { let last = null; const c = hueOf(s.key), long = 12;
    for (let i = 24; i >= 0; i--) { const q = shipAt(s, B.t - i * long / 24), p = q && see(q.x, q.y, q.z); if (p && last && Math.hypot(q.x - last.q.x, q.y - last.q.y, q.z - last.q.z) < 14) { g.strokeStyle = c + Math.round(20 + 130 * (1 - i / 24)).toString(16).padStart(2, '0'); g.lineWidth = 1.6; g.setLineDash(hollow(s.key) ? [3, 4] : []); line(last.p, p); g.setLineDash([]); } last = p ? {q, p} : null; } }
  // Shots in flight, then beams and what they met.
  B.shot.forEach(s => { const a = s.path[0]; if (!a || a[0] > B.t || (s.end ? s.end[0] < B.t : s.path[s.path.length - 1][0] < B.t - .6)) return;
    const q = at(s.path, B.t); if (!q) return; const p = see(mix(q, 1), mix(q, 2), mix(q, 3)), o = at(s.path, Math.max(a[0], B.t - .35)); if (!p) return; g.strokeStyle = '#ffd0a088'; g.lineWidth = 2; if (o) line(see(mix(o, 1), mix(o, 2), mix(o, 3)), p); g.fillStyle = '#fff1d6'; g.beginPath(); g.arc(p[0], p[1], Math.max(1.8, Math.min(5, p[2] * .3)), 0, 7); g.fill(); });
  const hits = B.d.hits; let i = bisect(hits, B.t - .6), n = 0;
  for (; i < hits.length && hits[i][0] <= B.t && n < 200; i++, n++) {
    const x = hits[i], old = (B.t - x[0]) / .6, to = here.find(q => q[0].key === x[2]); if (!to) continue; const p = see(to[1].x, to[1].y, to[1].z); if (!p) continue;
    if (x[3] === 'phasers' && old < .5) { const o = see(x[8], x[9], x[10]); if (o) { g.strokeStyle = hueOf(x[1]) + (old < .25 ? 'e6' : '80'); g.lineWidth = 2.2; line(o, p); } }
    g.strokeStyle = x[6] > 0 ? `rgba(255,150,90,${.9 * (1 - old)})` : `rgba(150,205,255,${.75 * (1 - old)})`; g.lineWidth = 2; g.beginPath(); g.arc(p[0], p[1], 9 + old * (10 + Math.sqrt(x[4]) * .7), 0, 7); g.stroke();
  }
  // The ships: an arrow where it heads, round it the shields that are left.
  const tags = [];
  here.map(([s, q]) => [s, q, see(q.x, q.y, q.z)]).filter(x => x[2]).sort((a, b) => a[2][2] - b[2][2]).forEach(([s, q, p]) => {
    const c = hueOf(s.key), foot = see(q.x, q.y, B.centre[2]); if (foot) { g.strokeStyle = '#8fb4e030'; g.lineWidth = 1; g.setLineDash([2, 4]); line(p, foot); g.setLineDash([]); }
    const e = see(q.x + q.f[0], q.y + q.f[1], q.z + q.f[2]) || [p[0], p[1] - 1], a = Math.atan2(e[1] - p[1], e[0] - p[0]), z = Math.max(8, Math.min(19, p[2] * 1.4)), end = q.dying > 0, blind = Math.hypot(...q.f) < .01;        // a heading nobody told is not drawn
    g.save(); g.translate(p[0], p[1]); g.rotate(a); g.globalAlpha = q.cloak > 0 ? .35 : 1;
    g.fillStyle = end ? '#ff8a4c' : c; g.beginPath(); if (blind) g.arc(0, 0, z * .6, 0, 7); else { g.moveTo(z, 0); g.lineTo(-z * .75, z * .62); g.lineTo(-z * .35, 0); g.lineTo(-z * .75, -z * .62); g.closePath(); } if (hollow(s.key) && !end) { g.fillStyle = look3().field; g.fill(); g.strokeStyle = c; g.lineWidth = 2; g.stroke(); } else g.fill();
    // front, right, rear, left; top and bottom are in the card.
    if (!blind) [[0, 0], [5, Math.PI / 2], [1, Math.PI], [4, -Math.PI / 2]].forEach(([face, r]) => { const v = q.shields[face]; if (v == null) return; g.strokeStyle = v < 25 ? '#ff7a5c' : '#a9d4ff'; g.globalAlpha = (.12 + .8 * v / 100) * (q.cloak > 0 ? .3 : 1); g.lineWidth = 1 + 2 * v / 100; g.beginPath(); g.arc(0, 0, z * 1.55, r - .68, r + .68); g.stroke(); });
    g.restore(); g.globalAlpha = 1;
    if (B.follow === s.key) { g.strokeStyle = '#fff'; g.lineWidth = 1; g.beginPath(); g.arc(p[0], p[1], z * 2.1, 0, 7); g.stroke(); }
    tags.push([s, q, p, z]);
  });
  for (const m of B.d.marks) { if (m[1] !== 'ship.lost' || m[0] > B.t || m[0] < B.t - 2.5) continue; const s = byKey(m[2]), q = s && shipAt(s, m[0] - .3), p = q && see(q.x, q.y, q.z); if (!p) continue; const o = (B.t - m[0]) / 2.5; const r = 12 + 80 * o, gr = g.createRadialGradient(p[0], p[1], 0, p[0], p[1], r); gr.addColorStop(0, `rgba(255,240,200,${1 - o})`); gr.addColorStop(.4, `rgba(255,140,60,${.7 * (1 - o)})`); gr.addColorStop(1, 'rgba(255,80,40,0)'); g.fillStyle = gr; g.beginPath(); g.arc(p[0], p[1], r, 0, 7); g.fill(); }
  seenPaint(g, see, here);
  battleTags(tags, w, h);
  B.seen = tags;
}
const bisect = (rows, t) => { let a = 0, b = rows.length; while (a < b) { const m = (a + b) >> 1; if (rows[m][0] < t) a = m + 1; else b = m; } return a; };
function battleTags(tags, w, h) {
  const box = $('#btags'), have = new Map([...box.children].map(e => [+e.dataset.k, e]));
  const put = [];
  for (const [s, q, p, z] of [...tags].sort((a, b) => a[2][1] - b[2][1])) { let e = have.get(s.key); if (!e) { e = document.createElement('button'); e.type = 'button'; e.dataset.k = s.key; e.dataset.f = 'bt' + s.key; e.innerHTML = `<b>${esc(whoOf(s) || shipName(s))}</b><i><u></u></i>`; e.onclick = () => battleFollow(s.key); box.append(e); } have.delete(s.key);
    e.hidden = p[0] < -20 || p[0] > w + 20 || p[1] < 0 || p[1] > h; let y = p[1] + z * 1.9; for (const [ox, oy] of put) if (Math.abs(ox - p[0]) < 84 && Math.abs(oy - y) < 23) y = oy + 23; put.push([p[0], y]); e.style.transform = `translate(${p[0].toFixed(1)}px, ${y.toFixed(1)}px) translateX(-50%)`; e.querySelector('u').style.width = (q.hull ?? 0) + '%'; e.querySelector('u').style.background = q.hull < 30 ? '#ff7a5c' : hueOf(s.key); e.classList.toggle('on', B.follow === s.key); }
  have.forEach(e => e.remove());
}
const battleFollow = k => { B.follow = B.follow === k ? null : k; if (B.follow != null) B.zoom = Math.max(B.zoom, 1.8); else B.zoom = 1; B.cards = 0; };

/* ---------- the time line and the cards ---------- */
function battleLine() {
  const cv = $('#battle .line canvas'); if (!cv || !B.d) return; const w = cv.clientWidth, h = cv.clientHeight, k = Math.min(devicePixelRatio, 2); cv.width = w * k; cv.height = h * k;
  const g = cv.getContext('2d'); g.setTransform(k, 0, 0, k, 0, 0); g.clearRect(0, 0, w, h);
  const n = Math.max(20, Math.floor(w / 5)), long = Math.max(1, B.end - B.start), bins = Array.from({length: n}, () => new Map());
  for (const x of B.d.hits) { const b = bins[Math.min(n - 1, Math.max(0, Math.floor((x[0] - B.start) / long * n)))]; const by = byKey(x[1])?.player ?? x[1]; b.set(by, (b.get(by) || 0) + x[4]); }
  const most = Math.max(1, ...bins.map(b => [...b.values()].reduce((a, v) => a + v, 0)));
  bins.forEach((b, i) => { let y = h - 1; for (const s of B.d.players) { const v = b.get(s.key); if (!v) continue; const z = v / most * (h - 14); g.fillStyle = hueOf(s.key); g.globalAlpha = hollow(s.key) ? .5 : 1; g.fillRect(i / n * w, y - z, w / n - 1, z); g.globalAlpha = 1; y -= z; } });
  const css = getComputedStyle(document.body); g.fillStyle = css.getPropertyValue('--ink3'); g.fillRect(0, h - 1, w, 1); g.fillStyle = css.getPropertyValue('--bad'); g.font = 'bold 12px system-ui, sans-serif'; g.textAlign = 'center';
  for (const m of B.d.marks) if (m[1] === 'ship.lost') g.fillText('✕', Math.min(w - 5, Math.max(5, (m[0] - B.start) / long * w)), 10);
}
// Whose ship it was at that moment: a player has had several, and "Shuttle/Warbird/Ambassador" says too little.
function shipThen(k, t) { const p = playerOf(k), l = p ? B.d.ships.filter(s => (s.player ?? s.key) === p.key) : []; return l.find(s => shipAt(s, t)) || l.find(s => shipAt(s, t - 1)) || byKey(k); }
const nameThen = (k, t) => { const s = shipThen(k, t); return s ? shipName(s) : nameOf(k); };
/* What happened, in words: losses, cloaks and comings from the marks; hits of one ship on another within five seconds are one event. */
function moments() {
  const d = B.d, of = d.hits.length + '/' + d.marks.length; if (B.told?.of === of && B.told.d === d) return B.told.list;
  const list = [], open = new Map();
  for (const x of d.hits) {
    const k = x[1] + '>' + x[2], e = open.get(k), face = x[6] > 0 ? 'hull' : FACE[x[7]] ? FACE[x[7]] + ' shield' : 'shields';
    if (e && x[0] - e.last < 5) { e.last = x[0]; e.n++; e.on.add(face); } else { const n = {t: x[0], last: x[0], n: 1, k: x[2], by: x[1], on: new Set([face]), how: x[3]}; open.set(k, n); list.push(n); }
  }
  for (const m of d.marks) { const t = {'ship.lost': `${nameThen(m[2], m[0])} is destroyed`, 'cloak.state': `${nameThen(m[2], m[0])} ${m[5] ? 'cloaks' : 'decloaks'}`, 'player.leave': 'A player leaves', 'round.start': 'A round starts', 'round.end': 'The round ends'}[m[1]]; if (t) list.push({t: m[0], text: t, k: m[2], big: true}); }
  list.sort((a, b) => a.t - b.t);
  B.told = {of, d, list}; return list;
}
const told = e => e.text || `${nameThen(e.by, e.t)} hits ${nameThen(e.k, e.t)}${e.n > 1 ? ` ${e.n} times` : ''}: ${[...e.on].join(', ')}`;
function battleStep(way) {
  const l = moments(), e = way > 0 ? l.find(x => x.t > B.t + .05) : [...l].reverse().find(x => x.t < B.t - .3); if (!e) return;
  B.live = B.play = false; B.t = Math.min(B.end, e.t + .05); B.cards = 0;
}
// One sentence of the ship that is followed: what the last five seconds did to it.
function storyOf(s) {
  const q = shipAt(s, B.t), was = shipAt(s, B.t - 5), name = esc(shipName(s));
  if (!q) return `<b>${name}</b> is not on the map at this moment.`;
  if (q.shields.every(v => v == null)) return `<b>${name}</b>: the server did not report shield strength for this ship.${q.hull == null ? '' : ` Hull strength is ${Math.round(q.hull)} %.`}`;
  if (!was) return `<b>${name}</b> has just arrived.`;
  const c = q.shields.map((v, i) => [i, was.shields[i], v]).filter(x => x[1] != null && x[2] != null), down = [...c].sort((a, b) => a[2] - a[1] - b[2] + b[1])[0], up = [...c].sort((a, b) => b[2] - b[1] - a[2] + a[1])[0], r = Math.round;
  const shield = down && down[1] - down[2] >= 1 ? `the ${FACE[down[0]]} shield fell from ${r(down[1])} % to ${r(down[2])} %.` : up && up[2] - up[1] >= 1 ? `the ${FACE[up[0]]} shield recovered from ${r(up[1])} % to ${r(up[2])} %.` : 'its shields did not change.';
  return `<b>${name}</b>: in the last five seconds ${shield} ${q.hull == null || was.hull == null ? '' : r(was.hull) === r(q.hull) ? `Hull strength stayed at ${r(q.hull)} %.` : `Hull strength went from ${r(was.hull)} % to ${r(q.hull)} %.`}`;
}
function battleStory() {
  const box = $('#bstory'), l = moments(), i = l.findIndex(e => e.t > B.t), n = i < 0 ? l.length : i, near = l.slice(Math.max(0, n - 4), n + 2), s = B.follow != null && byKey(B.follow);
  const html = `<p class="follow">${s ? storyOf(s) : 'Select a ship, on the map or in the list below, to follow it.'}</p>${near.length ? `<ul class="events" aria-label="Events around this moment">${near.map(e => `<li${e.t > B.t ? ' class="next"' : ''}><button type="button" data-go="${e.t}" data-ship="${shipThen(e.k, e.t)?.key ?? -1}" data-f="ev${e.t}|${e.by ?? ''}|${e.k}"><b class="num">${mmss(e.t - B.zero)}</b><span>${e.t > B.t ? 'next: ' : ''}${esc(told(e))}</span></button></li>`).join('')}</ul>` : ''}`;
  if (box.dataset.was === html) return;
  const f = document.activeElement?.closest?.('#bstory') && document.activeElement.dataset.f; box.innerHTML = html; box.dataset.was = html;
  if (f) [...box.querySelectorAll('[data-f]')].find(e => e.dataset.f === f)?.focus();
}
function battleButtons() { const p = $('#bplay'); if (!p) return; const text = B.play ? 'Pause' : B.t >= B.end ? 'Replay from start' : 'Play'; if (p.textContent !== text) p.textContent = text; $('#blive').hidden = !B.d?.live || B.live; $('#bspeed').disabled = B.live; }
function battleWords() {
  battleButtons(); $('#bclock').textContent = `${mmss(B.t - B.zero)} of ${mmss(B.end - B.zero)}`;
  if (!B.seek) $('#bseek').value = 1000 * (B.t - B.start) / Math.max(.1, B.end - B.start);
  $('#bseek').setAttribute('aria-valuetext', mmss(B.t - B.zero));
  const last = B.d.marks.filter(m => ['ship.lost', 'cloak.state', 'player.leave'].includes(m[1]) && m[0] <= B.t && m[0] > B.t - 4 * Math.max(1, B.speed / 4)).pop();
  const say = !last ? '' : last[1] === 'ship.lost' ? `${nameThen(last[2], last[0])} is destroyed` : last[1] === 'player.leave' ? 'A player left' : `${nameThen(last[2], last[0])} ${last[5] ? 'cloaks' : 'decloaks'}`; if ($('#bsay').textContent !== say) $('#bsay').textContent = say;
  if (performance.now() - (B.cards || 0) > 250) { B.cards = performance.now(); battleCards(); battleStory(); seenWords(); }
}
const bar = (v, c) => `<span class="bbar"><i style="width:${v ?? 0}%;background:${c}"></i></span>`;
function battleCards() {
  const html = B.d.players.map(p => {
    const mine = B.d.ships.filter(s => s.player === p.key), s = mine.find(x => shipAt(x, B.t)) || mine.filter(x => x.rows[0]?.[0] <= B.t).pop() || mine[0], q = shipAt(s, B.t), c = hueOf(s.key), lost = B.d.marks.some(m => m[1] === 'ship.lost' && m[2] === s.key && m[0] <= B.t);
    if (!q) return `<button type="button" class="bship away" data-k="${s.key}" data-f="bc${s.key}"><b>${swatch(s.key)}${esc(shipName(s))}</b><span class="dim">${lost ? '✕ lost' : B.t < s.rows[0]?.[0] ? 'not here yet' : 'gone'}</span></button>`;
    const sys = Object.entries(systemsAt(s.key, B.t)).filter(([n, v]) => v < 100 && n !== 'Hull').sort((a, b) => a[1] - b[1]), off = sys.filter(x => x[1] <= 0).length;
    return `<button type="button" class="bship ${B.follow === s.key ? 'on' : ''}" data-k="${s.key}" data-f="bc${s.key}" aria-pressed="${B.follow === s.key}"><b>${swatch(s.key)}${esc(shipName(s))}</b><span class="num">${q.dying > 0 ? 'burning' : `hull ${Math.round(q.hull)} %`}</span>
      ${bar(q.hull, c)}<span class="faces" role="img" aria-label="shields: ${FACE.map((f, i) => `${f} ${Math.round(q.shields[i] ?? 0)} %`).join(', ')}">${FACE.map((f, i) => `<span><i style="height:${q.shields[i] ?? 0}%"${q.shields[i] < 25 ? ' class="low"' : ''}></i><em>${f}</em></span>`).join('')}</span>
      <span class="dim sys">${q.cloak > 0 ? 'cloaked · ' : ''}${sys.length ? `${off ? `${off} system${off > 1 ? 's' : ''} out · ` : ''}worst: ${esc(sys[0][0])} ${Math.round(sys[0][1])} %` : B.d.systems === null ? 'systems not shown for a mod' : systemsTold(s.key) ? 'every system whole' : 'systems not told'}</span></button>`;
  }).join('');
  const box = $('#bships'); if (box.dataset.was === html) return; const f = document.activeElement?.dataset?.f; box.innerHTML = html; box.dataset.was = html; if (f?.startsWith('bc')) box.querySelector(`[data-f="${f}"]`)?.focus();
}

/* ---------- a long flight, in parts ---------- */
const partSpan = (d, i) => `${mmss(i * d.part_s)} to ${mmss(i + 1 < d.parts ? (i + 1) * d.part_s : d.whole)}`;
const partWord = d => d.part == null ? `the last ${Math.round(d.long / 60)} minutes` : partSpan(d, d.part);
function battleParts() {
  const d = B.d, s = $('#bpart'); s.closest('label').hidden = !d.parts; if (!d.parts) return;
  const html = (d.live || d.part == null ? '<option value="">now, the last minutes</option>' : '') + Array.from({length: d.parts}, (_, i) => `<option value="${i}">${partSpan(d, i)}</option>`).join('');
  if (s.dataset.was !== html) { s.innerHTML = html; s.dataset.was = html; } s.value = d.part ?? '';
}

/* ---------- what it comes to ---------- */
function battleFill() {
  const d = B.d; if (!$('#bmore')) return;
  if (d.live) B.was = d.run; const part_ = S.sending?.runs.find(r => r.run === d.run && r.state === 'gaps');
  $('#bsay').textContent = ''; $('#bspeed').value = B.speed;
  $('#bwhat').innerHTML = `${d.live ? '<b class="good">● live</b> · ' : B.was === d.run ? '<b>Ended</b> · ' : '<b>Replay</b> · '}${serverWord(d.server)}${d.modded ? ` · <b class="warn">with ${esc(modWord(d.modded))}, experimental</b>` : ''}${d.track ? ` · <b class="warn">${TRACK_FILE}</b>` : ''}${d.build ? ` · build ${esc(d.build)}` : ''} · ${clock(d.first)}${d.clock === 'wall' ? '' : ', by game time'}${part_ ? ` · <span class="warn">▲ part of this recording is missing: ${percent(part_.arrived)} arrived</span>` : ''}`;
  battleParts(); battleLine(); battleCards();
  const said = (title, body, cls) => `<section class="${cls || ''}"><h2><span>${title}</span></h2>${body}</section>`, none = t => `<p class="quiet">${t}</p>`;
  const stock = d.server !== 'ours';
  let h = (d.parts ? `<p class="bpartsays">This game is ${dur(d.whole)} long and shown in parts. Everything below is counted in this part only: ${partWord(d)}.</p>` : '') + said('What stands out', d.findings.length ? `<ul class="bfind">${d.findings.map(([t, from]) => `<li>${esc(t)} <span class="faint">${esc(from)}</span></li>`).join('')}</ul>` : none(d.track ? 'No ship was lost.' : stock ? 'The original’s flights tell where the ships were and how whole, but no hits yet.' : 'Nothing to count yet.'));
  if (d.track) h += none('This battle was read from the server’s track file afterwards. It holds where the ships were, their hull, shields and systems, and which were lost. Headings, shots, hits, messages and the server’s speed are not in it.');
  if (d.tally.pairs.length) {
    const ks = d.players.map(p => p.key).filter(k => d.tally.pairs.some(p => p[0] === k || p[1] === k)), most = Math.max(1, ...d.tally.pairs.map(p => p[3]));
    const cell = (a, b) => { const p = d.tally.pairs.find(x => x[0] === a && x[1] === b); return p ? `<td class="num" style="background:color-mix(in srgb, var(--blue) ${Math.round(8 + 62 * p[3] / most)}%, var(--card))" title="${p[2]} hits: ${big(p[4])} on shields, ${big(p[5])} on the hull">${big(p[3])}</td>` : '<td class="faint num">·</td>'; };
    h += said('Who hurt whom', `<div class="scroll"><table class="bmat"><thead><tr><th>damage by ↓ to →</th>${ks.map(k => `<th>${esc(nameOf(k))}</th>`).join('')}</tr></thead><tbody>${ks.map(a => `<tr><th>${swatch(a)}${esc(nameOf(a))}</th>${ks.map(b => cell(a, b)).join('')}</tr>`).join('')}</tbody></table></div>`);
    const f = Object.entries(d.tally.faces), top = Math.max(1, ...f.flatMap(x => x[1]));
    h += said('Where the shields were hit', `<div class="scroll"><table class="bface"><thead><tr><th></th>${FACE.map(x => `<th>${x}</th>`).join('')}</tr></thead><tbody>${f.map(([k, v]) => `<tr><th>${swatch(+k)}${esc(nameOf(+k))}</th>${v.map(x => `<td class="num"><span class="hb" style="width:${100 * x / top}%"></span>${big(x)}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`);
  }
  if (d.tick.rows.length) h += said('The server’s time for a tick', battleTicks(d));
  if (d.net.length) h += said('Each player’s line', `<div class="scroll"><table><thead><tr><th>player</th><th>sent to them</th><th>came from them</th><th>answer, usual</th><th>95 of 100 within</th><th>sent again</th></tr></thead><tbody>${d.net.map(n => `<tr><td>${n.slot}${d.ships.find(s => s.slot === n.slot) ? ` <span class="dim">${esc(d.ships.find(s => s.slot === n.slot).class)}</span>` : ''}</td><td class="num">${n.bytes_out == null ? '–' : (n.bytes_out * 8 / 1000 / d.long).toFixed(1) + ' kbit/s'}</td><td class="num">${n.bytes_in == null ? '–' : (n.bytes_in * 8 / 1000 / d.long).toFixed(1) + ' kbit/s'}</td><td class="num">${n.rtt == null ? '–' : Math.round(n.rtt) + ' ms'}</td><td class="num">${n.rtt95 == null ? '–' : Math.round(n.rtt95) + ' ms'}</td><td class="num">${n.resent ?? '–'}</td></tr>`).join('')}</tbody></table></div><p class="faint">Rates are over ${d.parts ? 'this part' : 'the whole flight'}. An answer waits for the other side’s next tick.</p>`);
  if (d.words.length) { const top = d.words[0][1]; h += said('What the messages were', `<div class="bwords">${d.words.map(([n, b, c]) => `<span>${esc(n)}</span><span class="track"><i style="width:${Math.max(.4, 100 * b / top)}%"></i></span><span class="num">${big(b)} bytes</span><span class="num dim">${big(c)} times</span>`).join('')}</div>`); }
  if (d.cut.length) h += none(`This flight told more than is read at once. The latest part is missing of its ${d.cut.join(', ')}.`);
  $('#bmore').innerHTML = h;
}
function battleTicks(d) {
  const rows = d.tick.rows, w = 700, h = 150, hue = [HUE[6], HUE[0], HUE[2], HUE[3], HUE[1], HUE[5], HUE[4], HUE[7]];
  const mean = rows.map(r => d.tick.parts.map((_, i) => r[5 + i])), top = Math.max(100, ...mean.map(m => m.reduce((a, x) => a + x, 0))) * 1.1, big_ = d.tick.parts.map((_, i) => [i, mean.reduce((a, m) => a + m[i], 0) / mean.length]).sort((a, b) => b[1] - a[1]);
  const show = big_.slice(0, 4).map(x => x[0]), x = i => 44 + i / Math.max(1, rows.length - 1) * (w - 50), y = v => h - 18 - v / top * (h - 26);
  let base = rows.map(() => 0), paths = '';
  for (const p of [...show, -1]) { const next = base.map((b, i) => b + (p < 0 ? mean[i].reduce((a, v, j) => show.includes(j) ? a : a + v, 0) : mean[i][p])); paths += `<path d="M${next.map((v, i) => `${x(i).toFixed(1)},${y(v).toFixed(1)}`).join('L')}L${[...base].map((v, i) => `${x(i).toFixed(1)},${y(v).toFixed(1)}`).reverse().join('L')}Z" fill="${p < 0 ? 'var(--ink3)' : hue[p]}" stroke="var(--card)" stroke-width="1"/>`; base = next; }
  const step = top > 2000 ? 1000 : top > 800 ? 500 : top > 300 ? 100 : 50; let grid = ''; for (let v = 0; v < top; v += step) grid += `<line x1="44" x2="${w - 6}" y1="${y(v)}" y2="${y(v)}" stroke="var(--line)"/><text x="38" y="${y(v) + 4}" text-anchor="end">${v >= 1000 ? v / 1000 + ' ms' : v + ' µs'}</text>`;
  return `<svg class="bticks" viewBox="0 0 ${w} ${h}" role="img" aria-label="mean time of a tick over the flight, by part">${grid}${paths}<text x="44" y="${h - 3}">${d.parts ? mmss(Math.max(0, d.part == null ? d.whole - d.long : d.part * d.part_s)) : 'start'}</text><text x="${w - 6}" y="${h - 3}" text-anchor="end">${mmss(d.parts ? (d.part == null ? d.whole : d.part * d.part_s + d.long) : d.long)}</text></svg>
    <p class="blegend">${show.map(i => `<span><i style="background:${hue[i]}"></i>${PART[i]} ${Math.round(big_.find(b => b[0] === i)[1])} µs</span>`).join('')}<span><i style="background:var(--ink3)"></i>the rest</span></p><p class="faint">Mean time over ${d.parts ? 'this part' : 'the flight'}. ${d.spread ? `Half the ticks took ${Math.round(d.spread.p50)} µs or less, the worst ${(d.spread.worst / 1000).toFixed(1)} ms; each has 33 ms.` : ''}</p>`;
}

/* ---------- hands ---------- */
function battleHands(box) {
  const cv = $('#stage canvas'), touch = new Map(); let moved = 0, wide = 0;
  $('#bpick').onchange = e => { location.hash = 'battle/' + encodeURIComponent(e.target.value); };
  $('#bpart').onchange = e => battleLoad(B.run, e.target.value === '' ? null : +e.target.value);
  $('#bplay').onclick = battleToggle; $('#blive').onclick = () => { if (growing()) B.live = B.play = true; else battleLoad(B.run); };
  $('#bprev').onclick = () => battleStep(-1); $('#bnext').onclick = () => battleStep(1);
  $('#bstory').onclick = e => { const b = e.target.closest('[data-go]'); if (!b) return; B.live = B.play = false; B.t = Math.min(B.end, +b.dataset.go + .05); const s = +b.dataset.ship; if (s > 0 && byKey(s) && B.follow !== s) battleFollow(s); B.cards = 0; };
  $('#bspeed').onchange = e => { B.speed = +e.target.value; };
  const seek = $('#bseek'); seek.oninput = () => { B.live = false; B.t = B.start + seek.value / 1000 * (B.end - B.start); B.cards = 0; };
  cv.onpointerdown = e => { cv.setPointerCapture(e.pointerId); touch.set(e.pointerId, [e.clientX, e.clientY]); moved = 0; };
  cv.onpointermove = e => { const o = touch.get(e.pointerId); if (!o) return; const dx = e.clientX - o[0], dy = e.clientY - o[1]; moved += Math.abs(dx) + Math.abs(dy); touch.set(e.pointerId, [e.clientX, e.clientY]);
    if (touch.size === 2) { const [a, b] = [...touch.values()], n = Math.hypot(a[0] - b[0], a[1] - b[1]); if (wide) battleZoom(n / wide); wide = n; } else { B.yaw += dx * .006; B.pitch = Math.max(-.2, Math.min(1.55, B.pitch + dy * .005)); } };
  cv.onpointerup = cv.onpointercancel = e => { touch.delete(e.pointerId); wide = 0; if (moved < 5 && e.type === 'pointerup') { const r = cv.getBoundingClientRect(), hit = (B.seen || []).map(([s, , p]) => [s.key, Math.hypot(p[0] - e.clientX + r.left, p[1] - e.clientY + r.top)]).sort((a, b) => a[1] - b[1])[0]; if (hit && hit[1] < 28) battleFollow(hit[0]); else if (B.follow != null) battleFollow(B.follow); } };
  cv.addEventListener('wheel', e => { e.preventDefault(); battleZoom(Math.exp(-e.deltaY * .0012)); }, {passive: false});
  $('#bships').onclick = e => { const b = e.target.closest('[data-k]'); if (b) battleFollow(+b.dataset.k); };
  new ResizeObserver(() => { if ($('#battle')) battleLine(); }).observe(box);
}
const battleZoom = k => { B.zoom = Math.max(.3, Math.min(14, B.zoom * k)); };
const battleToggle = () => { if (!B.play && B.t >= B.end && !growing()) B.t = B.start; B.play = !B.play; if (!B.play) B.live = false; };
// Space plays and stops, the arrows go five seconds, + and - come closer and go away.
function battleKey(e) {
  if (!B.d || e.target.closest?.('button, a, summary')) return false;
  if (e.key === ' ') { battleToggle(); return true; }
  if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') { B.live = false; B.t = Math.max(B.start, Math.min(B.end, B.t + (e.key === 'ArrowLeft' ? -5 : 5))); return true; }
  if (e.key === '+' || e.key === '-') { battleZoom(e.key === '+' ? 1.25 : .8); return true; }
  return false;
}
