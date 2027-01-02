'use strict';
// Every value from the server goes through esc(); sessions write free text.
const $ = s => document.querySelector(s);
const esc = v => String(v ?? '').replace(/[&<>"']/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'}[c]));
const upper1 = t => t[0].toUpperCase() + t.slice(1);
const still = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
const plural = (n, one, many) => `${n} ${n === 1 ? one : many || one + 's'}`;
const VIEWS = [['now', 'Now'], ['sessions', 'Sessions'], ['tests', 'Tests'], ['battle', 'Battles'], ['fleet', 'Fleet'], ['campaign', 'Campaign'], ['code', 'Code'],
  ['builds', 'Builds'], ['progress', 'Progress'], ['log', 'Log'], ['telemetry', 'Telemetry', 'fleet'],
  ['ships', 'Ships'], ['differences', 'Differences'], ['events', 'Activity']];     // a third word: no tab of its own, opened from that one
let shown = null, S = null, me = {signed_in: false}, skew = 0, got = 0, events = [], series = null, stageShown = 'seen';

const now = () => Date.now() / 1000 + skew;
function dur(s) {
  s = Math.max(0, Math.round(s));
  if (s < 90) return s + ' s';
  if (s < 5400) return Math.round(s / 60) + ' min';
  if (s < 172800) return (s / 3600).toFixed(1) + ' h';
  return Math.floor(s / 86400) + ' d';
}
const ago = t => t ? dur(now() - t) : '–';
const age = t => `<span class="num" data-t="${t || 0}">${ago(t)}</span>`;
const clock = t => new Date(t * 1000).toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'});
// "#progress/M4/…" is the progress view, opened that far (dolls.js).
const view = () => { const v = location.hash.slice(1).split('/')[0]; return VIEWS.some(x => x[0] === v) ? v : 'now'; };

// A panel names its source and how old that is.
function panel(cls, title, source, body) {
  let a = '';
  const s = source && S.sources[source];
  if (s) {
    const old = now() - s.at;
    a = !s.at ? '<span class="age stale">not read yet</span>'
      : `<span class="age${s.error || old > s.stale ? ' stale' : ''}">${s.error ? 'CANNOT READ · ' : old > s.stale ? 'STALE · ' : ''}${ago(s.at)} old</span>`;
  }
  return `<section class="${cls}"><h2><span>${title}</span>${a}</h2>${body}</section>`;
}
// How old a source is, for a line that comes from another than its panel's.
const oldOf = source => { const s = S.sources[source], old = s && now() - s.at; return !s || !s.at ? '' : `<span class="num ${s.error || old > s.stale ? 'warn' : 'faint'}">${s.error ? 'cannot read · ' : old > s.stale ? 'stale · ' : ''}${ago(s.at)} old</span>`; };
const det = (key, cls, summary, body) => `<details class="${esc(cls)}" data-k="${esc(key)}"><summary data-f="${esc(key)}">${summary}</summary><div class="body">${body}</div></details>`;
const HERE = () => me.public ? 'the main computer' : 'this PC';
// What only stays at home is left out of the public page, not announced there.
const signText = what => me.public ? '' : `<p class="quiet">Sign in to read ${what}.</p>`;
const btn = (label, action, args, ask, cls) => me.signed_in
  ? `<button type="button" class="${cls || ''}" data-f="${esc(action + JSON.stringify(args))}" data-act="${esc(JSON.stringify([action, args, ask || '']))}">${esc(label)}</button>` : '';

/* ---------- what needs you ---------- */
const KIND = {you: '◆ YOU', broken: '▲ BROKEN', watch: '○ watch'};
function alarmRow(a) {
  let body = `<div class="full dim">${esc(a.detail)}</div>`;
  if (a.key.startsWith('decision:')) {
    const d = S.decisions.open.find(x => 'decision:' + x.id === a.key);
    if (d && me.signed_in) {
      const options = String(d.options || '').split('/').map(x => x.trim()).filter(Boolean);
      body = `<div class="full">${esc(d.question)}</div><div class="dim">recommended: ${esc(d.recommendation)} · asked by ${esc(d['who asks'])} · holds up: ${esc(d['holds up'])}</div>
        <div class="opts">${options.map(o => btn(o, 'decision_note', {id: d.id, answer: o}, `Note "${o}" as your answer to ${d.id}? The coordinator takes it over.`)).join('')}
        <button type="button" data-own="${esc(d.id)}">other answer…</button></div>`;
    }
  }
  return det('al:' + a.key, `alarm ${a.kind}`, `<span class="k">${KIND[a.kind]}</span><span class="t ${a.kind === 'you' ? '' : 'two'}">${esc(a.title)}${a.key.startsWith('decision:') && me.signed_in ? ' <span class="tag">open to answer</span>' : ''}</span><span class="dim since">${a.since ? age(a.since) : ''}</span>`, body);
}
// Several flights that run too long are one thing to look at.
function grouped(list) {
  const slow = list.filter(a => a.key.startsWith('stuck:'));
  if (slow.length < 2) return list.map(alarmRow).join('');
  const at = list.indexOf(slow[0]), rest = list.filter(a => !slow.includes(a));
  return rest.slice(0, at).map(alarmRow).join('') + det('al:slow', 'alarm broken', `<span class="k">${KIND.broken}</span><span class="t">${slow.length} flights run far too long</span><span class="dim since">${age(Math.min(...slow.map(a => a.since)))}</span>`, slow.map(alarmRow).join('')) + rest.slice(at).map(alarmRow).join('');
}
function needPanel(all) {
  const list = S.alarms.filter(a => all || a.kind !== 'watch'), watch = S.alarms.filter(a => a.kind === 'watch');
  let body = grouped(list) || '<p class="quiet">Nothing needs you, and nothing is broken.</p>';
  if (!all && watch.length) body += det('watch', 'alarm watch', `<span class="k">○ watch</span><span class="t">${watch.length} thing${watch.length > 1 ? 's' : ''} worth a look</span><span></span>`, watch.map(alarmRow).join(''));
  const noted = (S.decisions?.open || []).filter(d => d.note);
  if (noted.length) body += noted.map(d => `<p class="quiet">✓ ${esc(d.id)}: you answered “${esc(d.note.answer)}”, not yet taken over</p>`).join('');
  return panel('p-need', me.public ? 'Broken or worth a look' : 'Needs you', 'decisions', body);
}

/* ---------- capacity: who flies, what waits, why a seat is empty ---------- */
function cells(on, of, camp) {
  let h = '';
  for (let i = 0; i < Math.max(of || 0, on); i++) h += `<i class="${i < on ? 'on' : ''}"></i>`;
  return `<span class="cells" role="img" aria-label="${on} of ${of} busy${camp ? ', and a campaign session' : ''}">${h}${camp ? '<i class="camp" title="campaign session"></i>' : ''}</span>`;
}
const jobs = () => S.flights ? S.flights.queues.flatMap(q => q.jobs.map(j => ({...j, q}))) : [];
function spark(values, cls, label, bad) {
  const max = Math.max(1, ...values.map((v, i) => v + (bad ? bad[i] : 0))), w = values.length;
  let h = '';
  values.forEach((v, i) => {
    const b = bad ? bad[i] : 0;
    const hv = v ? Math.max(2, (bad ? v / max : Math.sqrt(v / max)) * 21) : 0, hb = b ? Math.max(2, b / max * 21) : 0;
    if (hv) h += `<rect class="${cls}" x="${i}" y="${22 - hv}" width=".82" height="${hv}"/>`;
    if (hb) h += `<rect class="r" x="${i}" y="${Math.max(0, 22 - hv - hb - 1)}" width=".82" height="${hb}"/>`;
  });
  return `<svg class="spark" viewBox="0 0 ${w} 22" preserveAspectRatio="none" role="img" aria-label="${esc(label)}"><line x1="0" x2="${w}" y1="21.8" y2="21.8" vector-effect="non-scaling-stroke"/>${h}</svg>`;
}
// The fights in the air and the seats of a machine. This PC's are its flights of the queues, those flown without the
// scheduler too. What a machine has beyond its seats waits there and is next.
function seatsOf(m) {
  const s = m.name === 'this-pc' && S.flights?.slots, mine = s ? jobs().filter(j => j.machine === 'this-pc') : [], fly = mine.filter(j => j.state === 'run'), late = jobs().filter(j => j.state === 'late' && j.machine === m.name).length;
  const on = s ? fly.length : Math.max(0, (m.flying || 0) - late), next = s ? mine.filter(j => j.note === 'next there').length : m.next || 0, drawn = fly.filter(j => j.kind === 'drawn').length;
  // Elsewhere the drawn ones have seats of their own beside the others.
  if (!s && m.drawn && (m.drawn.of || m.drawn.on)) { const rest = Math.max(0, on - m.drawn.on); return {...seatsMore(m, next, 0, late), on: rest, of: Math.max(rest, m.slots ?? 0), drawn: m.drawn}; }
  return {on, of: Math.max(on, m.slots ?? (s ? s.drawn.limit + s.undrawn.limit : 0)), ...seatsMore(m, next, drawn, late)};
}
function seatsMore(m, next, drawn, late) {
  return {more: [drawn && `${drawn} of them drawn`, next && `${next} next`, m.home && `${m.home} ended, recording on its way`, late && `${late} should be over`].filter(Boolean).join(', ')};
}
// The seats as cells: those without a picture, then the drawn ones with their word.
function seatCells(h, camp) {
  const plain = h.of || !h.drawn ? `${cells(h.on, h.of, camp)} <span class="num dim">${h.on}/${h.of ?? '?'}</span>` : camp ? cells(0, 0, camp) : '';
  return plain + (h.drawn ? ` ${cells(h.drawn.on, h.drawn.of ?? h.drawn.on)} <span class="num dim">${h.drawn.on}/${h.drawn.of ?? '?'} drawn</span>` : '');
}
// Drawn seats that stand free while drawn fights wait: a hint, as few machines can draw.
function drawnHint() {
  const free = (S.farm?.machines || []).filter(m => now() - m.heard < 180 && m.drawn?.of > m.drawn?.on), wait = jobs().filter(j => j.kind === 'drawn' && j.state === 'wait' && j.note !== 'next there').length;
  if (!free.length || !wait || staleFarm()) return '';
  const n = free.reduce((a, m) => a + m.drawn.of - m.drawn.on, 0);
  return `<p class="note">${plural(n, 'drawn seat stands', 'drawn seats stand')} free (${free.map(m => esc(m.name) + (m.by_hand || m.paused ? ', paused' : '')).join('; ')}) while ${plural(wait, 'drawn flight waits', 'drawn flights wait')}.</p>`;
}
// How old the farm's figures are, when the scheduler has stopped writing them (alarms.py says the same). 0: they are fresh.
const staleFarm = () => S.farm?.written && now() - S.farm.written > 120 ? now() - S.farm.written : 0;
const staleLine = () => staleFarm() ? `<p class="bad">▲ The figures of the test machines stand still: they are ${dur(staleFarm())} old. Flights may go on.</p>` : '';
// Seconds since any machine was heard, when all are silent though the scheduler runs (alarms.py says the same).
// Off on purpose: paused by hand, lent to no one, and nothing of ours still flies there (alarms.py says the same).
const isOff = m => !!m.by_hand && !m.by_hand.only && !m.flying && !m.campaign.live;
const heldWord = m => m.by_hand.only ? 'lent for one piece of work' : isOff(m) ? 'off on purpose' : 'takes nothing new, finishes what flies';
const silentFarm = () => { const l = (S.farm?.machines || []).filter(m => !isOff(m)).map(m => now() - m.heard); return l.length > 1 && Math.min(...l) > 120 && now() - S.farm.written < 120 ? Math.min(...l) : 0; };
// A total by how the fights are flown, a line each. What nobody said is a line of its own, so that they add up.
const modTag = x => x.modded ? ' <span class="warn">modded</span>' : '';
const kindLines = by => !by ? '' : ['drawn', 'headless', 'accelerated', ''].filter(k => k || by[k]).map(k => `<span class="kind"><i class="num">${by[k] || 0}</i> ${k || 'not known'}</span>`).join('');
// Waiting fights that no machine takes as things are, by cause; the scheduler's own words are folded below.
const STUCK = [[/^waits: /, 'waiting for proof that their scene comes out the same without a picture'], [/^only .* could take it/, 'waiting for a machine that is paused or silent'],
  [/^(no machine takes it|for .* not joined)/, 'no machine takes them as things are', 'bad'], [/^/, 'held back']];
// Fights refused when handed in will never fly, so they are told apart from what waits.
function stuckLines(all) {
  const refused = s => /^refused: /.test(s.why), list = all.filter(s => !refused(s));
  const n = l => l.reduce((sum, s) => sum + s.jobs, 0), why = {};
  for (const s of all) (why[s.why] ||= []).push(s);
  const causes = (keep, line) => Object.entries(why).filter(([, l]) => keep(l[0])).map(([w, l]) => `<p class="dim">${line(w)}: ${l.map(s => `${esc(s.jobs)} of ${esc(s.owner)}`).join(', ')}</p>`).join('');
  const gone = n(all.filter(refused));
  const told = gone ? det('cap-refused', 'note', `<span class="bad">${gone} fight${gone === 1 ? ' was' : 's were'} refused and will not fly</span>`, causes(refused, w => esc(w.replace(/^refused: /, '')))) : '';
  if (!list.length) return told;
  const by = STUCK.map(() => []);
  for (const s of list) by[STUCK.findIndex(k => k[0].test(s.why))].push(s);
  return told + det('cap-stuck', 'note', `${n(list)} waiting fight${n(list) === 1 ? '' : 's'} can't start right now`, by.map((l, i) => l.length ? `<p class="${STUCK[i][2] || ''}"><b class="num">${n(l)}</b> ${STUCK[i][1]}</p>` : '').join('')
    + causes(s => !refused(s), esc));
}
// A flight that has ended is not flying, though its recording may take its time to get here.
const ON_WAY = {packing: 'its recording is being collected', waiting: 'its recording waits to be sent', sending: 'its recording is being sent', held: 'its recording is stuck'};
const homeOf = j => j.state === 'late' ? 'should be over: its machine doesn’t say whether it still flies' : `ended, ${j.stuck && j.stage !== 'held' ? ON_WAY[j.stage] + ', and seems stuck' : ON_WAY[j.stage]}${j.part == null ? '' : `, ${Math.floor(100 * j.part)} % there`}${j.here == null ? '' : `, for ${dur(j.here)}`}`;
const homeLines = () => {
  const l = jobs().filter(j => j.state === 'home' || j.state === 'late');
  return l.length ? det('cap-home', 'note', `${plural(l.length, 'flight')} ended or overdue, recording not here yet`, l.map(j => `<div class="row"><span class="grow">${j.state === 'late' || j.stuck ? '<span class="warn">▲ </span>' : ''}${esc(j.scene)} <span class="faint">${j.server === 'stock' ? 'original' : 'ours'}</span>${modTag(j)} <span class="dim">${esc(j.machine || '')} · ${homeOf(j)}</span></span><span class="num dim">${dur(j.elapsed)}</span></div>`).join('')) : '';
};
function capPanel() {
  const f = S.flights;
  if (!f) return panel('p-cap', 'Test capacity', 'flights', '<p class="quiet">Not read yet.</p>');
  const all = jobs(), flying = all.filter(j => j.state === 'run').length, queued = all.filter(j => j.state === 'wait'), after = all.filter(j => j.state === 'home' || j.state === 'late').length;
  const hour = f.per_hour[f.per_hour.length - 1], day = f.per_hour.reduce((n, h) => n + h[0], 0), broke = f.per_hour.reduce((n, h) => n + h[1], 0);
  const waits = {}; for (const j of queued) waits[j.kind || ''] = (waits[j.kind || ''] || 0) + 1;
  let body = `<div class="sum kinds"><div class="stat"><b class="num">${flying}</b><span>flying</span></div>${after ? `<div class="stat"><b class="num">${after}</b><span>ended or overdue, recording not here</span></div>` : ''}<div class="stat"><b class="num">${queued.length}</b><span>waiting</span>${kindLines(waits)}</div>
    <div class="stat"><b class="num">${f.on_record ? hour[0] : '–'}</b><span>ended, last hour</span>${f.on_record ? kindLines(f.hour_kinds) : ''}</div><div class="stat" style="flex:1;min-width:120px">${spark(f.per_hour.map(h => h[0]), 'g', `flights ended per hour over 24 hours: ${day} good, ${broke} broken`, f.per_hour.map(h => h[1]))}<span>${f.on_record ? `${day} in 24 h, ${broke ? `<span class="${broke * 10 > day ? 'bad' : ''}">${broke} broke</span>` : 'none broke'}` : 'recordings not read yet'}</span></div></div>`;
  // One line a seat group. "Nothing is queued" is said once for all, not on every line.
  const row = (name, h, camp, why) => `<div class="cap"><span class="one" title="${esc(name)}">${esc(name)}</span><span class="seats">${seatCells(h, camp)}</span>${why ? `<span class="why dim">${why}</span>` : ''}</div>`;
  const idle = [], away = [];
  body += staleLine();
  if (silentFarm()) body += `<p class="bad">▲ The scheduler hands out nothing: no machine has had an answer for ${dur(silentFarm())}.</p>`;
  if (!S.farm?.machines.some(m => m.name === 'this-pc')) { const h = seatsOf({name: 'this-pc'}); if (h.on || !S.farm) body += row('here', h, false, h.more); }
  for (const m of S.farm?.machines || []) {
    if (silentFarm()) break;
    const h = seatsOf(m), lost = !staleFarm() && !isOff(m) && now() - m.heard > 180, camp = m.campaign.live;
    if (isOff(m)) { away.push(m.name); continue; }
    if (!lost && !h.of && !h.drawn && !camp) continue;
    let why = lost ? `<span class="bad">▲ not heard from for ${ago(m.heard)}</span>` : m.by_hand ? `‖ ${heldWord(m)}` : m.paused ? `<span class="warn">‖ ${esc(m.paused)}</span>`
      : h.on >= h.of && !(h.drawn?.of > h.drawn?.on) ? '' : esc(m.waits || '');
    if (why === 'nothing is queued') { idle.push(m.name); why = ''; }
    if (!lost) why = [h.more, why].filter(Boolean).join(' · ');
    const name = m.name === 'this-pc' ? 'here' : m.name;
    body += lost ? `<div class="cap"><span class="one bad">${esc(name)}</span><span class="bad">▲ lost, ${h.of + (h.drawn?.of || 0)} seats</span><span class="why">${why}</span></div>` : row(name, h, camp, why);
  }
  body += homeLines();
  if (S.campaign?.held) body += `<p class="note warn">‖ The pairs campaign is held, so it queues nothing here. ${btn('release', 'pairs_campaign', {on: true})}</p>`;
  const mods = [[all.filter(j => j.state === 'run' && j.modded).length, 'flying'], [queued.filter(j => j.modded).length, 'waiting'], [f.hour_modded, 'ended, last hour']].filter(x => x[0]);
  if (mods.length) body += `<p class="note"><span class="warn">With a mod:</span> ${mods.map(([n, w]) => `${n} ${w}`).join(' · ')}. Counted above, but never as proof about the stock game.</p>`;
  const room = S.farm?.room;
  if (room?.state) body += `<p class="${room.state === 'stop' ? 'bad' : 'note'}">Drive ${esc(room.drive)} has ${esc(room['free gb'])} GB free: ${room.state === 'stop' ? 'no recording is taken and no fight starts' : 'below 15 GB no recording is taken and no fight starts'}</p>`;
  body += drawnHint();
  body += stuckLines(S.farm?.stuck || []);
  if (idle.length) body += `<p class="dim note">Empty seats on ${idle.length === 1 ? esc(idle[0]) : idle.length + ' machines'}: nothing is queued for them.</p>`;
  if (away.length) body += `<p class="dim note">Off on purpose: ${away.map(n => n === 'this-pc' ? 'here' : esc(n)).join(', ')}.</p>`;
  body += '<p class="faint note">Drawn: the game shows its picture. Headless: no picture, normal speed. Accelerated: no picture, faster than normal.</p>';
  if (!S.farm) body += '<p class="quiet">No scheduler is set up.</p>';
  else body += '<p class="faint note">Filled: a test fight. Outlined: a long campaign session.</p>';
  return panel('p-cap', 'Test capacity', 'flights', body);
}

/* ---------- sessions ---------- */
const GLYPH = {busy: ['●', 'working'], shell: ['◐', 'in a long command'], idle: ['○', 'idle'], waiting: ['◆', 'waits for you'], ended: ['✕', 'ended']};
const nowText = s => s.file?.now || s.ask?.text || s.said?.text || s.doing?.text || '';
function sessionRow(s, open) {
  const [g, word] = GLYPH[s.status] || ['?', esc(s.status)];
  const statusOld = s.file && s.last - s.file.at > 1800;
  const waits = (s.file?.waits || []).filter(w => w.on === 'owner').map(w => w.what).join('; ') || (s.for_owner ? s.file.waiting_for : '');
  const stuck = S.alarms.find(a => a.key === 'silent:' + s.name);
  const forYou = s.status === 'waiting' || s.for_owner;
  const summary = `<span class="g" title="${stuck ? 'stuck' : word}" aria-label="${stuck ? 'stuck' : word}">${stuck ? '▲' : g}</span><span class="name one">${esc(s.short)}</span>
    <span class="strip">${spark(s.activity || [], 'a', 'work over the last 12 hours')}</span>
    <span class="now one ${me.signed_in ? '' : 'faint'}">${me.signed_in ? `${stuck ? `<span class="bad">silent ${ago(s.last)} · </span>` : ''}${esc(nowText(s))}${waits && forYou ? `<span class="warn"> · waits for you: ${esc(waits)}</span>` : ''}` : word + (s.agents ? `, ${s.agents} helpers` : '')}</span>
    <span class="age num">${age(s.last)}</span>`;
  const block = (title, x, extra) => x ? `<div><h4>${title}${extra || ''}</h4><div class="full">${esc(x)}</div></div>` : '';
  const tok = s.tokens || {}, hour = s.tokens_hour || {};
  const k = n => n > 999999 ? (n / 1e6).toFixed(1) + ' M' : n > 999 ? Math.round(n / 1000) + ' k' : n || 0;
  const flights = jobs().filter(j => j.q.session === s.name);
  let body = me.signed_in ? [
    s.ask && block('asks you', s.ask.text),
    s.file && block('now', s.file.now, ` · status written ${ago(s.file.at)} ago${statusOld ? ' · <span class="warn">older than its work</span>' : ''}`),
    block('next', s.file?.next), block('waiting for', s.file?.waiting_for),
    s.doing && block('last step', s.doing.text, ` · ${ago(s.doing.at)} ago`),
    s.said && block('last words', s.said.text, ` · ${ago(s.said.at)} ago`),
    s.report && block('last report to ' + esc(s.report.to), s.report.text, ` · ${ago(s.report.at)} ago`),
    s.prompt && block('your last message to it', s.prompt.text, ` · ${ago(s.prompt.at)} ago`),
  ].filter(Boolean).join('') : signText('what it says');
  const br = S.repo?.local.find(b => b.tree && b.tree.toLowerCase() === (s.cwd || '').split(/[\\/]/).pop().toLowerCase());
  body += `<div class="dim">${word}${s.status_since ? ' for ' + ago(s.status_since) : ''} · running ${ago(s.started)} · ${esc(s.model || '')}<br>
    written by it: ${k(tok.out)} tokens (${k(hour.out)} in the last hour) · read: ${k(tok.in + tok.cache_write)} new, ${k(tok.cache_read)} from cache
    ${flights.length ? `<br>its flights: ${flights.filter(j => j.state === 'run').length} flying, ${flights.filter(j => j.state === 'wait').length} waiting, ${flights.filter(j => j.state === 'done').length} done, ${flights.filter(j => j.state === 'bad').length} broke` : ''}
    ${br ? `<br>branch ${esc(br.name)}: ${br.ahead} commits ahead of main, ${br.unpushed ? `<span class="warn">${br.unpushed} not pushed</span>` : 'all pushed'}` : ''}</div>`;
  const key = 's:' + s.name;
  return det(key, `sess ${s.status}${stuck ? ' stuck' : ''}`, summary, body);
}
function sessionPanel() {
  const stuck = s => S.alarms.some(a => a.key === 'silent:' + s.name);
  const rank = s => s.status === 'waiting' || s.ask ? 0 : stuck(s) ? 1 : s.status === 'ended' ? 2 : s.status === 'idle' ? 3 : 4;
  const list = [...(S.sessions || [])].sort((a, b) => rank(a) - rank(b) || a.short.localeCompare(b.short));
  const n = r => list.filter(s => rank(s) === r).length;
  const count = [[4, 'working'], [0, 'waiting for you'], [1, 'stuck'], [3, 'idle'], [2, 'ended']].filter(x => n(x[0])).map(x => `${n(x[0])} ${x[1]}`).join(', ');
  return panel('p-sess', `Sessions · ${count}`, 'sessions',
    (list.map(s => sessionRow(s)).join('') || '<p class="quiet">No session is running.</p>') +
    '<p class="faint" style="font-size:12px;margin-top:4px">● working ◐ long command ○ idle ◆ waits for you ✕ ended · strip: last 12 hours, now at the right</p>');
}

function airPanel() {
  const fly = jobs().filter(j => j.state === 'run').sort((a, b) => b.elapsed - a.elapsed);
  const rows = fly.map(j => {
    const part = Math.min(100, 100 * j.elapsed / j.typical), over = j.elapsed > j.limit;
    return `<div class="air"><span class="one" title="${esc(j.about || j.name)}">${over ? '<span class="bad">▲ </span>' : ''}${esc(j.scene)} <span class="faint">${j.server === 'stock' ? 'original' : 'ours'}</span>${modTag(j)}</span>
      <span class="one dim">${esc((j.q.session || j.q.owner || '?').replace('OpenBC ', ''))} · ${esc(j.machine || 'here')}</span>
      <span class="bar"><i class="${over ? 'late' : 'doing'}" style="width:${part}%"></i></span><span class="num dim">${dur(j.elapsed)}</span></div>`;
  }).join('');
  return panel('p-air', `In the air · ${fly.length}`, 'flights', (rows ? `<div class="airs">${rows}</div>` : '<p class="quiet">Nothing is flying.</p>'));
}

/* ---------- progress and code ---------- */
const STAGES = [['seen', 'seen, not fixed'], ['fixed', 'fixed, not flown'], ['checked', 'checked, not in main'], ['main', 'checked and in main']];
const staged = k => (S.records?.differences || []).filter(d => k === 'main' ? d.stage === 'checked' && d.in_main : k === 'checked' ? d.stage === 'checked' && !d.in_main : d.stage === k);
function burnup(history) {
  if (!history || history.length < 2) return '';
  const t0 = history[0][0], t1 = Math.max(now(), history[history.length - 1][0]), max = Math.max(...history.map(h => h[1])) * 1.1 || 1;
  let d = '', prev = null;
  for (const [t, c] of history) {
    const x = (t - t0) / (t1 - t0) * 300, y = 38 - c / max * 36;
    d += prev === null ? `M${x},${y}` : `H${x}V${y}`; prev = y;
  }
  return `<svg class="spark" style="height:40px" viewBox="0 0 300 40" preserveAspectRatio="none" role="img" aria-label="closed checks went from ${history[0][1]} to ${history[history.length - 1][1]} in ${dur(t1 - t0)}">
    <path d="${d}H300" fill="none" stroke="var(--good)" stroke-width="2" vector-effect="non-scaling-stroke"/></svg>
    <div class="faint num" style="font-size:12px;display:flex;justify-content:space-between"><span>${dur(now() - t0)} ago: ${history[0][1]}</span><span>now: ${history[history.length - 1][1]}</span></div>`;
}
/* what changed while you were away */
let away = null, touched = Date.now();
['pointerdown', 'keydown', 'scroll', 'touchstart'].forEach(e => addEventListener(e, () => { touched = Date.now(); }, {passive: true}));
const shut = (key, title, n, body) => n ? det('since:' + key, 'fold', `<span>${title}</span>`, body) : '';
const findingRow = f => det('find:' + f.id, 'fold', `<span>${f.taken_back ? '↩ ' : ''}${esc(f.saw || f.name)}</span>`,
  `${f.taken_back ? `<p><b>Taken back:</b> ${esc(f.taken_back)}</p>` : ''}<dl class="setup">${[['from', f.from], ['how sure', f.sure], ['build', f.build], ['evidence', f.evidence], ['to repeat', f.repeat], ['next', f.next], ['touches', f.touches]].filter(x => x[1]).map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}<dt>written</dt><dd>${age(f.at)} ago</dd></dl>`);
function handoverPanel() {
  const a = away, hours = Math.max(1, Math.min(24, Math.ceil((now() - a.since) / 3600)));
  const flown = S.flights?.on_record ? S.flights.per_hour.slice(-hours).reduce((n, h) => n + h[0], 0) : '–';
  const stat = (v, what) => `<div class="stat"><b class="num">${v}</b><span>${what}</span></div>`;
  const list = l => l.map(x => `<p>${esc(x)}</p>`).join('');
  const checks = l => l.map(c => `<div class="row"><span class="grow">${checkLink(c.id)} <span class="dim">${esc(c.why)}</span></span></div>`).join('');
  const back = a.withdrawn.length + a.again.length;
  return panel('p-since', a.known ? `Since you last looked, ${ago(a.since)} ago` : 'Last six hours', null, `<div class="sum">${stat(flown, `flights ended${hours === 24 ? ', last 24 h' : ''}`)}${stat(a.closed.length, 'checks closed')}${stat(a.merged.length, 'merged into main')}</div>
    ${shut('merged', 'What entered main', a.merged.length, list(a.merged))}
    ${shut('closed', `${plural(a.closed.length, 'check')} closed`, a.closed.length, checks(a.closed))}
    ${shut('found', `${a.found.length} new finding${a.found.length === 1 ? '' : 's'}`, a.found.length, a.found.map(findingRow).join(''))}
    ${shut('back', `<span class="warn">${back} taken back or corrected</span>`, back, a.withdrawn.map(findingRow).join('') + checks(a.again))}
    ${shut('over', `${a.over.length} problem${a.over.length === 1 ? '' : 's'} solved`, a.over.length, list(a.over))}`);
}
/* who waits for whom: each at the root holds up those below it */
function waitTree(sessions) {
  const by = Object.fromEntries(sessions.map(s => [s.stream.toLowerCase(), s]));
  const edges = sessions.flatMap(s => (s.file?.waits || []).filter(w => w.on && w.on !== s.stream.toLowerCase()).map(w => ({from: s.stream.toLowerCase(), on: w.on, what: w.what})));
  const under = (on, path) => edges.filter(e => e.on === on).map(e => ({...e, loop: path.includes(e.from), kids: path.includes(e.from) ? [] : under(e.from, [...path, e.from])}));
  const size = t => new Set(t.flatMap(function all(e) { return [e.from, ...e.kids.flatMap(all)]; })).size;
  const depth = t => t.length ? 1 + Math.max(...t.map(e => depth(e.kids))) : 0;
  const waits = new Set(edges.map(e => e.from));
  let roots = [...new Set(edges.map(e => e.on))].filter(on => !waits.has(on));
  // Those who wait for each other in a circle have no root: begin with each not shown yet.
  const shown = new Set(), mark = t => t.forEach(e => { shown.add(e.from); mark(e.kids); });
  roots.forEach(r => mark(under(r, [r])));
  edges.forEach(e => { if (!shown.has(e.from)) { roots.push(e.on); mark(under(e.on, [e.on])); } });
  return {by, edges, roots: roots.map(on => ({on, kids: under(on, [on])})).map(r => ({...r, size: size(r.kids), depth: depth(r.kids)})).sort((a, z) => (z.on === 'owner') - (a.on === 'owner') || z.size - a.size || z.depth - a.depth)};
}
function waitPanel() {
  if (me.public) return '';
  if (!me.signed_in) return panel('', 'Who waits for whom', 'sessions', signText('who waits for whom'));
  const t = waitTree((S.sessions || []).filter(s => s.status !== 'ended')), name = id => id === 'owner' ? 'You' : esc(t.by[id]?.short || id);
  const kids = l => l.length ? `<ul class="waits">${l.map(e => `<li><b>${name(e.from)}</b>${e.loop ? ' <span class="bad">▲ they wait for each other</span>' : ''} <span class="dim">${esc(e.what)}</span>${kids(e.kids)}</li>`).join('')}</ul>` : '';
  const other = (S.sessions || []).flatMap(s => (s.file?.waits || []).filter(w => !w.on).map(w => `<p>${esc(s.short)}: <span class="dim">${esc(w.what)}</span></p>`));
  // One that only waits, with nobody behind it, is told once with all it waits for.
  const chains = t.roots.filter(r => r.size > 1), told = new Set(chains.flatMap(r => r.kids.map(e => e.from + '>' + r.on)));
  const single = Object.entries(t.roots.filter(r => r.size === 1).flatMap(r => r.kids).filter(e => !told.has(e.from + '>' + e.on)).reduce((g, e) => ((g[e.from] ||= []).push(e), g), {}));
  return panel('', 'Who waits for whom', 'sessions', (chains.map(r => `<div class="holds"><b>${name(r.on)}</b> ${r.on === 'owner' ? 'hold' : 'holds'} up ${r.size}${kids(r.kids)}</div>`).join('')
    + single.map(([from, l]) => `<div class="holds"><b>${name(from)}</b> waits for<ul class="waits">${l.map(e => `<li><b>${name(e.on)}</b> <span class="dim">${esc(e.what)}</span></li>`).join('')}</ul></div>`).join('') || '<p class="quiet">No session waits for another.</p>')
    + (other.length ? det('waits:other', 'fold', `<span>${other.length} wait for something else, such as flights</span>`, other.join('')) : ''));
}
const findingsPanel = () => me.public ? '' : panel('', 'Findings the sessions left for each other', 'findings', !me.signed_in ? signText('the findings') : (S.findings || []).map(findingRow).join('') || '<p class="quiet">None yet.</p>');
/* what is still wrong with the server: the differences that repeat, from the Forensics view */
let causes = null;
function clashPanel() {
  const c = S.clashes;
  if (!c) return panel('', 'Same function, two branches', 'clashes', 'Not read yet.');
  const row = p => det('clash:' + p.branches.join('|'), 'fold', `<span><b>${esc(p.branches[0])}</b> and <b>${esc(p.branches[1])}</b><span class="why" style="display:block">${p.functions.length === 1 ? esc(p.functions[0].name) : `${p.functions.length} functions`} · ${p.waits ? 'the trial merge is still to come' : !p.tried ? 'no trial merge' : p.stuck.length ? 'git cannot merge this by itself' : 'git would merge this without asking'}</span></span>`,
    p.functions.map(f => `<p>${esc(f.name)} <span class="faint">${esc(f.file)}</span></p>`).join(''));
  const live = c.pairs.filter(p => p.live), rest = c.pairs.filter(p => !p.live && !p.superseded.length), n = c.count, first = (l, all) => l.length < all ? `<p class="dim">The newest ${l.length} of ${all}.</p>` : '';
  return panel('', `Same function, two branches${n.live ? ' · ' + n.live : ''}`, 'clashes',
    first(live, n.live) + (live.slice(0, 8).map(row).join('') + (live.length > 8 ? det('clash:live', 'fold', `<span>${live.length - 8} more in work</span>`, live.slice(8).map(row).join('')) : '') || '<p>No two branches in work change the same function.</p>')
    + (rest.length ? det('clash:rest', 'fold', `<span>${n.quiet} with a branch nobody works on now</span>`, first(rest, n.quiet) + rest.map(row).join('')) : '')
    + (c.old.length ? det('clash:old', 'fold', `<span>${plural(c.old.length, 'branch', 'branches')} superseded</span>`, `<p>All their code is in main or ${esc(c.since)} already: ${c.old.map(esc).join(', ')}</p>`) : '')
    + `<p class="dim">From ${c.looked} branches of the last three days, committed work only, beyond ${esc(c.since)}. In work: open in a folder, and changed within a day. Only the newest of those are merged on trial.</p>`);
}

function wrongPanel() {
  if (!causes) return '';
  const list = causes.causes.filter(c => c.repeats.length);
  const known = causes.causes.filter(c => !c.repeats.length && c.stream);
  const rows = list.map(c => {
    const n = c.repeats.map(s => c.newest[s]).filter(Boolean), sum = k => n.reduce((a, x) => a + x[k], 0);
    return `<a class="dollrow" href="#forensics" data-f="${esc('wrong:' + c.cause)}"><span class="grow">${esc(c.text)}<span class="why">${sum('showing')} of ${sum('flown')} runs of the scene${c.repeats.length > 1 ? 's' : ''} ${esc(c.repeats.join(' and '))} · ${c.stream ? `<b>${esc(c.stream)}</b>` : 'nobody named yet'}${c.state ? ': ' + esc(c.state) : ''}</span></span><span class="go">›</span></a>`;
  }).join('');
  const said = causes.counts || {}, total = Object.values(said).reduce((a, b) => a + b, 0), many = k => (said[k] || 0).toLocaleString();
  return panel('p-wrong', `Still differs from the original${list.length ? ' · ' + list.length : ''}`, null, (rows || '<p>No difference repeats without an explanation.</p>')
    + (known.length ? det('wrong:known', 'fold', `<span>${known.length} explained or waiting for new flights</span>`, known.map(c => `<p>${esc(c.text)}<span class="why" style="display:block"><b>${esc(c.stream)}</b>: ${esc(c.state)}</span></p>`).join('')) : '')
    + (total ? `<p>Of ${total.toLocaleString()} runs, ${many('INCONCLUSIVE')} settle nothing and ${many('NO COMPARISON')} had nothing to be compared with.</p>` : '')
    + `<p class="dim">On the newest build flown of each scene, which can be older than today's code. Added up ${age(causes.made)} ago.</p>`);
}
// What is older than it looks. Only what is old is named; one sentence where nothing is.
function oldPanel() {
  const a = S.ages, b = S.campaign_build, old = [], row = (what, why, to) => old.push(`<a class="dollrow" href="#${to}"><span class="grow">${what}<span class="why">${why}</span></span><span class="go">›</span></a>`);
  if (!a) return '';
  const lag = x => x.missing == null ? 'how far behind main is not known' : x.missing ? `${x.beside ? 'up to ' : ''}${plural(x.missing, 'server change')} of main not in it, the first ${age(x.since)} old` : 'nothing of main missing';
  const late = a.flying.filter(x => x.missing !== 0);
  if (late.length) row(`Long matches fly ${late.map(x => `<b>${esc(x.name)}</b>${a.flying.length > 1 ? ` (${x.machines})` : ''}`).join(', ')}`, late.map(x => (late.length > 1 ? esc(x.name) + ': ' : '') + lag(x)).join('; ') + (b && b.name && late.some(x => x.name !== b.name) ? `. Sessions that start now fly ${esc(b.name)}: ${lag(b)}` : ''), 'campaign');
  if (causes && now() - causes.made > 86400) row(`The count of kept recordings is <b>${age(causes.made)}</b> old`, `“Still differs from the original” is made from it; no recording since ${esc(new Date(causes.made * 1000).toLocaleString([], {day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit'}))} is in it`, 'forensics');
  if (a.pages && a.pages.newer) row('The written-out pages of the checks are behind their records', `made ${age(a.pages.made)} ago; the records changed in ${plural(a.pages.newer, 'merge')} since. This board reads the records themselves`, 'progress');
  return panel('p-old', `Out of date${old.length ? ' · ' + old.length : ''}`, 'ages', old.join('') || '<p>Nothing known here is older than it looks.</p>');
}
function sincePanel() {
  if (me.signed_in && away) return handoverPanel();
  const f = S.flights, r = S.records, hours = 6, from = now() - hours * 3600;
  const flown = f?.on_record ? f.per_hour.slice(-hours).reduce((n, h) => n + h[0], 0) : null;
  const before = r?.history?.filter(h => h[0] < from).pop() || r?.history?.[0];
  const merged = (S.pulls?.pulls || []).filter(p => p.merged && Date.parse(p.merged) / 1000 > from);
  const stat = (v, what) => `<div class="stat"><b class="num">${v}</b><span>${what}</span></div>`;
  return panel('p-since', 'Last six hours', null, `<div class="sum">${stat(flown ?? '–', 'test flights ended')}${stat(before ? '+' + (r.closed - before[1]) : '–', 'checks closed')}${stat(S.pulls ? merged.length : '–', 'merged into main')}</div>`);
}
// A closed check can still hang on the proof of the test pilot it was flown with: said wherever the number is.
function pilotWaits(r) {
  return r.waiting ? `<p><b>${r.waiting}</b> of the ${r.closed} ${r.waiting === 1 ? 'is' : 'are'} not final yet. ${r.waiting === 1 ? 'It was' : 'They were'} tested with a newer version of our test pilot, and we are still making sure that the pilot itself doesn’t change the result. If it does, ${r.waiting === 1 ? 'it opens' : 'they open'} again.</p>` : '';
}
function progressPanel(full) {
  const r = S.records;
  if (!r) return panel('p-prog', 'Toward parity', 'records', '<p class="quiet">Not read yet.</p>');
  let body = `<div class="sum"><div class="stat"><b class="num">${r.closed}<span class="dim" style="display:inline;font-size:15px"> of ${r.checks}</span></b><span>checks closed (${esc(r.ref.replace('origin/', ''))})${r.ref === 'origin/main' ? '' : `; ${r.closed_main} in main`}${r.next ? `. ${esc(r.next)} is newer, but not uploaded yet` : ''}</span></div></div>
    <div class="bar" role="img" aria-label="${r.closed} of ${r.checks} closed"><i style="width:${100 * r.closed / r.checks}%"></i></div>${pilotWaits(r)}${burnup(r.history)}
    <h3>Differences from the original</h3><div class="pipe">${STAGES.map(([k, label]) => `<button type="button" data-stage="${k}" data-f="st${k}"><b class="num">${staged(k).length}</b><span>${label}</span></button>`).join('')}</div>`;
  return panel('p-prog', 'Toward parity', 'records', body);
}
// What the closed checks are worth: on the frozen build if there is one, with main's newest small beside it. Only at home.
// The words for each answer of tools/evidence, as agreed with the session that keeps it: [state, counts as holding, name, what it means].
const HOLD_WORDS = [
  ['holds', true, 'still hold', 'The code the result rests on is the same on this build as on the build it was shown on. Excluded checks and those shown by a test or an audit don’t age and are always counted here.'],
  ['ground', true, 'hold, with common changes', 'Only common code differs: the code every game runs through or every flight needs. Counted as holding.'],
  ['old', false, 'need another look', 'The code it judges differs between the build it was shown on and this one. That doesn’t mean it’s broken. It just hasn’t been confirmed on this build.'],
  ['differs', false, 'no longer match', 'Flown again on this build, and it no longer matches the original.'],
  ['unknown', false, 'can’t be told', 'The record doesn’t say which build it was shown on.'],
  ['unsaid', false, 'not worked out yet', 'Closed since the last reckoning.']];
let buildShown = '';
function standingPanel() {
  const r = S.standing, o = r?.on, title = 'Do the closed checks still hold?'; if (me.public || !S.sources.standing) return '';
  if (!r) return panel('', title, 'standing', '<p class="quiet">Not read yet.</p>');
  const links = l => l.map(c => `<a href="${toCheck(c)}">${esc(c)}</a>`).join(', '), sure = n => n == null ? '<span class="faint">not known</span>' : n, signed = n => n > 0 ? '+' + n : String(n);
  const builds = r.builds || [], b = builds.find(x => x.commit === buildShown) || builds[0], today = r.days[0], want = r.frozen || r.commit, old = o && o.commit !== want;
  const name = x => x.frozen ? 'the frozen build' : x.main ? 'main’s newest version' : x.pr ? `main after change #${x.pr}` : `version ${esc(x.commit)}`;
  const short = x => x.frozen ? 'Frozen build' : x.main ? 'Newest' : x.pr ? '#' + x.pr : esc(x.commit);
  const later = o && o.screen.length + o.proof.length, auto = o && o.itself + o.alone.length + later;
  const look = b && [b.old && `${b.old} ${b.old === 1 ? 'needs' : 'need'} another look, because code ${b.old === 1 ? 'it judges' : 'they judge'} is different there. That doesn’t mean ${b.old === 1 ? 'it’s' : 'they’re'} broken.`,
    b.differs && `<b class="warn">${b.differs} no longer ${b.differs === 1 ? 'matches' : 'match'} the original.</b>`, b.unknown && `For ${b.unknown}, the record names no build.`, b.unsaid && `${b.unsaid} ${b.unsaid === 1 ? 'is' : 'are'} not worked out yet.`].filter(Boolean).join(' ');
  return panel('', title, 'standing', `<p>${b ? `<b>${r.closed} of ${r.checks} checks have been shown once. ${b.holding} of them still ${b.holding === 1 ? 'holds' : 'hold'} for ${name(b)}.</b> ${look}` : `<b>${r.closed} of ${r.checks} checks have been shown once.</b> ${r.paused ? 'How many still hold isn’t known: working it out is paused.' : 'How many still hold is being worked out; that takes some minutes.'}`}</p>
    ${r.paused && o ? `<p class="warn">‖ Working this out is paused, because it took too much memory. Which checks still hold is as of ${new Date(o.made * 1000).toLocaleString([], {day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit'})}${r.newest ? `, with main at ${esc(r.newest.commit)}` : ''}. Later changes are not in it.</p>` : ''}
    ${r.failed && o ? `<p class="warn">▲ The last try to work this out again failed (${esc(r.failed)}). The numbers here, for whichever build, rest on the last try that worked: ${r.newest ? `with main at ${esc(r.newest.commit)}, ` : ''}${new Date(o.made * 1000).toLocaleString([], {day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit'})}.</p>` : ''}
    ${r.wrong ? `<p class="warn">The file that names the frozen build ${esc(r.wrong)}, so this starts with main’s newest version.</p>` : ''}
    <div class="sum"><div class="stat"><b class="num">${r.closed}</b><span>shown once, on some build</span></div><div class="stat"><b class="num">${b ? b.holding : sure(null)}</b><span>still hold for this build</span></div></div>
    ${builds.length > 1 ? `<div class="pick" role="group" aria-label="Which build?"><span class="dim">Which build?</span>${builds.map(x => `<button type="button" data-build="${esc(x.commit)}" data-f="build:${esc(x.commit)}" aria-pressed="${x === b}"${x.title ? ` title="${esc(x.title)}"` : ''}>${short(x)}</button>`).join('')}</div>` : ''}
    ${b ? `<p class="dim">${esc(b.commit)}${b.pr ? `, main right after change #${b.pr}${b.title ? `: ${esc(b.title)}` : ''}` : ''}.${b.frozen ? ' This is the build the checks are being renewed on.' : b.main ? '' : ' An older build’s number is today’s records held against that build, not what this board showed back then.'}</p>
    ${det('st:words', 'fold', `What the ${r.closed} are made of`, `<table><tbody>${HOLD_WORDS.filter(h => b[h[0]] || h[0] === 'holds' || h[0] === 'old').map(([k, , word, means]) => `<tr><td class="num"><b>${b[k]}</b></td><td><b>${word}</b><br>${means}${b.which[k]?.length ? `<br>${links(b.which[k])}` : ''}</td></tr>`).join('')}</tbody></table>`)}` : ''}
    <p class="dim">Today: ${sure(today.new)} newly closed, ${sure(today.renewed)} renewed, ${sure(today.reopened)} reopened${today.again ? `, ${today.again} closed again` : ''}.</p>
    ${det('st:days', 'fold', 'Each day', `<div class="scroll"><table><thead><tr><th>Day</th><th>New</th><th>Reopened</th><th>Closed again</th><th>Net</th><th>Renewed</th><th>Grew old</th></tr></thead><tbody>${r.days.map(d => `<tr><td>${esc(d.day)}</td><td class="num">${d.new}</td><td class="num">${d.reopened}</td><td class="num">${d.again}</td><td class="num">${signed(d.net)}</td><td class="num">${sure(d.renewed)}</td><td class="num">${sure(d.grew_old)}</td></tr>`).join('')}</tbody></table></div><p class="faint">Counted at every change of the records in main. Renewed: closed all along, and shown again for a newer version; grew old: the reverse. Both are known only from the second day this board has kept count, and not for a day on which another build was frozen.</p>`)}
    ${det('st:all', 'fold', `All ${r.checks} checks`, `<table><tbody>${[[r.closed, 'closed'], [r.partly, 'partly shown'], [r.different, 'known to differ from the original'], [r.open, 'not looked at yet']].map(p => `<tr><td class="num"><b>${p[0]}</b></td><td>${p[1]}</td></tr>`).join('')}</tbody></table>
    <p class="dim">${r.approved} of the closed ones are differences we keep on purpose.${o ? ` ${auto} of the ${r.closed} (${pct(auto, r.closed)}) can be renewed without a person, as far as is on record${later ? `; ${later} of them first need a drawn screen or a proof` : ''}.` : ''}</p>`)}
    ${o ? det('st:renew', 'fold', `How they can be renewed on ${r.frozen ? 'the frozen build' : 'main’s newest version'}`, `<table><tbody>
      <tr><td class="num">${o.itself}</td><td>renew themselves: a test, an audit or the original’s source shows them</td></tr>
      <tr><td class="num">${o.alone.length}</td><td>by a test flight nobody has to watch${o.alone.length ? ': ' + links(o.alone) : ''}</td></tr>
      <tr><td class="num">${o.screen.length}</td><td>by a flight that needs a drawn screen${o.screen.length ? ': ' + links(o.screen) : ''}</td></tr>
      <tr><td class="num">${o.proof.length}</td><td>by a flight, once flying it without a picture is proven to be the same${o.proof.length ? ': ' + links(o.proof) : ''}</td></tr>
      <tr><td class="num">${o.waiting - o.alone.length - o.screen.length - o.proof.length}</td><td>no automatic way on record; many can be flown unattended, but not judged and written down by one command</td></tr></tbody></table>`) : ''}
    <p class="faint">Worked out ${o ? `${age(o.made)} ago` : 'not yet'}${old ? `, when ${r.frozen ? 'the frozen build' : 'main'} was ${esc(o.commit)}; it’s ${esc(want)} by now` : r.newest && r.newest.commit !== r.commit ? `; main is at ${esc(r.commit)} by now` : ''}${r.making ? ', being worked out again' : ''}${r.failed && !o ? `. <span class="warn">The last try failed: ${esc(r.failed)}</span>` : ''}.</p>`);
}
function prRow(p) {
  const state = p.state !== 'open' ? `<span class="tag">${esc(p.state)}</span>` : p.failed.length ? '<span class="tag bad">▲ failing</span>'
    : p.waits.length || p.says ? '<span class="tag">waits</span>' : '<span class="tag warn">ready to merge</span>';
  const open = p.state === 'open', nums = l => l.map(n => '#' + n).join(', '), at = Date.parse(p.updated) / 1000, quiet = open && at ? now() - at : 0;
  // Its own word first; then what GitHub knows. At home the word itself, on the public page only which others it names.
  const word = !open ? '' : typeof p.says === 'string' && p.says ? `waits for ${esc(p.says)}` : p.on?.length ? `waits for ${nums(p.on)}` : p.says ? 'waits for something it names' : '';
  const lines = [word && `<b>${word}</b>${p.past?.length ? ` <span class="warn">(${nums(p.past)} ${p.past.length === 1 ? 'is' : 'are'} no longer open)</span>` : ''}`,
    p.waits.length && esc(p.waits.join(' · ')) + (open && !word && p.waits.some(w => !/builds? running$/.test(w)) ? ' <span class="faint">· doesn’t say for whom</span>' : ''),
    p.holds_up?.length && `<b class="warn">holds up ${nums(p.holds_up)}</b>`].filter(Boolean);
  return `<div class="row"><span class="num">#${p.number}</span><span class="grow"><div class="two">${esc(p.title)}</div>${lines.map(l => `<div class="dim two">${l}</div>`).join('')}</span>${state}${quiet ? `<span class="num ${quiet > 6 * 3600 ? 'warn' : 'faint'}" title="since it last changed">${age(at)}</span>` : ''}</div>`;
}
function codePanel() {
  const open = (S.pulls?.pulls || []).filter(p => p.state === 'open'), un = S.unshipped || [];
  const lanes = (S.lanes?.held || []).filter(h => h.who);
  const body = open.map(prRow).join('') + (S.unshipped ? `<div class="row"><span class="grow">${un.length} branches hold work that is in no pull request${un.some(b => b.unpushed) ? `, <span class="warn">${un.filter(b => b.unpushed).length} with commits not pushed</span>` : ''}</span><a href="#code">see</a></div>` : '') + `
    <div class="row"><span class="grow dim">Build lanes: ${lanes.map(h => `${esc(h.who)} (${ago(h.since)})`).join(', ') || 'both free'}${S.lanes?.waiting.length ? `, ${S.lanes.waiting.length} waiting` : ''}</span></div>`;
  return panel('p-code', 'Way to main', 'pulls', body);
}
function eventRow(e) {
  return `<div class="row"><span class="num faint">${clock(e.at)}</span><span class="grow ${e.kind === 'report' ? 'two' : ''}">${e.kind === 'broken' ? '▲ ' : e.kind === 'you' ? '◆ ' : e.kind === 'cleared' ? '✓ ' : ''}${esc(e.text)}</span></div>`;
}
const logPanel = n => panel('p-log', 'Lately', null, events.filter(e => e.kind !== 'report').slice(0, n).map(eventRow).join('') || '<p class="quiet">Nothing has changed since this page started to remember.</p>');

/* ---------- the long campaign's scoreboard ---------- */
const SHIPS = {BirdOfPrey: 'Bird of Prey', CardFreighter: 'Cardassian Freighter', CardHybrid: 'Cardassian Hybrid', KessokHeavy: 'Kessok Heavy', KessokLight: 'Kessok Light', Vorcha: "Vor'cha"};
const ship = s => SHIPS[s] || s;
const N = x => Math.round(x || 0).toLocaleString('en-US');
const pct = (a, b) => b ? Math.round(100 * a / b) + '%' : '–';
const table = (head, rows) => `<div class="scroll"><table><thead><tr>${head.map(h => `<th>${h}</th>`).join('')}</tr></thead><tbody>${rows.map(r => `<tr>${r.map(c => `<td class="num">${c}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
function addUp(list, pick) {
  const out = {};
  for (const s of list) for (const [k, v] of Object.entries(pick(s.count) || {})) {
    if (typeof v === 'number') out[k] = (out[k] || 0) + v;
    else { out[k] ||= {}; for (const [kk, vv] of Object.entries(v)) out[k][kk] = (out[k][kk] || 0) + vv; }
  }
  return out;
}
const ENDS = {round: 'round over', stopped: 'stopped by us', nobody: '<span class="bad">✕ no more joins</span>', ended: '<span class="bad">✕ ended by itself</span>'};
const serverEnd = s => ENDS[s.server_end] || (s.rc === 0 ? 'not known' : `<span class="bad" title="${esc(s.note)}">✕ broken off</span>`);
const times = n => n === 1 ? 'once' : n + ' times';
const gamesEnd = s => !s.games ? 'not known' : [s.games.lost && `<span class="warn">lost ${times(s.games.lost)}</span>`,
  s.games.reports && `<span class="warn">${s.games.reports} crash${s.games.reports > 1 ? "es" : ""}</span>`].filter(Boolean).join('<br>') || 'stayed';
// The games people can join: who leads. Without a sign-in people are Player 1, Player 2.
function gamesPanel() {
  const list = S.games?.games || []; if (!list.length) return '';
  const one = g => {
    const n = g.count.n, who = Object.entries(g.count.who).filter(([k]) => k !== 'Dedicated Server').sort((a, z) => z[1].kills - a[1].kills || a[1].losses - z[1].losses), rows = who.map(([k, v], i) => [i + 1, `${esc(k)}${g.captains.includes(k) ? ' <span class="faint">computer</span>' : ''}`, v.kills, v.losses]);
    const lead = who[0]?.[1].kills ? who.filter(w => w[1].kills === who[0][1].kills) : [];
    return `<p>${g.live ? '<b class="good">● Live</b>, on for' : `Ended ${age(g.ended)} ago, after`} ${dur(g.long)}. ${lead.length ? `${lead.map(w => `<b>${esc(w[0])}</b>`).slice(0, 3).join(', ')}${lead.length > 3 ? ' and others' : ''} ${lead.length > 1 ? 'lead' : 'leads'} with ${plural(lead[0][1].kills, 'ship')} destroyed.` : 'No ship has been destroyed yet.'}</p>
      <p class="dim">${plural(who.length, 'player')}, ${plural(n.losses, 'ship')} lost${n.rounds ? `, ${plural(n.rounds, 'new round')} begun` : ''}.</p>${table(['', 'who', 'destroyed', 'lost'], rows)}`;
  };
  return panel('', 'Public games', 'games', one(list[0]) + (list.length > 1 ? det('games', '', `Games before · ${list.length - 1}`, list.slice(1).map(one).join('')) : ''));
}
const serverName = s => s.server === 'ours' ? 'OpenBC' : s.server ? 'original' : 'server not known yet';
function campaignView() {
  const b = S.scoreboard;
  if (!b && S.starting?.length) return gamesPanel() + panel('', 'Campaign', 'scoreboard', '<p class="quiet">Not read yet.</p>');
  if (!b) return gamesPanel() + panel('', 'Campaign', 'scoreboard', '<p class="quiet">No scoreboard: the configuration names no campaign hosts.</p>');
  const all = b.sessions.filter(s => s.count), ours = all.filter(s => s.count.shots), orig = all.filter(s => !s.count.shots);
  const total = l => ({...addUp(l, c => c.n), time: l.reduce((a, s) => a + s.flown, 0)});
  const n = total(ours), o = total(orig), shots = (n.torpedoes || 0) + (n.bolts || 0);
  const stat = (v, what) => `<div class="stat"><b class="num">${v}</b><span>${what}</span></div>`;
  const sum = `<div class="sum">${stat(dur(n.time + o.time), `flown in ${all.length} sessions`)}${stat(N((n.losses || 0) + (o.losses || 0)), 'ships destroyed')}${stat(N(n.torpedoes), 'torpedoes *')}${stat(N(n.bolts), 'pulse bolts *')}${stat(pct(n.hits, shots), 'of these shots hit *')}${stat(N(n.phasers), 'phaser attacks *')}${stat(N(n.tractors), 'tractor grabs *')}</div>
    <p class="note faint">* our server only: the original keeps no record of shots.</p>`;
  const live = b.sessions.filter(s => s.up).map(s => {
    const c = s.count, m = c?.n, tot = (s.hours || 0) * 3600;
    const stale = s.age < 0 ? 'its logs could not be fetched' : s.age > 240 ? `numbers are ${dur(s.age)} old` : '';
    const lead = c ? Object.entries(c.who).filter(x => x[1].kills).sort((a, z) => z[1].kills - a[1].kills).slice(0, 3).map(x => `${esc(x[0])} ${x[1].kills}–${x[1].losses}`).join(', ') : '';
    const feed = c ? c.feed.slice(-3).reverse().map(f => `<div class="row dim"><span class="grow">${f.by ? `<b>${esc(f.by)}</b> destroyed ${esc(f.lost)}` : `${esc(f.lost)} was destroyed`}${f.lost_ship ? ` (${esc(f.lost_ship)})` : ''}</span></div>`).join('') : '';
    return `<section><h2><span>${esc(s.host)} · ${serverName(s)}</span><span class="age ${stale ? 'stale' : ''}">${stale || (s.hours ? `${dur(s.flown)} of ${s.hours} h` : 'just started')}</span></h2>
      <div class="bar"><i class="doing" style="width:${tot ? Math.min(100, 100 * s.flown / tot) : 0}%"></i></div>
      ${s.findings ? `<p class="warn">✕ ${s.findings} to look at</p>` : ''}
      ${m ? `<div class="sum">${stat(N(m.losses), 'destroyed')}${c.shots ? stat(N(m.torpedoes), 'torpedoes') + stat(pct(m.hits, m.torpedoes + m.bolts), 'hit') : stat(N(m.flights), 'ships flown') + stat(N(m.joins), 'joins')}</div>` : '<p class="quiet">No log from there yet.</p>'}
      ${lead ? `<p>Leading: ${lead} <span class="faint">(kills–losses)</span></p>` : ''}${feed}</section>`;
  }).join('') || '<section><p class="quiet">Nothing is flying.</p></section>';
  const ships = Object.entries(addUp(ours, c => c.ship)).sort((a, z) => z[1].kills - a[1].kills)
    .map(([k, v]) => [esc(ship(k)), v.kills, v.losses, v.losses ? (v.kills / v.losses).toFixed(1) : '–', v.flights, pct(v.hits, v.shots), N(v.damage / (v.flights || 1))]);
  const best = k => all.filter(s => s.count.best[k]).map(s => ({v: s.count.best[k][0], t: s.count.best[k][1], s})).sort((a, z) => z.v - a.v)[0];
  const records = [['streak', 'Most kills in one life', v => v], ['life', 'Longest life of a ship', dur], ['hit', 'Hardest single hit', v => N(v)], ['minute', 'Most ships lost in one minute', v => v]]
    .map(([k, label, show]) => { const x = best(k); return x ? [label, show(x.v), `${esc(x.t)} · ${esc(x.s.host)} ${x.s.number}`] : null; }).filter(Boolean);
  const perHour = (m, k) => m.time > 600 ? ((m[k] || 0) * 3600 / m.time).toFixed(1) : '–';
  const weapons = Object.entries(addUp(ours, c => c.weapon)).sort((a, z) => z[1] - a[1]);
  const wsum = weapons.reduce((a, w) => a + w[1], 0);
  const other = b.sessions.filter(s => s.server && s.asked && s.asked !== s.server).length;
  const ended = b.sessions.filter(s => !s.up).slice(0, 25).map(s => [`${esc(s.host)} ${s.number} <span class="faint">${serverName(s)}</span>`, s.server_end === 'lasted' ? `lasted all ${s.hours ? s.hours + ' h' : dur(s.flown)}` : `${serverEnd(s)}<br><span class="faint">after ${dur(s.flown)}${s.hours ? ` of ${s.hours} h` : ''}</span>`, gamesEnd(s) + (s.findings ? `<br><span class="faint">${s.findings} to look at</span>` : '')]);
  return `<div class="stack">${gamesPanel()}${panel('', 'Campaign, all sessions', 'scoreboard', sum)}<div class="cards">${live}</div><div class="grid2">
    <div class="stack">${panel('', 'Ships, on the OpenBC server', null, table(['ship', 'kills', 'losses', 'per loss', 'flown', 'shots hit', 'damage a flight'], ships))}${panel('', 'Records', null, table(['', '', 'who'], records))}</div>
    <div class="stack">${panel('', 'Both servers, per hour flown', null, table(['', 'OpenBC', 'original'], [['Ships destroyed', perHour(n, 'losses'), perHour(o, 'losses')], ['Ships flown', perHour(n, 'flights'), perHour(o, 'flights')], ['Joins', perHour(n, 'joins'), perHour(o, 'joins')], ['Hours flown', (n.time / 3600).toFixed(1), (o.time / 3600).toFixed(1)]]) + '<p class="note faint">Rough: the original does not count losses of the watching player’s ship.</p>')}
      ${panel('', 'What destroyed them', null, table(['', 'ships', 'share'], weapons.map(([k, v]) => [esc(k), v, pct(v, wsum)])))}
      ${panel('', 'Sessions that have ended', null, table(['session', 'server', 'watchers'], ended) + `<p class="note faint">A watcher is a real copy of the game that looks on. It can be lost while the server flies on, so the two are told apart. The server is the one that really ran, by the session’s own record${other ? `; for ${other} of the ${b.sessions.length}, the scheduler’s job had named the other one` : ''}.</p>`)}</div></div></div>`;
}

/* ---------- builds ---------- */
const BAD = ['failure', 'timed_out', 'cancelled'];
function buildsView() {
  const b = S.builds, main = S.main?.commits || [];
  const tag = c => c === null ? '<span class="faint">not asked</span>' : !c.length ? '<span class="faint">no builds</span>'
    : c.some(x => BAD.includes(x.state)) ? `<span class="tag bad" title="${esc(c.filter(x => BAD.includes(x.state)).map(x => x.name).join(', '))}">▲ ${c.filter(x => BAD.includes(x.state)).length} of ${c.length} failed</span>`
    : c.every(x => ['success', 'skipped', 'neutral'].includes(x.state)) ? `<span class="tag">✓ ${c.length} good</span>` : '<span class="tag warn">running</span>';
  const mainRows = main.map(c => `<div class="row"><span class="num faint">${esc(c.sha)}</span><span class="grow two">${esc(c.title)}</span>${tag(c.checks)}<span class="num dim">${age(c.at)}</span></div>`).join('') || '<p class="quiet">Not read yet.</p>';
  const pulls = (S.pulls?.pulls || []).filter(p => p.state === 'open').map(prRow).join('') || '<p class="quiet">No open pull request.</p>';
  if (!b) return `<div class="grid2"><div class="stack">${panel('', 'main', 'main', mainRows)}</div>${panel('', 'Builds', 'builds', '<p class="quiet">Not read yet.</p>')}</div>`;
  const lanes = (S.lanes?.held || []).map((h, i) => `<div class="row dim"><span class="grow">lane ${i + 1}: ${h.who ? `<b>${esc(h.who)}</b> for ${ago(h.since)}` : 'free'}</span></div>`).join('')
    + (S.lanes?.waiting || []).map(w => `<div class="row dim"><span class="grow">waits: ${esc(w.who)} for ${ago(w.since)}</span></div>`).join('');
  // The store's records of builds, once something writes them, beside those seen in the sessions.
  const all = [...(b.checks || []), ...(S.telemetry?.builds || []).map(t => ({at: t.at, ok: t.ok, what: `${t.build} ${t.name}`, session: t.machine, suites: t.kind, windows: '', lines: t.ok || !t.said ? [] : [t.said]}))].sort((a, z) => z.at - a.at).slice(0, 40);
  const good = all.filter(c => c.ok).length;
  const checks = all.map(c => det(`chk:${c.session}:${c.at}`, `sess ${c.ok ? '' : 'stuck'}`, `<span class="g">${c.ok ? '✓' : '▲'}</span><span class="name one">${esc(c.what || 'a check')}${c.commit ? ` <span class="faint">${esc(c.commit)}</span>` : ''}</span><span class="strip faint">${esc(c.session.replace('OpenBC ', ''))}</span><span class="now dim">${c.ok ? 'good' : '<span class="bad">not good</span>'}${c.suites ? ' · ' + esc(c.suites) : ''}${c.windows ? ' · ' + esc(c.windows) : ''}${c.commit ? (c.full ? ' · full check' : ' · partial or uncommitted') : ''}${c.seconds ? ' · ' + dur(c.seconds) : ''}</span><span class="age num">${age(c.at)}</span>`,
    c.ok ? '<p class="dim">Built and every test suite passed.</p>' : me.signed_in ? `<pre class="full">${esc((c.lines || []).join('\n') || 'No line of it names the fault; the session has the whole output.')}</pre>` : signText('why it failed') || '<p class="dim">Why it failed is kept in the lab.</p>')).join('') || '<p class="quiet">No check seen in the sessions that run now.</p>';
  const used = table(['build of our server', 'scheduler jobs', 'recorded here', 'last'], b.used.map(u => [
    `${esc(u.build)}${u.machines.length ? `<div class="faint">on ${esc(u.machines.join(', '))}</div>` : ''}`,
    [u.flying && `${u.flying} flying`, u.home && `${u.home} ended, recording on its way`, u.waiting && `${u.waiting} waiting`, u.done && `${u.done} done`, u.broke && `<span class="bad">${u.broke} broke</span>`].filter(Boolean).join(', ') || '–',
    u.recorded + (u.recorded_broke ? ` <span class="faint">(${u.recorded_broke} broke)</span>` : ''), u.last ? age(u.last) : '–']));
  const machines = table(['machine', 'flying now', 'last flown'], Object.entries(b.machines).sort().map(([k, v]) => [esc(k), esc(v.now.join(', ')) || '–', esc(v.last) || '–']));
  return `<div class="grid2"><div class="stack">${panel('', 'main', 'main', mainRows)}${panel('', 'Open pull requests', 'pulls', pulls)}${panel('', `Checks on ${HERE()} · ${good} good, ${all.length - good} not`, 'builds', lanes + checks)}</div>
    <div class="stack">${panel('', 'Build on each machine', 'builds', machines)}${panel('', 'Test flights by build', 'builds', used + '<p class="note faint">Recorded here: recordings on this PC, which include some of the scheduler’s jobs.</p>')}</div></div>`;
}

/* ---------- views ---------- */
// What the flights send to the store, and whether it arrived.
const SENT = {clock: ['▲', 'its clock runs ahead, so not known if it still sends'], sending: ['●', 'sending now'], whole: ['✓', 'arrived whole'], gaps: ['▲', 'has gaps'], silent: ['◆', 'stopped without an end']};
const percent = x => x == null ? 'not known' : x >= 1 ? '100 %' : Math.min(99.9, Math.floor(x * 1000) / 10) + ' %';
function telemetryView() {
  const t = S.sending;
  if (!t) return panel('', 'Telemetry', 'sending', `<p class="quiet">${S.sources.sending ? 'Not read yet.' : 'No store is set up.'}</p>`);
  const n = k => t.tally[k] || 0, g = t.growth, all = Object.values(t.tally).reduce((a, x) => a + x, 0);
  const count = ['sending', 'whole', 'gaps', 'silent', 'clock'].filter(n).map(k => `${n(k).toLocaleString()} ${k === 'gaps' ? 'with gaps' : SENT[k][1]}`).join(', ');
  const from = new Set(t.runs.flatMap(r => r.senders.map(p => p.machine))), quiet = (S.farm?.machines || []).map(m => m.name).filter(m => !from.has(m));
  const flights = t.runs.map(r => det('sent:' + r.run, 'sess', `<span class="g${r.state === 'gaps' || r.state === 'silent' ? ' warn' : ''}">${SENT[r.state][0]}</span><span class="name one">${esc(r.run)}</span><span class="strip"></span><span class="now">${SENT[r.state][1]}${r.state === 'gaps' || r.state === 'silent' ? `, ${percent(r.arrived)} arrived` : ''}</span><span class="age num">${age(r.last)}</span>`,
    `<div class="scroll"><table><thead><tr><th>program</th><th>arrived</th><th>rows missing</th><th>last word</th><th>rows a second</th><th>delay</th><th>buffer, fullest</th></tr></thead><tbody>${r.senders.map(p => `<tr><td>${esc(p.source)}<div class="faint">${esc([p.machine, p.build].filter(Boolean).join(', '))}</div></td><td class="num">${percent(p.told ? 1 - p.missing / p.told : null)}</td><td class="num">${Math.round(p.missing).toLocaleString()}</td><td class="num">${age(p.last)}</td>${p.rate ? `<td class="num">${Math.round(p.rate).toLocaleString()}</td><td class="num">${Math.round(p.delay_ms)} ms</td><td class="num">${(100 * p.buffer_worst).toFixed(1)} %</td>` : '<td class="faint" colspan="3">not told</td>'}</tr>`).join('')}</tbody></table></div>`)).join('');
  const left = S.telemetry?.hours_left, room = left == null ? 'Not known how long the room lasts' : `Room for ${left > 8760 ? 'more than a year' : left < 72 ? Math.floor(left) + ' hours' : Math.floor(left / 24) + ' days'}, at the pace of the last six hours`;
  const whole = x => Math.round(x).toLocaleString(), sum = k => t.lost.reduce((a, x) => a + x[k], 0), of = k => new Set(t.lost.filter(x => x[k]).map(x => x.run)).size;
  const said = [of('lost') && `${plural(of('lost'), 'flight')} lost ${whole(sum('lost'))} rows for good.`, of('away') && `${whole(sum('away'))} rows of ${plural(of('away'), 'flight')} have not arrived: waiting in files on the machines that flew, where a build keeps such files, or lost.`].filter(Boolean).join(' ');
  const lost = table(['flight', 'lost', 'waiting or lost', 'of all it sent', 'last loss reported'], t.lost.map(x => [`${esc(x.run)}<div class="faint">${esc(x.source)}</div>`, whole(x.lost), whole(x.away) + (x.filed == null ? '' : `<div class="faint">${whole(x.filed)} written to a file</div>`), x.share == null ? 'not known' : (100 * x.share).toFixed(x.share < .1 ? 1 : 0) + ' %', x.last ? age(x.last) + ' ago' : '–']));
  return `<div class="stack">${panel('', 'Rows lost or waiting', 'sending', said ? `<p>${said}</p>${lost}` : '<p>No row is known to be lost, and none is missing from the last day.</p>')}${panel('', 'Flights that sent telemetry in the last day', 'sending', `<p>${count || 'None.'}</p>${t.newest && now() - t.newest > 1800 ? `<p class="warn">The newest word in the store is ${age(t.newest)} old. Flights since then aren’t counted here: many write to files first, which are loaded later.</p>` : ''}${all > t.runs.length ? `<p class="dim">${whole(all)} in all. Listed are those with missing rows and the newest, ${t.runs.length} together.</p>` : ''}${flights}
      ${quiet.length ? `<p class="dim">Nothing yet from ${esc(quiet.join(', '))}.</p>` : ''}`)}
    ${panel('', 'Room in the store', 'sending', `<div class="row"><span class="grow">${room}</span>${oldOf('telemetry')}</div>
      <div class="row"><span class="grow">${t.kept == null ? 'Not known whether the flights kept as evidence are still whole: the store couldn’t answer' : t.kept ? `${t.kept - t.damaged} of ${plural(t.kept, 'flight')} kept as evidence ${t.kept === 1 ? 'is' : 'are'} still whole, counted ${age(t.checked)} ago` : 'No flight is kept as evidence yet'}</span></div>
      <div class="row dim"><span class="grow">${(g.ours_bytes / 1e9).toFixed(2)} of ${(g.cap_bytes / 1e9).toFixed(0)} GB used${g.bytes_per_flight_hour ? ` · one hour of flight takes ${(g.bytes_per_flight_hour / 1e6).toFixed(0)} MB` : ''}</span></div>`)}</div>`;
}

const VIEW = {
  builds: buildsView,
  now: () => {
    const wide = window.matchMedia('(min-width: 1900px)').matches;
    return `<div class="home"><div class="col c1">${needPanel()}${sincePanel()}${oldPanel()}${wrongPanel()}${capPanel()}${pulsePanel()}${wide ? '' : codePanel() + progressPanel()}</div>
      <div class="col c2">${sessionPanel()}${wide ? airPanel() : logPanel(8)}</div>
      ${wide ? `<div class="col c3">${progressPanel()}${codePanel()}${logPanel(12)}</div>` : ''}</div>`;
  },
  sessions: () => `<div class="stack">${waitPanel()}${sessionPanel()}${findingsPanel()}</div>`,
  tests: () => {
    const f = S.flights;
    if (!f) return panel('', 'Tests', 'flights', 'Not read yet.');
    const ENDED = {bad: '▲ failed', cut: '◇ interrupted', refused: '⊘ refused', off: '– called off'};
    const queueRow = q => {
      const n = s => q.jobs.filter(j => j.state === s).length;
      const rows = q.jobs.map(j => `<tr><td>${{run: '● flying', home: '◐ ended', late: '▲ overdue', wait: '○ waits', done: '✓ done', ...ENDED}[j.state]}</td><td class="full">${esc(j.name)}${modTag(j)}<div class="faint">${esc([j.about, j.build].filter(Boolean).join(' · '))}</div></td>
        <td class="num">${j.state === 'wait' ? '~' + dur(j.typical) : dur(j.elapsed)}${j.state === 'run' ? ` <span class="faint">of ~${dur(j.typical)}</span>` : ''}</td><td>${esc(j.machine || '')}</td>
        <td>${q.where === 'farm' && ['done', 'bad', 'cut', 'off'].includes(j.state) && j.id ? (j.why ? `<div class="faint">${esc(j.why)}</div>` : '') + btn('fly again', 'again', {id: j.id}) : j.state === 'refused' ? esc(j.why) : j.state === 'home' || j.state === 'late' ? homeOf(j) + (j.note ? `<div class="faint">${esc(j.note)}</div>` : '') : esc(j.note || '')}</td></tr>`).join('');
      const acts = q.where === 'farm' && q.owner ? `<div class="opts">${btn('first in line', 'priority', {what: q.owner, priority: 10}, `Put all of ${q.owner}'s queued fights ahead of the others?`)}${btn('normal priority', 'priority', {what: q.owner, priority: 0})}${btn('cancel all of ' + q.owner, 'cancel', {what: q.owner}, `Cancel every queued AND flying fight of "${q.owner}"? Runs in the air end and do not count.`, 'danger')}</div>` : '';
      return det('q:' + q.id, 'sess', `<span class="g">${n('run') ? '●' : '○'}</span><span class="name one">${esc(q.mark || q.jobs[0]?.name || '')}</span><span class="strip"></span><span class="now dim">${esc((q.session || q.owner || 'nobody known').replace('OpenBC ', ''))} · ${q.where === 'farm' ? 'through the scheduler' : 'started directly'} · ${n('run')} flying, ${n('home') ? `${n('home')} ended and on the way, ` : ''}${n('late') ? `<span class="warn">${n('late')} overdue</span>, ` : ''}${n('wait')} waiting, ${n('done')} done${n('bad') ? `, <span class="bad">${n('bad')} failed</span>` : ''}${n('cut') ? `, ${n('cut')} interrupted` : ''}${n('refused') ? `, ${n('refused')} refused` : ''}${n('off') ? `, ${n('off')} called off` : ''}</span><span class="age num">${age(q.since)}</span>`,
        `<div class="scroll"><table><tbody>${rows}</tbody></table></div>${acts}`);
    };
    // What flies or broke stands open; what only waits is one line, however many queues it is.
    const calm = f.queues.filter(q => !q.jobs.some(j => ['run', 'home', 'late', 'bad'].includes(j.state))), few = calm.length < 6 ? [] : calm;
    const queues = f.queues.filter(q => !few.includes(q)).map(queueRow).join('') + (few.length ? det('q:calm', 'fold', `<span>${few.length} queues only wait, ${plural(few.reduce((n, q) => n + q.jobs.filter(j => j.state === 'wait').length, 0), 'flight')}</span>`, few.map(queueRow).join('')) : '');
    const WORD = {crash: '<span class="bad">▲ crashed</span>', hang: '<span class="bad">▲ hung</span>', broke: '<span class="bad">▲ broke</span>', missed: '<span class="warn">△ missed</span>', clean: '✓'};
    // A flight that failed is broke, unless its recording knows better why.
    const kind = r => ['crash', 'hang'].includes(r.outcome?.kind) ? r.outcome.kind : r.bad ? 'broke' : r.outcome?.kind || 'clean';
    const flown = o => o ? `${o.trusted === true ? ' · trusted machine' : o.trusted === false ? ' · <span class="warn">machine not trusted yet</span>' : ''} · ${o.ours ? `our server${o.build ? ' ' + esc(o.build) : ''}` : 'the original’s server'}` : ' · recording not read';
    const d = f.day_outcomes, day = d ? `<p>${[[d.clean, 'clean'], [d.hang, 'hung'], [d.crash, 'crashed'], [d.missed, 'missed what they were for'], [d.broke, 'broke']].map(([n, w]) => `<b class="num">${n}</b> ${w}`).join(' · ')}${d.unread ? ` · <span class="dim">${d.unread} not read</span>` : ''} <span class="dim">in the last 24 hours</span></p>
      ${det('ended:words', 'fold', 'What these words mean', '<p><b>Hung:</b> a game stopped answering and stayed silent to the end. <b>Crashed:</b> a game or the server ended by itself. <b>Missed:</b> an order found no ship, so what the flight was for didn’t happen. <b>Broke:</b> the flight failed, and its recording doesn’t say why. A flight can hang or miss its aim and still count as done for the lab; that’s why it’s told here.</p><p class="dim">Flights from before the lab marked hangs itself are called hung only when three signs in their files agree.</p>')}` : '';
    const ended = l => l.map(r => `<tr><td style="white-space:nowrap">${WORD[kind(r)]}</td><td class="full">${esc(r.name)}${modTag(r)}${kind(r) !== 'clean' && r.outcome?.why ? `<div>${esc(r.outcome.why)}</div>` : ''}${r.outcome?.asked ? `<div class="${r.outcome.asked.unmet.length ? 'warn' : 'faint'}">${r.outcome.asked.unmet.length ? 'asked for, didn’t happen: ' + r.outcome.asked.unmet.map(u => esc(u.what) + (u.wanted ? ` (${esc(u.wanted)}; was ${esc(u.happened)})` : '')).join('; ') : `asked for and happened: ${r.outcome.asked.met} of ${r.outcome.asked.of}`}${r.outcome.asked.unknown ? `; ${r.outcome.asked.unknown} can’t be told` : ''}</div>` : ''}<div class="faint">${esc(r.folder)}${flown(r.outcome)}</div></td><td class="num">${r.seconds == null ? 'length not known' : dur(r.seconds)}</td><td class="num">${age(r.end)} ago</td></tr>`).join('');
    const table = l => `<div class="scroll"><table><tbody>${ended(l)}</tbody></table></div>`, wrong = f.recent.filter(r => kind(r) !== 'clean'), good = f.recent.filter(r => kind(r) === 'clean').slice(0, 25);
    const recent = (wrong.length ? table(wrong.slice(0, 12)) : '<p class="quiet">Nothing went wrong lately.</p>')
      + (wrong.length > 12 ? det('ended:wrong', 'fold', `${wrong.length - 12} older ones that went wrong`, table(wrong.slice(12))) : '') + (good.length ? det('ended:good', 'fold', `The newest ${good.length} that ended well`, table(good)) : '');
    // What became of everything handed in: only "failed" says something about a game, a server or the lab.
    const dj = f.day_jobs, all = dj && Object.values(dj.count).some(Boolean), WHAT = [['done', 'flown'], ['bad', 'failed'], ['cut', 'interrupted'], ['refused', 'refused before the flight'], ['off', 'called off']];
    const jobs = !all ? '' : panel('', 'What became of the jobs', 'flights', `<p>${WHAT.map(([k, w]) => `<b class="num${k === 'bad' && dj.count[k] ? ' bad' : ''}">${dj.count[k]}</b> ${w}`).join(' · ')} <span class="dim">in the last 24 hours, long matches included</span></p>
      ${dj.why.some(x => x[0] !== 'off') ? det('jobs:why', 'fold', 'Why', `<table><tbody>${dj.why.filter(x => x[0] !== 'off').map(([k, w, n]) => `<tr><td style="white-space:nowrap">${ENDED[k]}</td><td class="full">${esc(w)}</td><td class="num">${n}</td></tr>`).join('')}</tbody></table><p class="dim">Interrupted, refused and called off say nothing about the game or the server, and count nowhere else on this page.</p>`) : ''}`);
    // What a scene says must happen, beside what did. Not a fault by itself: on both servers it is the scene that misses its aim.
    const ofBoth = ([no, n]) => n ? `${n - no} of ${n}` : '–', asks = f.asked || [], askRows = l => `<div class="scroll"><table><thead><tr><th>Asked for</th><th>Happened on ours</th><th>on the original</th></tr></thead><tbody>${l.map(a => `<tr><td class="full">${esc(a.what)}${a.wanted ? `, ${esc(a.wanted)}` : ''}${modTag(a)}<div class="faint">${esc(a.scene)}${a.step ? `, step ${a.step}` : ''}</div></td><td class="num">${ofBoth(a.ours)}</td><td class="num">${ofBoth(a.original)}</td></tr>`).join('')}</tbody></table></div>`;
    const asked = !f.day_outcomes?.asked ? '' : panel('', 'Asked for, and did it happen?', 'recordings', `<p>In <b class="num">${f.day_outcomes.not_met}</b> of ${f.day_outcomes.asked} flights, something the scene says must happen didn’t. <span class="dim">Last 24 hours, flights whose scene says so.</span></p>${asks.length ? askRows(asks.slice(0, 6)) + (asks.length > 6 ? det('asked:more', 'fold', `${asks.length - 6} more`, askRows(asks.slice(6))) : '') : ''}`);
    const loose = f.loose.map(p => `<div class="row"><span class="grow">${esc(p.name)}${p.lab ? ' in lab ' + esc(p.lab) : ''} <span class="dim">${esc((p.session || 'no session known').replace('OpenBC ', ''))}</span></span><span class="num dim">since ${age(p.since)}</span></div>`).join('');
    const slots = me.signed_in ? Object.entries(f.slots).map(([k, s]) => `<div class="row"><span class="grow">${k} fights at once on this PC: <b>${s.limit}</b></span>${btn('−', 'slots', {kind: k, value: Math.max(0, s.limit - 1)}, `Lower ${k} fights at once to ${s.limit - 1}?`)}${btn('+', 'slots', {kind: k, value: s.limit + 1}, `Raise ${k} fights at once to ${s.limit + 1}? Too many spoil the measurements.`)}</div>`).join('') : '';
    return `<div class="grid2"><div class="stack">${capPanel()}${slots ? panel('', 'Limits', null, slots) : ''}${panel('', 'Queues', 'flights', queues || '<p class="quiet">Nothing is queued.</p>')}</div>
      <div class="stack">${loose ? panel('', 'Game programs without a flight', 'flights', loose) : ''}${jobs}${asked}${panel('', `How the flights ended · ${f.on_record} on record`, 'recordings', day + recent)}</div></div>`;
  },
  fleet: () => {
    const c = S.campaign || {};
    const machines = (S.farm?.machines || []).map(m => {
      const live = m.campaign.live, last = m.campaign.last, h = seatsOf(m), off = isOff(m), lost = !off && !silentFarm() && !staleFarm() && now() - m.heard > 180;
      return det('m:' + m.name, `sess ${lost ? 'stuck' : ''}`, `<span class="g">${lost ? '▲' : m.by_hand || m.paused ? '‖' : h.on || live ? '●' : '○'}</span><span class="name one">${esc(m.name)}</span><span class="strip">${lost ? '<span class="bad">not heard from</span>' : off ? '<span class="dim">off on purpose</span>' : seatCells(h, live)}</span>
          <span class="now dim">${live ? `campaign ${live.hours ? `${dur(live.flown || 0)} of ${live.hours} h${live.findings ? `, <span class="warn">${live.findings} to look at</span>` : ''}` : 'just started'} · ` : ''}${h.on + (h.drawn?.on || 0)} flying${h.more ? `, ${h.more}` : ''} · ${m.done_day} fights in 24 h${m.failed_day ? `, <span class="${m.failed_day * 4 > m.done_day ? 'bad' : ''}">${m.failed_day} failed</span>` : ''}</span><span class="age num">${age(m.heard)}</span>`,
        `<div class="dim">${m.system ? esc(m.system) + ' · ' : ''}${esc(m.cpus)} processors · ${Math.round((m.memory_mb || 0) / 1024)} GB memory free · ${Math.round(m.disk_gb || 0)} GB disk free · up ${dur((m.uptime_h || 0) * 3600)}<br>
          trusted for speed: ${esc(m.trusted.join(', ')) || 'none yet (gets only jobs sent to it by name)'}${m.by_hand ? '' : '<br>' + esc(m.waits)}${m.by_hand ? `<br>${heldWord(m)}, for ${dur(now() - m.by_hand.since)}${m.by_hand.why ? ': ' + esc(m.by_hand.why) : ''}` : ''}
          ${live ? `<br>campaign ${esc(live.name)}, build ${esc(live.build)}: ${live.joins ?? 0} joins, ${live.deaths ?? 0} deaths` : ''}${last ? `<br>last campaign session ended ${ago(last.ended)} ago${last.note ? ': ' + esc(last.note) : ''}` : ''}</div>
        <div class="opts">${m.by_hand ? btn('resume', 'machine_pause', {machine: m.name, on: false, why: ''}) : btn('pause', 'machine_pause', {machine: m.name, on: true, why: 'paused by hand'}, `Give ${esc(m.name)} nothing new? What runs there finishes.`)}
          ${m.campaign.on ? btn('campaign off', 'campaign_host', {machine: m.name, on: false}, `Stop the campaign on ${esc(m.name)} after its present session?`) : btn('campaign on', 'campaign_host', {machine: m.name, on: true}, `Start campaign sessions on ${esc(m.name)}?`)}</div>`);
    }).join('') || '<p class="quiet">No scheduler is set up.</p>';
    const v = c.verdicts || {}, said = x => Object.entries(x || {}).sort((a, z) => z[1] - a[1]).map(([k, n]) => `${n} ${esc(k.toLowerCase())}`).join(' · ');
    const pairs = `<div class="row"><span class="grow">${c.alive ? '● running' : c.held ? '‖ held by its stop mark' : '○ not running'} · ${c.pairs} pairs this run · last ${esc(c.last)} ${age(c.at)} ago</span>${c.held ? btn('release', 'pairs_campaign', {on: true}) : btn('stop', 'pairs_campaign', {on: false}, 'Stop the pairs campaign after the pairs in the air? Somebody has to start it again.', 'danger')}</div>
      <div class="row"><span class="grow">Against all runs of the original: ${said(c.verdicts_all) || 'none judged yet'}</span></div>
      ${det('pairs1', '', `<div class="row dim">Each pair by itself, ${c.counted} pairs ▸</div>`, `<p>${said(v)}</p><p class="dim">One run of the original is too few to show a match, so these say less. ${c.refused} pairs that never flew are left out.</p>`)}
      <h3>Scenes judged different, of the newest ${(c.different || []).length}</h3>${Object.entries((c.different || []).reduce((g, d) => ((g[d.scene] ||= []).push(d), g), {})).map(([scene, l]) => det('diff:' + scene, 'sess', `<span class="g">○</span><span class="name one">${esc(scene)}</span><span class="strip faint">${l.length === 1 ? 'once' : l.length + ' times'}</span><span class="now"></span><span class="age num">${age(l[0].at)}</span>`, `<div class="scroll"><table><tbody>${l.map(d => `<tr><td class="num">${age(d.at)}</td><td class="full">${esc(d.what)}</td><td class="faint">${esc(d.code)}</td></tr>`).join('')}</tbody></table></div>`)).join('')}`;
    const h = S.host || {};
    const host = `<div class="row"><span class="grow">${h.cpu ?? '–'} % of ${h.cores} processors busy · ${h.memory_free_gb?.toFixed(0)} of ${h.memory_gb?.toFixed(0)} GB memory free · ${(h.disks || []).map(d => `${esc(d.name)} ${d.free_gb?.toFixed(0)} GB free`).join(' · ')}</span></div>
      ${S.telemetry ? `<div class="row"><span class="grow">Telemetry store: ${S.telemetry.full ? '<span class="bad">▲ takes no more rows</span>' : S.telemetry.over_cap ? '<span class="bad">▲ over its ceiling</span>' : 'taking rows'} · ${(S.telemetry.ours_bytes / 1e9).toFixed(1)} GB of ${(S.telemetry.cap_bytes / 1e9).toFixed(0)} GB used</span><a href="#telemetry">what arrives</a></div>` : ''}
      <div class="row dim"><span class="grow">This page itself: ${h.own_cpu ?? '–'} % of one processor</span></div>`;
    return `<div class="grid2">${panel('', `Machines · ${S.farm?.queued || 0} fights queued at the scheduler`, 'farm', staleLine() + machines + (S.farm && !me.public ? '<p><a href="/fleet" target="_blank" rel="noopener">The scheduler’s own report</a></p>' : ''))}
      <div class="stack">${panel('', upper1(HERE()), 'host', host)}${panel('', 'Pairs campaign (both servers, scene by scene)', 'campaign', pairs)}</div></div>`;
  },
  battle: battleView,
  campaign: campaignView,
  telemetry: telemetryView,
  code: () => {
    const only = (S.unshipped || []).filter(b => b.unpushed);
    const un = [...only, ...(S.unshipped || []).filter(b => !b.unpushed)].map(b => `<tr><td class="full"><b>${esc(b.name)}</b><div class="faint">${esc(b.tree)}${b.holds.length ? ` · holds also ${esc(b.holds.join(', '))}` : ''}</div></td><td class="num">${b.commits}</td><td class="num">${b.unpushed ? `<span class="warn">${b.unpushed} not pushed</span>` : 'pushed'}</td><td class="num">${age(b.at)}</td></tr>`).join('');
    const all = S.pulls?.pulls || [], done = all.filter(p => p.state !== 'open');
    const pulls = all.filter(p => p.state === 'open').map(p => prRow(p) + (p.holds.length ? det('holds:' + p.number, 'faint', `holds ${p.holds.length} branch${p.holds.length === 1 ? '' : 'es'} ▸`, esc(p.holds.join(', '))) : '')).join('')
      + det('donepulls', '', `<div class="row dim">${done.length} merged or closed lately ▸</div>`, done.map(prRow).join(''))
      + '<p class="dim">Those that hold up others come first. What one waits for is its own word, the line “Waits for:” in its text; below it stands what GitHub knows. The time is since it last changed.</p>';
    const l = S.lanes || {held: [], waiting: [], builds: []};
    const lanes = l.held.map((h, i) => `<div class="row"><span class="grow">lane ${i + 1}: ${h.who ? `<b>${esc(h.who)}</b>` : '<span class="dim">free</span>'}</span>${h.who ? age(h.since) : ''}</div>`).join('')
      + l.waiting.map(w => `<div class="row dim"><span class="grow">waits: ${esc(w.who)}</span>${age(w.since)}</div>`).join('')
      + `<div class="row dim"><span class="grow">${l.builds.length} turns in the last day, typically ${dur([...l.builds].map(b => b.end - b.start).sort((a, b) => a - b)[l.builds.length >> 1] || 0)}</span></div>`;
    if (!me.signed_in) return `<div class="grid2">${panel('', 'Pull requests: who waits for whom', 'pulls', pulls)}${panel('', `Build lanes of ${HERE()}`, 'lanes', lanes)}</div>${me.public ? '' : signText('the branches')}`;
    return `<div class="grid2"><div class="stack">${clashPanel()}${panel('', 'Pull requests: who waits for whom', 'pulls', pulls)}${panel('', `Build lanes of ${HERE()}`, 'lanes', lanes)}</div>
      ${panel('', 'In no pull request and not in main (last 4 days)', 'unshipped', `<p class="note ${only.length ? 'warn' : 'dim'}">${only.length ? `${only.length} branches have commits that only ${HERE()} has` : 'Everything here is pushed'}</p><div class="scroll"><table><thead><tr><th>branch</th><th>commits</th><th></th><th>last</th></tr></thead><tbody>${un}</tbody></table></div>`)}</div>`;
  },
  progress: () => {
    const r = S.records;
    if (!r) return panel('', 'Progress', 'records', 'Not read yet.');
    if (dollPath().length) return dolls();
    const list = staged(stageShown).map(d => `<a class="dollrow" href="${toCheck(d.id)}" data-f="df${esc(d.id)}"><i class="sq ${d.stage === 'checked' ? 'doing' : esc(d.stage)}"></i><span class="grow"><b>${esc(d.id)}</b> ${esc(d.title)}</span><span class="go">›</span></a>`).join('') || '<p class="quiet">None.</p>';
    const d = S.decisions || {open: [], answered: [], off: []};
    const decided = (d.answered || []).map(a => `<tr><td>${esc(a.id)}</td><td class="full">${esc(a.question)}</td><td class="full">${esc(a.answer)}</td></tr>`).join('')
      + (d.off || []).map(a => `<tr><td>${esc(a.id)}</td><td class="full">${esc(a.what)}</td><td>put off</td></tr>`).join('');
    return `<div class="grid2"><div class="stack">${progressPanel()}${standingPanel()}${dolls()}${me.public ? '' : panel('', 'Decided', 'decisions', me.signed_in ? `<div class="scroll"><table><tbody>${decided}</tbody></table></div>` : signText('the decisions'))}</div>
      ${panel('', 'Differences: ' + STAGES.find(s => s[0] === stageShown)[1], 'records', list)}</div>`;
  },
  log: logView,
  ships: shipsView,
  differences: differencesView,
  events: () => panel('', 'What happened, newest first', null, (me.signed_in ? '' : signText('the reports of the sessions')) + (events.map(eventRow).join('') || '<p class="quiet">Nothing yet.</p>')),
};

/* ---------- views of others (README.md, "Adding a view") ---------- */
const AFTER = {};
function addView(id, html, after) {
  VIEW[id] = html;
  if (after) AFTER[id] = after;
  shown = null; draw();
}
api('api/views').then(list => list.forEach(v => {
  VIEWS.push([v.id, v.label]);
  VIEW[v.id] ||= () => panel('', esc(v.label), null, '<p class="quiet">Loading…</p>');
  v.files.forEach(f => {
    const e = document.createElement(f.endsWith('.css') ? 'link' : 'script');
    if (f.endsWith('.css')) { e.rel = 'stylesheet'; e.href = f; } else e.src = f;
    document.head.append(e);
  });
  if (v.id === 'forensics') api('api/forensics/causes').then(c => { causes = c; draw(); }, () => {});
  draw();
})).catch(() => {});
// "#sessions/NAME" and "#fleet/MACHINE" open that one.
let named = '';
function openNamed() {
  const [v, name] = location.hash.slice(1).split('/'), key = {sessions: 's:', fleet: 'm:'}[v];
  if (!name || named === location.hash) return;
  if (v === 'log') { const e = document.getElementById('log-' + logPath()); if (e) { e.scrollIntoView(); named = location.hash; } return; }
  if (!key) return;
  let want; try { want = decodeURIComponent(name); } catch { return; }
  const d = [...document.querySelectorAll('details')].find(e => [key + want, key + 'OpenBC ' + want].includes(e.dataset.k));
  if (d) { d.open = true; d.scrollIntoView({block: 'center'}); named = location.hash; }
}

// For everybody: what goes on, in one plain phrase. No alarm of the lab's own is a visitor's.
function labWord() {
  if (!S.heard) return 'Waiting for the first report from the test lab';
  if (S.starting.length) return 'The test lab is starting up';
  const n = battleRuns().filter(r => r.live).length;
  if (n) return `${n} battle${n > 1 ? 's' : ''} live now`;
  return !S.flights ? 'The test lab is reporting' : jobs().some(j => j.state === 'run') ? 'Tests are running' : 'No tests are running right now';
}
function headline() {
  if (me.public) return labWord();
  const you = S.alarms.filter(a => a.kind === 'you').length, broken = S.alarms.filter(a => a.kind === 'broken').length;
  if (S.starting.length) return 'Starting: reading ' + esc(S.starting[0]) + '…';
  const parts = [];
  if (you) parts.push(`<span class="you">◆ ${you} wait${you > 1 ? '' : 's'} for you</span>`);
  if (broken) parts.push(`<span class="broken">▲ ${broken} broken</span>`);
  return parts.join(' · ') || (me.public ? 'Nothing broken' : 'Nothing needs you, nothing broken');
}

// The page is drawn anew with each reading; what was open, focused and scrolled stays.
function draw() {
  if (!S) return;
  const open = new Set([...document.querySelectorAll('details[open]')].map(d => d.dataset.k));
  const focus = document.activeElement?.dataset?.f;
  if ($('#view input:focus, #view textarea:focus')) return;
  const head = headline(); if ($('#headline').dataset.was !== head) { $('#headline').innerHTML = head; $('#headline').dataset.was = head; }     // read aloud only when it changes
  document.title = (me.public ? '' : S.alarms.some(a => a.kind === 'you') ? '◆ ' : S.alarms.some(a => a.kind === 'broken') ? '▲ ' : '') + 'OpenBC mission control';
  // Left alone when only ages moved, so that text can be read and marked in peace.
  const html = typeof Dauntless !== 'undefined' ? Dauntless.page(view()) : VIEW[view()](), bare = html.replace(/(data-t="[^"]*">)[^<]*/g, '$1');
  const anew = bare !== shown;
  if (anew) {
    // The same page with news keeps its elements: what is marked, open or in focus stays. A battle and a view of others mind their own.
    if (shown === null || AFTER[view()] || $('#battle')) $('#view').innerHTML = html;
    else { const t = document.createElement('template'); t.innerHTML = html; morph($('#view'), t.content); }
    shown = bare;
  }
  document.querySelectorAll('details').forEach(d => { if (open.has(d.dataset.k)) d.open = true; });
  if (anew && AFTER[view()]) AFTER[view()]();
  if (view() === 'battle') battleMount();
  if (anew) openNamed();
  tabs();
  after(focus);
  if (typeof Dauntless !== 'undefined') Dauntless.sync();
}
// Makes a like b with as few new elements as can be. What a person opened (details) is left as it is.
const nameOfNode = e => e.nodeType === 1 ? e.dataset.k || e.dataset.f || e.id || '' : '';
function morph(a, b) {
  let at = a.firstChild;
  for (const n of [...b.childNodes]) {
    const name = nameOfNode(n), like = e => e.nodeName === n.nodeName && nameOfNode(e) === name;
    let e = at;
    if (name) while (e && !like(e)) e = e.nextSibling;
    if (!e || !like(e)) { a.insertBefore(n, at); continue; }
    if (e !== at) a.insertBefore(e, at); else at = at.nextSibling;
    if (e.nodeType !== 1) { if (e.nodeValue !== n.nodeValue) e.nodeValue = n.nodeValue; continue; }
    for (const x of [...e.attributes]) if (!n.hasAttribute(x.name) && !(x.name === 'open' && e.nodeName === 'DETAILS')) e.removeAttribute(x.name);
    for (const x of n.attributes) if (e.getAttribute(x.name) !== x.value && !(x.name === 'open' && e.nodeName === 'DETAILS')) e.setAttribute(x.name, x.value);
    morph(e, n);
  }
  while (at) { const next = at.nextSibling; at.remove(); at = next; }
}
function after(focus) {
  if (focus && document.activeElement?.dataset?.f !== focus) [...document.querySelectorAll('[data-f]')].find(e => e.dataset.f === focus)?.focus();
  $('#sign').hidden = !!me.public;
  $('#sign').textContent = me.signed_in ? 'sign out' : 'sign in';
}
function tabs() {
  $('#tabs').innerHTML = VIEWS.filter(v => !v[2]).map(([id, label], i) => `<button type="button" data-view="${id}" data-f="tab:${id}" ${view() === id || VIEWS.find(v => v[0] === view())[2] === id ? 'aria-current="page"' : ''}>${esc(label)}${i < 9 ? `<kbd>${i + 1}</kbd>` : ''}</button>`).join('');
}
// Ages count on between readings, and a lost connection is said loudly.
function tick() {
  document.querySelectorAll('[data-t]').forEach(e => { e.textContent = ago(+e.dataset.t); });
  const old = got ? (Date.now() - got) / 1000 : 0;
  $('#fresh').textContent = !got ? '' : !me.public ? `read ${dur(old)} ago` : S?.heard ? `Lab updated ${dur(now() - S.heard)} ago` : '';
  const lost = got && old > 20, away_ = !lost && me.public && S && S.now - (S.heard || 0) > 90;       // the page is there, the board behind it silent
  $('#lost').hidden = !lost && !away_;
  if (away_) $('#lost').textContent = S.heard ? `Lab updates are delayed: the last report is ${dur(now() - S.heard)} old. Battles arrive separately and can still be watched.` : 'Waiting for the first report from the test lab. Battles arrive separately and can already be watched.';
  document.body.classList.toggle('is-lost', !!lost);
  if (lost) $('#lost').textContent = `${me.public ? 'Connection lost.' : 'No word from this PC.'} These are the last results we received, ${dur(old)} ago.`;
}

async function api(path, body) {
  const r = await fetch(path, body === undefined ? {cache: 'no-store'} : {method: 'POST', headers: {'Content-Type': 'application/json', 'X-Token': me.token || ''}, body: JSON.stringify(body)});
  const data = await r.json();
  if (!r.ok) throw new Error(data.error || r.status);
  return data;
}
let busy = false, round = 0;
async function refresh() {
  if (busy) return;
  busy = true;
  try {
    if (round % 6 === 0) me = await api('api/me');
    S = await api('api/state');
    skew = S.now - Date.now() / 1000;
    if (round % 3 === 0) events = await api('api/events');
    if (round % 6 === 0) away = me.signed_in ? await api('api/handover' + (Date.now() - touched < 120000 ? '?here=1' : '')).catch(() => null) : null;
    if (round % 12 === 0 && VIEWS.some(v => v[0] === 'forensics')) causes = await api('api/forensics/causes').catch(() => causes);
    got = Date.now(); round++;
    draw();
  } catch (e) {
    if (!got) $('#headline').textContent = 'Cannot read the state: ' + e.message;
  }
  busy = false;
  tick();
}

function toast(text) {
  const t = $('#toast'); t.textContent = text; t.hidden = false;
  clearTimeout(t.timer); t.timer = setTimeout(() => { t.hidden = true; }, 8000);
}
function ask(title, field, secret) {
  return new Promise(done => {
    const d = $('#dialog');
    $('#dialogform').innerHTML = `<h3>${esc(title)}</h3>${field ? `<input id="answer" aria-label="${esc(title)}" type="${secret ? 'password' : 'text'}" autocomplete="${secret ? 'current-password' : 'off'}" autofocus>` : ''}
      <menu><button type="button" id="cancel">Cancel</button><button value="yes">${field ? 'OK' : 'Yes, do it'}</button></menu>`;
    d.returnValue = 'no';
    $('#cancel').onclick = () => d.close('no');     // not a submit button: Enter means OK
    d.onclose = () => done(d.returnValue === 'yes' ? (field ? $('#answer').value : true) : null);
    d.showModal();
  });
}
async function act(action, args, question) {
  if (question && !await ask(question)) return;
  try { toast((await api('api/act', {action, args, once: [...crypto.getRandomValues(new Uint32Array(4))].join('-')})).result); } catch (e) { toast('Not done: ' + e.message); }
  round = 0; refresh();
}
document.addEventListener('click', async e => {
  const b = e.target.closest('button');
  if (!b) return;
  if (b.dataset.view) location.hash = b.dataset.view;
  else if (b.dataset.act) act(...JSON.parse(b.dataset.act));
  else if (b.dataset.build) { buildShown = b.dataset.build; draw(); }
  else if (b.dataset.stage) { stageShown = b.dataset.stage; if (view() === 'progress') draw(); else location.hash = 'progress'; }
  else if (b.dataset.own) {
    const text = await ask('Your answer to ' + b.dataset.own, true);
    if (text) act('decision_note', {id: b.dataset.own, answer: text});
  } else if (b.id === 'sign') {
    try {
      if (me.signed_in) await api('api/signout', {});
      else {
        const code = await ask('Passcode', true, true);
        if (!code) return;
        await api('api/signin', {code});
      }
    } catch (err) { toast(err.message); }
    round = 0; refresh();
  }
});
document.addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey || /INPUT|TEXTAREA|SELECT/.test(e.target.tagName) || document.querySelector('dialog[open]')) return;
  if (view() === 'progress' && dollKey(e.key)) { e.preventDefault(); return; }
  if (view() === 'battle' && battleKey(e)) { e.preventDefault(); return; }
  const i = +e.key - 1;
  if (VIEWS[i]) location.hash = VIEWS[i][0];
});
addEventListener('hashchange', () => { named = ''; shown = null; draw(); if (!named) scrollTo(0, 0); });
matchMedia('(min-width: 1900px)').addEventListener('change', draw);
setInterval(() => { if (!document.hidden) refresh(); }, 5000);
document.addEventListener('visibilitychange', () => { if (!document.hidden) refresh(); });
$('#skip').onclick = e => { e.preventDefault(); $('#content').focus(); };         // the address is the page's, not a place in it
setInterval(tick, 1000);
refresh();
