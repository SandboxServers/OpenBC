'use strict';
/* The frame of the designs. Each is one script and one style sheet in this folder: it dresses
   every page, and draws the front page in its own way from digest(). What it draws opens the
   sheet, which holds the same panels and buttons as the plain page, so nothing is lost in any
   design. README.md, "Designs". */
const DESIGNS = [['cockpit', 'Cockpit'], ['poster', 'Poster'], ['departures', 'Departures'], ['courier', 'The Courier'], ['orrery', 'Orrery'], ['reef', 'Reef'], ['arcana', 'Arcana'], ['studio', 'Studio'], ['dauntless', 'USS Dauntless']];
const Design = {
  id: 'cockpit', made: {}, scene: null, on: false,
  // A scene that has `on` and `off` keeps a frame round every page; `page` and `sync` are app.js's draw().
  take(scene) { this.scene = scene; scene.on?.(); shown = null; draw(); },
  add(id, scene) { this.made[id] = scene; if (this.id === id) this.take(scene); },
  pick(id) {
    if (!DESIGNS.some(d => d[0] === id)) id = 'cockpit';
    if (id === this.id && this.scene) return;
    this.leave(); this.scene?.off?.(); this.id = id; this.scene = null; shown = null;
    try { localStorage.setItem('design', id); } catch { /* a private window: not kept */ }
    document.documentElement.dataset.design = id;
    document.querySelectorAll('.of-design').forEach(e => e.remove());
    if (id === 'cockpit') { draw(); return; }
    const css = document.createElement('link');
    css.className = 'of-design'; css.rel = 'stylesheet'; css.href = `designs/${id}.css`;
    css.onload = () => {
      if (this.id !== id) return;
      if (this.made[id]) { this.take(this.made[id]); return; }
      const js = document.createElement('script');
      js.src = `designs/${id}.js`; js.className = 'of-design'; document.head.append(js);
    };
    css.onerror = () => { if (this.id === id) this.pick('cockpit'); };
    document.head.append(css);
  },
  leave() { if (this.on) { this.scene?.stop?.(); this.on = false; $('#view').className = ''; $('#view').innerHTML = ''; } },
  // The front page of a design: made once, then told what is new.
  draw() {
    if (!this.scene?.mount || view() !== 'now') { this.leave(); return false; }
    const root = $('#view');
    if (!this.on) { root.innerHTML = ''; root.className = 'scene ' + this.id; this.on = true; shown = null; this.scene.mount(root); }
    this.scene.update(digest(), root);
    return true;
  },
};
// A number for a name that is the same every time: 0 to 1.
function hash(text, salt = 0) {
  let h = 2166136261 ^ salt;
  for (const c of String(text)) h = Math.imul(h ^ c.charCodeAt(0), 16777619);
  h ^= h >>> 15; h = Math.imul(h, 2246822507); h ^= h >>> 13;
  return (h >>> 0) / 4294967296;
}
const WORDS = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const word = n => WORDS[n] ?? String(n);
const upper = t => t.charAt(0).toUpperCase() + t.slice(1);
const shortOf = name => String(name || '').replace('OpenBC ', '');

/* What every design draws from: the state in plain terms, nothing made up. A number that is
   not known is null. */
function digest() {
  const all = jobs(), f = S.flights, r = S.records, live = (S.pulls?.pulls || []);
  const fly = all.filter(j => j.state === 'run').map(j => ({
    key: j.q.id + ':' + j.name, name: j.name, scene: j.scene, original: j.server === 'stock', about: j.about || '',
    who: shortOf(j.q.session || j.q.owner), machine: !j.machine || j.machine === 'this-pc' ? 'here' : j.machine, elapsed: j.elapsed, typical: j.typical,
    began: now() - j.elapsed, part: Math.min(1, j.elapsed / (j.typical || 1)), over: j.elapsed > Math.max(3 * j.typical, 600),
  })).sort((a, b) => b.part - a.part);
  const waiting = all.filter(j => j.state === 'wait').map(j => ({name: j.name, scene: j.scene, original: j.server === 'stock',
    who: shortOf(j.q.session || j.q.owner), key: j.q.id + ':' + j.name}));
  const silent = new Set(S.alarms.filter(a => a.key.startsWith('silent:')).map(a => a.key.slice(7)));
  const sessions = (S.sessions || []).map(s => {
    const mine = fly.filter(j => j.who === s.short), state = silent.has(s.name) ? 'stuck' : s.status === 'waiting' || s.for_owner ? 'waiting'
      : s.status === 'busy' || s.status === 'shell' ? 'working' : s.status;
    return {key: 's:' + s.name, name: s.short, state, long: s.status === 'shell', says: me.signed_in ? nowText(s) : '', last: s.last,
      activity: s.activity || [], recent: (s.activity || []).slice(-6).reduce((a, b) => a + b, 0), flying: mine.length, flights: mine,
      waits: me.signed_in ? (s.file?.waits || []) : [], model: s.model || '', started: s.started};
  }).sort((a, b) => a.name.localeCompare(b.name));
  const alarms = S.alarms.map(a => ({...a, sheet: 'al:' + a.key}));
  const hours = f?.on_record ? f.per_hour : [];
  const machines = (S.farm?.machines || []).map(m => ({key: 'm:' + m.name, name: m.name === 'this-pc' ? 'here' : m.name, seats: m.slots || 0, flying: m.flying,
    lost: now() - m.heard > 180, heard: m.heard, paused: !!(m.paused || m.by_hand), campaign: !!m.campaign?.live, day: m.done_day || 0, failed: m.failed_day || 0}));
  return {
    now: now(), starting: S.starting, alarms, you: alarms.filter(a => a.kind === 'you'), broken: alarms.filter(a => a.kind === 'broken'), watch: alarms.filter(a => a.kind === 'watch'),
    sessions, working: sessions.filter(s => s.state === 'working').length, fly, waiting, machines, slots: f?.slots || {},
    recent: (f?.recent || []).map(x => ({key: x.folder + '/' + x.name, name: x.name, scene: x.scene || x.name.replace(/^[^-]*-/, '').replace(/-(ours|stock).*$/, ''), original: /-stock/.test(x.name), end: x.end, seconds: x.seconds, bad: x.bad})),
    hours, hour: hours.length ? hours[hours.length - 1][0] + hours[hours.length - 1][1] : null, day: hours.length ? hours.reduce((n, h) => n + h[0] + h[1], 0) : null, broke: hours.length ? hours.reduce((n, h) => n + h[1], 0) : null,
    closed: r?.closed ?? null, checks: r?.checks ?? null, milestones: r?.milestones || [], history: r?.history || [],
    differences: Object.fromEntries(STAGES.map(([k]) => [k, r ? staged(k).length : null])),
    pulls: live.filter(p => p.state === 'open'), merged: live.filter(p => p.merged).sort((a, b) => b.merged.localeCompare(a.merged)),
    events: events.filter(e => e.kind !== 'report'), away, host: S.host || {}, campaign: (S.scoreboard?.sessions || []), causes, battle: lastBattle(),
  };
}
// The battle to speak of: one that is on, or the last that was. Null when none is known.
function lastBattle() {
  const b = S.battles, live = b?.runs.find(r => r.live), r = live || b?.runs.find(x => x.run === b.report?.run);
  return r ? {run: r.run, live: !!live, original: r.server !== 'ours', hits: r.hits, lost: r.lost, shots: r.shots, ships: r.ships, last: r.last,
    findings: r.run === b.report?.run ? b.report.findings.map(f => f[0]) : [], classes: r.run === b.report?.run ? b.report.classes : []} : null;
}
const battleWord = b => !b ? '' : `${b.live ? 'a battle is on' : 'last battle'}: ${b.hits == null ? `${b.ships ?? 'some'} ships` : `${plural(b.hits, 'hit')}, ${b.lost ? plural(b.lost, 'ship') + ' lost' : 'no ship lost'}`}`;
// One sentence for how things stand.
function gist(d) {
  if (d.starting.length) return 'Still waking up.';
  if (d.you.length) return `${upper(word(d.you.length))} thing${d.you.length > 1 ? 's' : ''} wait${d.you.length > 1 ? '' : 's'} for you.`;
  if (d.broken.length) return `${upper(word(d.broken.length))} thing${d.broken.length > 1 ? 's are' : ' is'} broken.`;
  return 'All is well.';
}

/* ---------- the sheet: any thing's own panel, over whatever design is on ---------- */
let sheetKey = null, sheetHtml = '';
const SHEETS = {
  need: ['', () => needPanel(true)], since: ['', () => sincePanel() + wrongPanel()], air: ['tests', () => airPanel()], cap: ['fleet', () => capPanel()],
  battle: ['battle', () => pulsePanel(true)],
  sess: ['sessions', () => sessionPanel()], prog: ['progress', () => progressPanel()], code: ['code', () => codePanel()], log: ['log', () => logPanel(30)],
};
const opened = html => html.replace('<details ', '<details open ');
function sheetBody(key) {
  if (SHEETS[key]) return SHEETS[key];
  if (key.startsWith('al:')) { const a = S.alarms.find(x => 'al:' + x.key === key); return [a?.view || '', () => { const b = S.alarms.find(x => 'al:' + x.key === key); return `<section>${b ? opened(alarmRow(b)) : '<p class="quiet">This is over.</p>'}</section>`; }]; }
  if (key.startsWith('s:')) return ['sessions', () => { const s = (S.sessions || []).find(x => 's:' + x.name === key); return `<section>${s ? opened(sessionRow(s)) : '<p class="quiet">This session has gone.</p>'}</section>`; }];
  if (key.startsWith('fl:')) return ['tests', () => { const j = digest().fly.find(x => 'fl:' + x.key === key); return `<section>${j ? `<h2><span>${esc(j.scene)} on ${j.original ? 'the original' : 'our server'}</span></h2><p>${esc(j.about) || 'No description on record.'}</p><dl class="setup"><dt>flown by</dt><dd>${esc(j.who)}</dd><dt>where</dt><dd>${esc(j.machine)}</dd><dt>in the air</dt><dd>${dur(j.elapsed)}, usually ${dur(j.typical)}</dd><dt>flight</dt><dd>${esc(j.name)}</dd></dl>` : '<p class="quiet">This flight has ended.</p>'}</section>`; }];
  if (key.startsWith('m:')) return ['fleet', () => capPanel()];
  return ['', () => ''];
}
function sheet(key) {
  sheetKey = key; sheetHtml = '';
  const d = $('#sheet');
  $('#sheetgo').innerHTML = '';
  sheetDraw(true);
  if (!d.open) d.showModal();
  d.scrollTop = 0;
}
function sheetDraw(first) {
  if (!sheetKey || !S) return;
  const [to, body] = sheetBody(sheetKey), html = body(), bare = html.replace(/(data-t="[^"]*">)[^<]*/g, '$1');
  if (bare === sheetHtml) return;
  const box = $('#sheetbody'), open = new Set([...box.querySelectorAll('details[open]')].map(x => x.dataset.k)), focus = document.activeElement?.dataset?.f;
  box.innerHTML = html; sheetHtml = bare;
  if (!first) box.querySelectorAll('details').forEach(x => { x.open = open.has(x.dataset.k); });
  if (focus) [...box.querySelectorAll('[data-f]')].find(e => e.dataset.f === focus)?.focus();
  if (first && to) $('#sheetgo').innerHTML = `<a href="#${to}">the whole ${esc((VIEWS.find(v => v[0] === to) || ['', to])[1])} page</a>`;
}
document.addEventListener('click', e => {
  const o = e.target.closest('[data-open]');
  if (o) { e.preventDefault(); sheet(o.dataset.open); return; }
  if (e.target.id === 'sheet' || e.target.closest('#sheetshut') || e.target.closest('#sheet a[href^="#"]')) $('#sheet').close();
});
$('#sheet').addEventListener('close', () => { sheetKey = null; });
// What opens a sheet and is no button of its own (a card, a fish) answers to the keyboard too.
document.addEventListener('keydown', e => {
  const o = (e.key === 'Enter' || e.key === ' ') && e.target.closest?.('[data-open]');
  if (o && o.tagName !== 'BUTTON') { e.preventDefault(); sheet(o.dataset.open); }
});
const opens = (key, label) => `data-open="${esc(key)}" data-f="${esc('o:' + key)}" tabindex="0" role="button"${label ? ` aria-label="${esc(label)}"` : ''}`;

/* Rows that stay the same elements while their contents change, so that they can move. */
function keyed(box, list, make, change) {
  const have = new Map([...box.children].filter(e => e.dataset.key).map(e => [e.dataset.key, e]));
  list.forEach((x, i) => {
    let e = have.get(x.key);
    if (!e) { e = make(x); e.dataset.key = x.key; }
    have.delete(x.key); change?.(e, x, i);
    if (box.children[i] !== e) box.insertBefore(e, box.children[i] || null);
  });
  have.forEach(e => e.remove());
}
const node = html => { const t = document.createElement('template'); t.innerHTML = html.trim(); return t.content.firstElementChild; };
// A loop for what moves: at most 30 pictures a second, none while the page is hidden, one when motion is unwanted.
function loop(paint) {
  let id = 0, last = 0, dead = false;
  const step = t => {
    if (dead) return;
    if (t - last > 32 && !document.hidden) { paint(t / 1000, Math.min(.1, (t - last) / 1000)); last = t; }
    if (!still()) id = requestAnimationFrame(step);
  };
  id = requestAnimationFrame(step);
  return {stop() { dead = true; cancelAnimationFrame(id); }, once() { if (still()) requestAnimationFrame(t => { if (!dead) paint(t / 1000, 0); }); }};
}

/* ---------- the picker ---------- */
function designPicker() {
  const p = $('#design');
  p.innerHTML = DESIGNS.map(([id, label]) => `<option value="${id}">${esc(label)}</option>`).join('');
  let kept = new URLSearchParams(location.search).get('design');
  try { kept ||= localStorage.getItem('design'); } catch { /* not kept */ }
  p.onchange = () => Design.pick(p.value);
  Design.pick(kept || 'cockpit'); p.value = Design.id;
}
document.addEventListener('keydown', e => {
  if (e.key.toLowerCase() !== 'd' || e.ctrlKey || e.metaKey || e.altKey || /INPUT|TEXTAREA|SELECT/.test(e.target.tagName) || document.querySelector('dialog[open]')) return;
  const i = DESIGNS.findIndex(d => d[0] === Design.id), n = DESIGNS.length;
  Design.pick(DESIGNS[(i + (e.shiftKey ? n - 1 : 1)) % n][0]); $('#design').value = Design.id;
});
designPicker();
