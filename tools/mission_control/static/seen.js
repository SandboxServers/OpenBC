'use strict';
/* Through one player's eyes: where they saw every ship, beside where the server had it, and
   whether the server or their line was slow just then. Only our bots tell what they saw. */
const E = {run: null, part: null, by: null, d: null, list: null, error: '', again: 0, asked: 0, was: ''};
const units = x => x == null ? 'not known' : x < 10 ? x.toFixed(1) : String(Math.round(x));
const secs = ms => ms >= 1000 ? (ms / 1000).toFixed(1) + ' s' : Math.round(ms) + ' ms';
const eyesOf = p => (p.who || '') || nameOf(p.key);
const seenPlayer = () => B.d?.players.find(p => p.key === E.by);

function seenMount() {          // with every look at the page: the list of who told, then the one picked
  if (!B.d || !$('#bseen')) return;
  if (E.run !== B.run || E.part !== B.d.part) Object.assign(E, {run: B.run, part: B.d.part, by: null, d: null, list: null, error: '', again: 0, asked: 0, was: ''});
  if (!E.busy && Date.now() > E.again && (!E.list || E.by != null && !E.d || growing() && Date.now() - E.asked > 20000)) seenLoad();
  seenPick();
}
async function seenLoad() {
  const run = E.run, by = E.by, part = E.part, other = () => E.run !== run || E.part !== part; E.busy = true; E.asked = Date.now();
  try {
    const d = await api('api/seen?run=' + encodeURIComponent(run) + (by == null ? '' : '&by=' + by) + (part == null ? '' : '&part=' + part));
    if (other()) return;
    E.list = d.players; E.error = ''; if (by != null && E.by === by) { if (!d.ships) throw new Error(d.clocks === false ? 'this player flew on another machine than the server, so the times cannot be set side by side' : 'nothing is on record of this player now'); d.ships.forEach(s => { s.at = s.rows.map(r => r[0]); }); E.d = d; }
  } catch (e) { if (!other() && E.by === by) { E.error = e.message; E.again = Date.now() + 10000; } }
  finally { E.busy = false; seenPick(); seenFill(); }
}
function seenPick() {
  const s = $('#bby'); if (!s || !B.d) return;
  const from = p => byKey(p.key).rows[0]?.[0] ?? 0, can = B.d.players.filter(p => E.list?.some(x => x.clocks && x.ships.includes(p.key))).sort((a, b) => from(a) - from(b));
  const html = `<option value="">the server</option>${can.map(p => `<option value="${p.key}">${esc(eyesOf(p))}${p.who ? ` (${esc(p.classes[0] || 'ship')})` : ''}${can.length > 8 ? `, from ${mmss(from(p) - B.zero)}` : ''}</option>`).join('')}`;
  if (s.dataset.was !== html) { s.innerHTML = html; s.dataset.was = html; }
  s.value = E.by ?? ''; s.closest('label').hidden = !can.length;
}
function seenBy(k) {
  E.by = k; E.d = null; E.error = ''; E.again = 0; E.was = '';
  B.follow = null; if (k != null) battleFollow((B.d.ships.find(s => s.player === k && shipAt(s, B.t)) || byKey(k)).key); else B.zoom = 1;
  seenFill(); seenMount();
}
// What was seen of a ship at a moment; nothing where neither side is on record.
function seenAt(s, t) {
  const i = bisect(s.rows, t + 1e-6) - 1, r = s.rows[i]; if (!r || t - r[0] > 2 * E.d.step + .1) return null;
  const n = s.rows[i + 1], f = n && n[0] - r[0] < 2 * E.d.step && Math.hypot(n[1] - r[1], n[2] - r[2], n[3] - r[3]) < 30 * E.d.step + 5 ? (t - r[0]) / (n[0] - r[0]) : 0;
  return {x: r[1] + (f && (n[1] - r[1]) * f), y: r[2] + (f && (n[2] - r[2]) * f), z: r[3] + (f && (n[3] - r[3]) * f), f: [r[4], r[5], r[6]], far: r[7]};
}
function seenPaint(g, see, here) {
  if (!E.d?.ships || E.by == null) return;
  for (const s of E.d.ships) {
    const q = seenAt(s, B.t), p = q && see(q.x, q.y, q.z); if (!p) continue;
    const e = see(q.x + q.f[0], q.y + q.f[1], q.z + q.f[2]) || [p[0], p[1] - 1], z = Math.max(9, Math.min(21, p[2] * 1.5)), true_ = here.find(x => x[0].key === s.key), o = true_ && see(true_[1].x, true_[1].y, true_[1].z);
    g.save(); g.strokeStyle = '#fff'; g.lineWidth = 1.5;
    if (o && Math.hypot(o[0] - p[0], o[1] - p[1]) > 4) { g.setLineDash([3, 3]); g.beginPath(); g.moveTo(p[0], p[1]); g.lineTo(o[0], o[1]); g.stroke(); g.setLineDash([]); }
    g.translate(p[0], p[1]); g.rotate(Math.atan2(e[1] - p[1], e[0] - p[0])); g.beginPath(); g.moveTo(z, 0); g.lineTo(-z * .75, z * .62); g.lineTo(-z * .35, 0); g.lineTo(-z * .75, -z * .62); g.closePath(); g.stroke(); g.restore();
  }
}

/* ---------- in words ---------- */
const DOING = {timers: 'its timers', ships: 'moving ships', world: 'the world', torpedoes: 'torpedoes', updates: 'sending updates', respawn: 'respawns', flush: 'sending', tell: 'telling telemetry'};
function slowWords(w) {         // [longest tick, longest pause, processor time of that tick, what it did, longest answer, sent again]
  const [tick, pause, cpu, part, answer, again] = w, out = [];
  if (tick == null) out.push('the server’s time is not on record');
  else if (pause > 100 && pause > tick) out.push(`the server paused for ${secs(pause)}`);
  else if (tick > 33.4) out.push(`the server took ${secs(tick)} for one update, longest at ${DOING[part] || part}${cpu < tick / 4 ? ', mostly waiting, not computing' : ''}`);
  else out.push('the server was on time');
  if (answer == null) out.push('no answer on the line to go by'); else out.push(answer > 150 || again ? `the line was slow: ${secs(answer)}${again ? `, ${again} sent again` : ''}` : `the line was fine (${secs(answer)})`);
  return out.join('; ');
}
const span = (rows, t) => rows.filter(r => r[0] > t - 3 && r[0] <= t);
function slowNow(t) {
  const a = span(E.d.server, t), b = span(E.d.line, t), w = a.length ? a.reduce((m, r) => r[1] > m[1] ? r : m) : null;
  return [w && w[1], a.length ? Math.max(...a.map(r => r[2])) : null, w && w[3], w && w[4], b.length ? Math.max(...b.map(r => r[1])) : null, b.reduce((n, r) => n + r[2], 0)];
}
function seenFill() {
  const box = $('#bseen'); if (!box || !B.d) return;
  const put = html => { if (E.was !== html || !box.firstChild) { box.innerHTML = html; E.was = html; } }, wrap = (title, body) => `<section><h2><span>${title}</span></h2>${body}</section>`;
  if (E.by == null) {
    const n = E.list?.filter(x => x.clocks).length;
    return put(E.error ? wrap('Through a player’s eyes', `<p class="quiet">Cannot be read just now: ${esc(E.error)}</p>`) : !E.list ? '' : n ? wrap('Through a player’s eyes', `<p>${plural(n, 'player')} of this flight told what they saw. Pick one under “Seen by” to set it beside what was true.</p>`)
      : `<p class="quiet">${E.list.length ? 'The players flew on another machine than the server, so the times cannot be set side by side.' : B.d.track ? 'What a player saw cannot be set beside a track file.' : 'Nobody in this flight told what they saw: only our bots do.'}</p>`);
  }
  const p = seenPlayer(), who = esc(eyesOf(p));
  if (!E.d) return put(wrap(`What ${who} saw`, `<p class="quiet">${E.error ? 'Cannot be read just now: ' + esc(E.error) : 'Reading what they saw…'}</p>`));
  const {others: o, own: m} = E.d, gone = E.d.holes.reduce((n, [a, b]) => n + b - a, 0);
  const about = x => x.behind ? `, about as far as it flies in ${x.behind.toFixed(x.behind < .1 ? 2 : 1)} s` : '';
  const apart = [...o.moments.map(x => ({...x, own: false})), ...m.moments.map(x => ({...x, own: true}))], moments = apart.filter(x => x.at >= B.start && x.at <= B.end).sort((a, b) => b.far - a.far).slice(0, 6);
  const told = [['server', 'the server was slow'], ['line', 'the line was slow']].filter(([k]) => o.by[k].n >= 50 && o.by.fine.n), worse = told.filter(([k]) => o.by[k].p95 > 1.3 * o.by.fine.p95);
  const slow = !told.length ? '' : worse.length ? worse.map(([k, t]) => `While ${t} it was under ${units(o.by[k].p95)}.`).join(' ') : 'It was hardly more while the server or the line was slow.';
  put(wrap(`What ${who} saw`, `${o.n ? `<p>Other ships were typically <b>${units(o.mid)} units</b> from where ${who} saw them${about(o)}. 95 of 100 times it was under ${units(o.p95)}. ${slow}</p>` : '<p>No other ship can be compared.</p>'}
    ${m.n ? `<p>Own ship: where ${who} had it and where the server had it were typically <b>${units(m.mid)} units</b> apart${about(m)}, 95 of 100 times under ${units(m.p95)}. That is meant: the server lets its own copy follow the pilot’s, and the original does it the same way. Whether its gap is as large is still being measured.</p>` : ''}
    <p id="bsnow" class="now"></p><div id="bschart">${seenChart()}</div>
    <p class="blegend"><span><i style="background:${HUE[0]}"></i>other ships, as seen</span><span><i style="background:${HUE[1]}"></i>own ship: pilot’s place to server’s</span>${gone > 1 || E.d.between.length ? `<span><i class="hole"></i>${[gone > 1 && `not on record, ${dur(gone)} in all`, E.d.between.length && 'between rounds'].filter(Boolean).join('; ')}</span>` : ''}</p>
    ${moments.length ? `<h3>Furthest apart</h3><div class="bmoments">${moments.map(x => `<button type="button" data-at="${x.at}" data-s="${x.ship}"><b class="num">${mmss(x.at - B.zero)}</b><span>${x.own ? `Own ship: ${units(x.far)} units from the pilot’s place to the server’s` : `${esc(shipName(byKey(x.ship) || {key: x.ship}))} was ${units(x.far)} units from where ${who} saw it`}${x.cloak ? ', cloaked' : ''}<em>${slowWords(x.slow)}</em></span></button>`).join('')}</div>` : apart.length || !o.n && !m.n ? '' : '<p class="dim">Never 4 units or more apart.</p>'}
    ${fireFill(who)}
    <p class="faint">On the stage: filled, where the server had a ship; outlined in white, where ${who} saw it, or flew their own. “Slow just then” means in the two seconds before; it does not prove the cause. “Saw” is the last word a bot had: a person’s game also moves ships on between words, which nobody records yet.</p>`));
}
const stay = () => {             // from the player's first word to the last: what the chart spans
  const all = E.d.ships.filter(s => s.rows.length); if (!all.length) return [B.start, B.end];
  return [Math.min(...all.map(s => s.rows[0][0])), Math.max(...all.map(s => s.rows[s.rows.length - 1][0]))];
};
// Why a phaser would not fire, as the server and as the pilot's own game decided it.
const WHY = {'outside arc': 'target outside its arc', charging: 'recharging', empty: 'empty', 'weapon down': 'out of action', hidden: 'target hidden by the hull', 'no power': 'no power', 'out of range': 'too far away', may: 'may fire'};
function fireFill(who) {
  const f = E.d.fire, side = f.server.waits.length || f.server.told.length ? f.server : f.pilot;
  if (!f.server.told.length && !f.pilot.told.length) return '<h3>Why didn’t it fire?</h3><p class="quiet">Nothing told: this player never wanted to fire, or the flight’s build does not tell yet.</p>';
  const all = {}, long = side.waits.map(w => w[1] - w[0]).sort((a, b) => a - b); let n = 0;
  side.waits.forEach(w => { for (const k in w[2]) { const as = k === 'empty' ? 'charging' : k; all[as] = (all[as] || 0) + w[2][k]; n += w[2][k]; } });
  const parts = Object.entries(all).sort((a, b) => b[1] - a[1]).map(([k, v]) => `${Math.round(100 * v / n)} % ${WHY[k] || esc(k)}`).join(', ');
  return `<h3>Why didn’t it fire?</h3><p>${side.waits.length ? `${plural(side.waits.length, 'time')} not one phaser of ${who}’s could fire when asked; the next yes typically came after ${long[long.length >> 1].toFixed(1)} s. The phasers’ reasons: ${parts}.` : 'Some phaser could always fire, as far as told.'}</p>
    <div id="bsfire"></div>${side.waits.length ? `<div class="bmoments">${side.waits.filter(w => w[1] >= B.start && w[0] <= B.end).sort((a, b) => b[1] - b[0] - a[1] + a[0]).slice(0, 6).map(w => `<button type="button" data-at="${w[0] + .1}"><b class="num">${mmss(w[0] - B.zero)}</b><span>No phaser could fire; the next yes came after ${(w[1] - w[0]).toFixed(1)} s<em>${Object.entries(w[2]).sort((a, b) => b[1] - a[1]).map(([k, v]) => `${v} ${WHY[k] || esc(k)}`).join(', ')}</em></span></button>`).join('')}</div>` : ''}
    <p class="faint">A phaser is asked only when the player wants to fire, and only a changed answer is told: the table shows the last one. ${side === f.server ? 'Counted from the server’s answers' : 'Counted from the pilot’s own game'}, from half a second on.</p>`;
}
function fireNow() {
  const box = $('#bsfire'); if (!box) return;
  const last = side => { const m = new Map(); let ship = null; for (const r of side.told) { if (r[0] > B.t) break; if (r[1] !== ship) { m.clear(); ship = r[1]; } m.set(r[3] || 'Phaser ' + r[2], r); } return m; };
  const a = last(E.d.fire.pilot), b = last(E.d.fire.server), names = [...new Set([...a.keys(), ...b.keys()])].sort();
  const cell = r => !r ? '<td class="faint">not asked yet</td>' : `<td><span class="${r[4] === 'may' ? 'good' : ''}">${r[4] === 'may' ? '✓ ' : ''}${WHY[r[4]] || esc(r[4])}${r[4] === 'charging' ? `, ${r[5]} of ${r[6]} needed` : r[4] === 'out of range' ? `, ${units(r[7])} of ${units(r[8])}` : ''}</span> <span class="faint num">${mmss(r[0] - B.zero)}</span></td>`;
  const html = names.length ? `<div class="scroll"><table><thead><tr><th>last answer by ${mmss(B.t - B.zero)}</th><th>pilot’s own game</th><th>server</th></tr></thead><tbody>${names.map(k => `<tr><td>${esc(k)}</td>${cell(a.get(k))}${cell(b.get(k))}</tr>`).join('')}</tbody></table></div>` : '<p class="quiet">Nobody wanted to fire yet.</p>';
  if (box.dataset.was !== html) { box.innerHTML = html; box.dataset.was = html; }
}
function seenChart() {
  const [from, to] = E.span = stay(), d = E.d, w = 1000, long = Math.max(1, to - from), n = Math.round(Math.min(250, Math.max(20, long / 2))), bin = t => Math.min(n - 1, Math.max(0, Math.floor((t - from) / long * n)));
  const rows = [Array(n).fill(null), Array(n).fill(null), Array(n).fill(null), Array(n).fill(null)], up = (i, t, v) => { if (v == null || t < from || t > to) return; const b = bin(t); rows[i][b] = Math.max(rows[i][b] ?? 0, v); };
  d.ships.forEach(s => s.rows.forEach(r => up(s.own ? 1 : 0, r[0], r[7]))); d.server.forEach(r => up(2, r[0], Math.max(r[1], r[2]))); d.line.forEach(r => up(3, r[0], r[1]));
  E.bins = rows;
  const part = (top, h, name, unit, least, sets) => {
    const most = Math.max(least, ...sets.flatMap(([i]) => rows[i].map(v => v ?? 0))), y = v => top + h - v / most * (h - 16), x = i => (i + .5) / n * w;
    const path = ([i, c]) => { let out = '', on = false; rows[i].forEach((v, k) => { if (v == null) { on = false; return; } out += `${on ? 'L' : 'M'}${x(k).toFixed(1)},${y(v).toFixed(1)}${on ? '' : 'h.1'}`; on = true; }); return `<path d="${out}" fill="none" stroke="${c}" stroke-width="2" stroke-linejoin="round" vector-effect="non-scaling-stroke"/>`; };
    return `<g>${[...d.holes, ...d.between].filter(([a, b]) => b > from && a < to).map(([a, b]) => `<rect x="${(a - from) / long * w}" width="${Math.max(1, (b - a) / long * w)}" y="${top + 16}" height="${h - 16}" class="hole"/>`).join('')}<line x1="0" x2="${w}" y1="${top + h}" y2="${top + h}" stroke="var(--line)"/>${sets.map(path).join('')}</g>`;
  };
  const top = (i, least) => Math.max(least, ...i.flatMap(k => rows[k].map(v => v ?? 0))), label = (y, t) => `<span style="top:${y}px">${t}</span>`;
  return `<svg viewBox="0 0 ${w} 230" preserveAspectRatio="none" role="img" aria-label="over the flight: units apart, the server’s longest wait, the line’s longest answer">${part(0, 100, '', '', 2, [[0, HUE[0]], [1, HUE[1]]])}${part(106, 56, '', '', 100, [[2, 'var(--ink2)']])}${part(168, 56, '', '', 100, [[3, 'var(--ink2)']])}<line id="bscur" y1="0" y2="230" stroke="var(--ink)" vector-effect="non-scaling-stroke"/></svg>
    ${label(0, `units apart, up to ${units(top([0, 1], 2))}`)}<span class="when">${mmss(from - B.zero)} to ${mmss(to - B.zero)}</span>${label(106, `server’s longest wait, up to ${secs(top([2], 100))}`)}${label(168, `line’s longest answer, up to ${secs(top([3], 100))}`)}<output id="bstip" hidden></output>`;
}
function seenWords() {          // with the clock of the replay, four times a second
  if (E.d?.fire) fireNow();
  const say = $('#bsnow'), cur = $('#bscur'); if (!say || !E.d) return;
  const [from, to] = E.span, x = 1000 * (B.t - from) / Math.max(1, to - from); cur.style.display = x < 0 || x > 1000 ? 'none' : ''; cur.setAttribute('x1', x); cur.setAttribute('x2', x);
  const hole = E.d.holes.some(([a, b]) => B.t >= a && B.t <= b), rest = E.d.between.some(([a, b]) => B.t >= a && B.t <= b + 1), at_ = E.d.ships.map(s => [s, seenAt(s, B.t)]).filter(q => q[1]?.far != null), far = at_.filter(q => !q[0].own).sort((a, b) => b[1].far - a[1].far)[0], own = at_.find(q => q[0].own);
  const text = `<b>Now:</b> ${hole ? 'not on record' : rest ? 'between two rounds' : [far && `${esc(shipName(byKey(far[0].key) || far[0]))} is ${units(far[1].far)} units from where it is seen`, own && `own ship ${units(own[1].far)} units from the pilot’s place to the server’s`].filter(Boolean).join(', ') || 'nothing to compare'}. ${slowWords(slowNow(B.t)).replace(/^t/, 'T')}.`;
  if (say.dataset.was !== text) { say.innerHTML = text; say.dataset.was = text; }
}
function seenHands(box) {
  $('#bby').onchange = e => seenBy(e.target.value === '' ? null : +e.target.value);
  const place = e => { const c = e.target.closest('#bschart'); if (!c) return null; const r = c.getBoundingClientRect(); return [c, Math.max(0, Math.min(1, (e.clientX - r.left) / r.width))]; };
  const go = t => { B.live = false; B.play = false; B.t = Math.max(B.start, Math.min(B.end, t)); B.cards = 0; };
  const pane = box.querySelector('#bseen');
  pane.onclick = e => { const b = e.target.closest('[data-at]'); if (b) { go(+b.dataset.at); if (b.dataset.s && byKey(+b.dataset.s)) { B.follow = +b.dataset.s; B.zoom = Math.max(B.zoom, 4); } $('#stage').scrollIntoView({block: 'nearest', behavior: still() ? 'auto' : 'smooth'}); return; } const p = place(e); if (p) go(E.span[0] + p[1] * (E.span[1] - E.span[0])); };
  pane.onpointermove = e => { const p = place(e), tip = $('#bstip'); if (!tip) return; tip.hidden = !p; if (!p) return; const n = E.bins[0].length, i = Math.min(n - 1, Math.floor(p[1] * n)), v = E.bins.map(r => r[i]), u = x => x == null ? '–' : units(x), m = x => x == null ? '–' : secs(x);
    tip.textContent = `${mmss(E.span[0] - B.zero + p[1] * (E.span[1] - E.span[0]))} · others ${u(v[0])}, own ${u(v[1])} units · server ${m(v[2])} · line ${m(v[3])}`; tip.style.left = Math.min(72, 100 * p[1]) + '%'; };
  pane.onpointerleave = () => { const t = $('#bstip'); if (t) t.hidden = true; };
}
