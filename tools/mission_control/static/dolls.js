'use strict';
/* Progress, opened level by level, each inside the last like nesting dolls:
   goal > milestone > area > check > run > step (or a file) of its recording.
   The address holds the path, so "back", a reload and a link to one level all work. */
const CLOSED = ['Matched', 'Proven', 'Excluded', 'Deviation'];
// c[8]: what the check's own page says of it now, '' where that is not known
const stands = c => c[3] === 'seen' || c[2] === 'Different' || c[8] === 'Different' ? 'seen' : c[3] === 'fixed' ? 'fixed' : CLOSED.includes(c[2]) ? c[8] === 'To renew' ? 'renew' : 'done' : c[2] === 'Open' ? 'open' : 'doing';
const RANK = {seen: 0, fixed: 1, done: 2, renew: 3, doing: 4, open: 5};
const KEY = [['done', 'closed'], ['renew', 'closed, to be shown again'], ['doing', 'under way'], ['fixed', 'fix not yet flown'], ['seen', 'differs, not fixed'], ['open', 'not started']];
const RUNSQ = {Matched: 'done', Different: 'seen', Deviation: 'fixed', 'In progress': 'doing', Inconclusive: 'open'};
// The milestones and some checks as a player would ask them. Only the question is written here: what came of it is always the records'.
const MILE = {M0: ['Can we trust the tests?', 'Would the lab catch a server we deliberately broke?'], M1: ['Joining a server', 'Can the original game find and join OpenBC?'],
  M2: ['What each player sees', 'Do two captains see the same damage?'], M3: ['Running a ship', 'Do power, cloaking and repairs behave as expected?'],
  M4: ['Weapons and damage', 'Does the same hit damage the same part?'], M5: ['Playing a full match', 'Are scores and restarts right when people leave?'],
  M6: ['Ready for a public release?', 'Can a group play for hours and come back tomorrow?']};
const ASK = {'REPAIR-02': ['Do the repair crews agree?', 'More parts are damaged than there are repair crews. Which gets fixed first, and how fast?'],
  'CLOAK-08': ['What happens when a ship decloaks?', 'A cloaked ship has no shields. Do they come back the same way when it reappears?'],
  'CLOAK-06': ['Can a newcomer see a cloaked ship?', 'Somebody joins while another ship is hidden. What do they see?'],
  'CLOAK-04': ['What if the power runs out under cloak?', 'Does the ship reappear at the same moment on both servers?'],
  'POWER-02': ['What happens when the batteries run dry?', 'A ship draws more power than its reactor makes. What fails, and when does it recover?'],
  'JOIN-10': ['Can you take your time choosing a ship?', 'Somebody joins and waits before picking one. Does anything go wrong?'],
  'JOIN-11': ['What if somebody leaves at a bad moment?', 'People leave while loading, fighting or exploding. Do the others see the same?'],
  'JOIN-22': ['Do you keep your score when you come back?', 'You score, leave, and join again under the same name.'],
  'HOST-10': ['Do unusual names work?', 'Names with spaces and accents, and very long ones.'], 'HOST-11': ['Does the password keep strangers out?', 'A missing, a wrong and a right password.'],
  'END-16': ['Does a round end properly on the clock?', 'The time runs out and the next round begins.'], 'END-17': ['Can you join between rounds?', 'One round is over and the next is starting.'],
  'HOST-02': ['Does the server use the port you give it?', 'The default one, another one, and one that is taken.'], 'HOST-09': ['What does the server list say during a match?', 'Empty, flying, full, and after the round.'],
  'JOIN-06': ['What if a player changed the ship files?', 'Changed, missing and extra files.'], 'JOIN-08': ['What if a game says “ready” late, or twice?', 'Others join in the meantime.'],
  'JOIN-09': ['Can you join while the results are shown?', 'The round is over, and somebody knocks.'], 'JOIN-13': ['Can a banned player get back in?', 'A ban by address, by part of an address, and by name.'],
  'JOIN-20': ['What if your multiplayer scripts were changed?', 'The original offers its own copy. Can we?'], 'END-03': ['Can you still hurt a dying ship?', 'She is lost, she is burning, and somebody keeps firing.'],
  'END-15': ['When does the first clock start?', 'With the server, or with the first player?'],
  'DAMAGE-01': ['Does a hit damage the same spot?', 'Shots at the middle, the edges and the engines of a ship.']};
const PLAIN = {Open: 'Waiting to be tested', 'In progress': 'Testing under way', Matched: 'Agreed in the tests shown', Proven: 'The evidence met this check’s requirements', Excluded: 'Outside this project’s scope',
  Deviation: 'Deliberately different', Different: 'The results differed', Inconclusive: 'We need more evidence'};
const MARK = {done: '✓', renew: '↻', doing: '◷', fixed: '◷', seen: '≠', open: '◷'}, markOf = s => s === 'Deviation' ? '◇' : s === 'Excluded' ? '–' : MARK[stands(['', '', s, ''])];
const titleOf = id => ASK[id]?.[0] || '';
const SERVER = {stock: 'original', ours: 'OpenBC'};

const dollPath = () => {
  try { return location.hash.slice(1).split('/').slice(1).map(decodeURIComponent).filter(Boolean); } catch { return []; }
};
const to = path => '#' + ['progress', ...path].map(encodeURIComponent).join('/');
let top_ = null, topOf = '';
const kept = new Map();         // what was asked for -> the answer, or 'asked', or {failed}
const cellOf = id => top_?.cells.find(c => c[0] === id);
const toCheck = id => { const c = cellOf(id); return c ? to([c[1], c[5], id]) : to([]); };
// From another page: the outline may not be here yet, and until then there is nothing to link to.
const checkLink = id => { outline(); return cellOf(id) ? `<a href="${toCheck(id)}">${esc(id)}</a>` : esc(id); };

function outline() {
  const want = S.records?.commit;
  if (want && topOf !== want) {
    topOf = want;
    kept.clear();               // the records have moved: ask for the inner levels anew
    api('api/evidence').then(d => { top_ = d; draw(); }).catch(() => { topOf = ''; });
  }
  return top_;
}
function fetched(query) {
  const key = `${me.signed_in}|${new URLSearchParams(query)}`, got = kept.get(key);
  if (got === undefined) {
    kept.set(key, 'asked');
    api('api/evidence?' + new URLSearchParams(query)).then(d => kept.set(key, d), e => kept.set(key, {failed: e.message})).then(draw);
  }
  return got === undefined || got === 'asked' ? null : got;
}
const waiting = d => !d ? '<p class="quiet">Reading…</p>' : d.failed ? `<p class="bad">▲ ${esc(d.failed)}</p>` : '';

const count = cells => KEY.map(([k, t]) => [cells.filter(c => stands(c) === k).length, t]).filter(x => x[0]);
const inWords = cells => count(cells).map(([n, t]) => `${n} ${t}`).join(', ');
const sorted = cells => [...cells].sort((a, b) => RANK[stands(a)] - RANK[stands(b)]);
// The rows are for the keyboard; the squares are a second way in, for the pointer.
const squares = cells => `<div class="squares" role="img" aria-label="${inWords(cells)}">${sorted(cells).map(c => `<a class="sq ${stands(c)}" tabindex="-1" href="${toCheck(c[0])}" title="${esc(`${c[0]}, ${c[2]}: ${c[4]}`)}"></a>`).join('')}</div>`;
const legend = () => `<div class="grid-key">${KEY.map(([k, t]) => `<span><i class="sq ${k}"></i>${t}</span>`).join('')}</div>`;
const row = (href, sq, head, sub, right) => `<a class="dollrow" href="${href}" data-f="${esc(href)}">${sq ? `<i class="sq ${sq}"></i>` : ''}<span class="grow">${head}${sub ? `<span class="why">${sub}</span>` : ''}</span>${right ? `<span class="num dim">${right}</span>` : ''}<span class="go">›</span></a>`;
const group = (href, name, about, cells) => row(href, '', `<b>${name}</b>`, esc(about), `${cells.filter(c => CLOSED.includes(c[2])).length} of ${cells.length} closed`) + `<div class="set">${squares(cells)}</div>`;

// The evidence is one long paragraph; what is still to do begins a new one.
const words = text => `<div class="words">${esc(text).split(/\s*(?=\b(?:To do|Not yet|Still to do|Left to do)\s*:)/).map(p => `<p>${p.replace(/^(To do|Not yet|Still to do|Left to do)\s*:/, '<b>$1:</b>')}</p>`).join('')}</div>`;
const day = t => new Date(t * 1000).toLocaleString([], {month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit'});
const repoUrl = () => (S.pulls?.pulls?.[0]?.url || '').replace(/\/pull\/\d+$/, '');
const out = (href, text) => /^https:\/\/github\.com\//.test(href) ? `<a href="${esc(href)}" target="_blank" rel="noopener noreferrer">${esc(text)}</a>` : esc(text);

/* ---- what each level says when it is the innermost one that is open ---- */
// How many of the closed ones still hold, and as of when.
function holdWords(t, cells, whole) {         // whole: on the page that has today's count above it
  const closed = cells.filter(c => CLOSED.includes(c[2])), n = s => closed.filter(c => c[8] === s).length, still = n('Final') + n('Prefinal');
  if (!t.held || !closed.length) return '';
  // The snapshot can be days old: everybody is told its date, and no number until there is one of today.
  if (me.public) return `<p class="dim">Which squares have to be shown again is as of ${esc(t.held.date)}. Later changes are not in it.</p>`;
  if (whole && S.standing?.on) return `<p class="dim">Which squares have to be shown again is as of ${esc(t.held.date)}; the panel above has today’s count.</p>`;
  return `<p class="words"><b>${still} of the ${closed.length} closed checks still hold${still === 1 && closed.length === 1 ? 's' : ''}.</b>${n('To renew') ? ` The other ${n('To renew')} passed once, but have to be shown again: code they rest on has changed, or the proof can't be confirmed on it. That doesn't mean they are wrong.` : ''}${n('Different') ? ` In ${n('Different')} a later flight disagreed.` : ''}</p><p class="dim">Looked at on ${esc(t.held.date)}, for version ${out(`${repoUrl()}/commit/${t.held.commit}`, t.held.commit)}. Later changes are not in it.</p>`;
}
function goalCore(t) {
  return holdWords(t, t.cells, true) + legend() + S.records.milestones.map(m => group(to([m.id]), `${esc(MILE[m.id]?.[0] || m.title)}`, `${MILE[m.id]?.[1] || (t.done_when[m.id] || '') + '.'}`, t.cells.filter(c => c[1] === m.id))).join('');
}
function mileCore(t, id) {
  const cells = t.cells.filter(c => c[1] === id), areas = [...new Set(cells.map(c => c[5]))];
  return holdWords(t, cells) + legend()
    + areas.map(a => group(to([id, a]), esc(a), t.areas[a], cells.filter(c => c[5] === a))).join('');
}
function areaCore(t, id, area) {
  const cells = sorted(t.cells.filter(c => c[1] === id && c[5] === area));
  return cells.map(c =>
    row(to([id, area, c[0]]), stands(c), `<b>${esc(titleOf(c[0]) || c[4])}</b> <span class="faint">${esc(c[0])}</span>`, `<span class="say ${stands(c)}">${stands(c) === 'renew' ? '↻ To be shown again' : `${markOf(c[2])} ${esc(PLAIN[c[2]] || c[2])}`}</span> · ${esc(c[6])}`, '')).join('');
}
// What only some readers want stands behind one line that says what it is.
const fold = (key, title, body) => body ? det('fold:' + location.hash + key, 'fold', `<span>${title}</span>`, body) : '';
// A long text: its first sentence or two, the rest on request.
function brief(key, text) {
  if (text.length < 260) return words(text);
  const cut = text.slice(0, 240), end = Math.max(cut.lastIndexOf('. '), cut.lastIndexOf('; '));
  return `<div class="words"><p>${esc(end > 80 ? text.slice(0, end + 1) : cut.slice(0, cut.lastIndexOf(' ')) + '…')}</p></div>${fold(key, 'Read all of it', words(text))}`;
}
const verdict = (sq, name, text, more) => `<div class="verdict ${sq}"><i class="sq ${sq}"></i><div><b>${markOf(name) ? markOf(name) + ' ' : ''}${esc(PLAIN[name] || name)}</b> <span class="tag">status: ${esc(name)}</span><p>${esc(text)}</p>${more ? `<p class="dim">${more}</p>` : ''}</div></div>`;
// Whether a closed check still holds: one sentence, and what changed behind a fold.
function heldWords(c) {
  if (!CLOSED.includes(c.status) || !c.now) return '';
  const h = c.held || {}, since = h.date ? ` <span class="dim">Looked at on ${esc(h.date)}, for version ${out(`${repoUrl()}/commit/${h.commit}`, h.commit.slice(0, 7))}.</span>` : '';
  const why = {old: 'Code it rests on has changed since it was shown.', ground: 'Code that every game runs through has changed since it was shown.'}[h.state] || 'We can’t confirm it on the newer version.';
  const say = {Final: '<b>Still holds.</b> Confirmed on a release.', Prefinal: '<b>Still holds.</b> It is ready for the next release.', Different: '<b>A later flight disagreed.</b>',
    'To renew': `<b>To be shown again.</b> ${why} That doesn’t mean it is wrong.`}[c.now];
  return say ? `<h3>Does it still hold?</h3><p class="words">${say}${since}</p>${c.now === 'To renew' && h.changes ? fold('since', 'What changed since', h.changes.split('; ').map(x => { const m = /^([0-9a-f]{7,8}) (.+)$/.exec(x); return `<p class="words">${m ? `${esc(m[2])} ${out(`${repoUrl()}/commit/${m[1]}`, m[1])}` : esc(x)}</p>`; }).join('')) : ''}` : '';
}
function checkCore(path) {
  const c = fetched({check: path[2]});
  if (waiting(c)) return waiting(c);
  const variants = [...new Set(c.runs.map(r => r.variant))];
  // Away from home the recordings cannot be opened, so what a run showed is told in place.
  const runRow = r => me.public ? fold('run' + r.key, `${markOf(r.status) || ''} ${esc(PLAIN[r.status] || r.status)} <span class="dim">${esc(r.key)}</span>`, `${r.actual ? `<p class="words">${esc(r.actual)}</p>` : ''}${r.first_difference ? `<p class="words"><b>First difference:</b> ${esc(r.first_difference)}</p>` : ''}<dl class="setup">${[['status', r.status], ['date', r.date], ['our build', r.openbc_build], ['scene', r.variant]].filter(x => x[1]).map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl><p class="dim">The summary is public. The recording stays in the lab.</p>`) : row(to([...path, r.key]), RUNSQ[r.status] || 'open', `<b>${esc(r.status)}</b> <span class="faint">${esc(r.key)}</span>`, `<span class="one" style="display:block">${esc(r.actual || r.first_difference)}</span>`, '');
  const tally = l => Object.entries(l.reduce((n, r) => ((n[r.status] = (n[r.status] || 0) + 1), n), {})).map(([k, n]) => `${n} ${k.toLowerCase()}`).join(', ');
  const todo = /\b(?:To do|Not yet|Still to do|Left to do)\s*:\s*(.+?)(?:\. |\.?$)/.exec(c.known);
  return verdict(stands(['', '', c.status, c.finding, '', '', '', '', c.now]), c.status, c.why, c.main && c.main !== c.status ? `main still says “${esc(c.main)}”.` : '') + heldWords(c)
    + (c.page ? `<p class="words">${out(`${repoUrl()}/blob/${c.commit}/${c.page}`, 'Its full page, with every run and the proof')}</p>` : '')
    + (todo ? `<h3>Still to do</h3><p class="words">${esc(todo[1][0].toUpperCase() + todo[1].slice(1))}</p>` : '')
    + `<h3>What we saw</h3>${c.summary ? `<p class="words">${esc(c.summary)}</p>${fold('known', 'The details', c.known && words(c.known))}` : c.known ? brief('known', c.known) : `<p class="quiet">Nobody has written a summary yet. The test: ${esc(c.do || 'not described')}.</p>`}`
    + `<h3>It passes when</h3><p class="words">${esc(c.expect)}</p>`
    + (c.runs.length ? `<h3>${plural(c.runs.length, 'test run')}</h3>${c.runs.length <= 4 ? c.runs.map(runRow).join('') : variants.map(v => { const l = c.runs.filter(r => r.variant === v); return fold('v' + v, `${esc((v || 'Runs').replace(/-/g, ' '))} <span class="dim">${esc(tally(l))}</span>`, l.map(runRow).join('')); }).join('')}` : '')
    + '<div class="folds">' + (c.do && c.summary ? fold('do', 'How it is tested', `<p class="words">${esc(c.do)}</p>`) : '') + (c.proof ? fold('proof', 'The proof', words(c.proof.proof)) : '')
    + fold('rules', `What the original's code decides <span class="dim">${c.rules.length}</span>`, c.rules.map(r => `<div class="row"><span class="grow words">${esc(r.rule)}<span class="why" style="display:block">Ours: ${esc({same: 'the same', differs: 'different', unread: 'there, not compared yet'}[r.decides] || (r.there === 'not-ours' ? 'the player\'s game decides this' : r.there || 'not said'))}</span></span></div>`).join(''))
    + fold('past', `How it got here <span class="dim">${c.changes.length}</span>`, c.changes.slice().reverse().map(x => `<div class="row"><span class="num faint">${day(x.at)}</span><span class="grow words"><b>${esc(x.status)}</b><span class="why" style="display:block">${esc(x.why)} ${out(repoUrl() + '/commit/' + x.commit, x.commit)}</span></span></div>`).join(''))
    + fold('where', 'Code and links', [c.ref && `Original: ${out(c.reference + c.ref, c.source || c.ref)}`, c.hook && `Ours: ${out(`${repoUrl()}/blob/${c.commit}/${c.hook}`, c.hook)}`, c.issue && `Issue ${out(`${repoUrl()}/issues/${c.issue}`, '#' + c.issue)}`, c.remark && esc(c.remark)].filter(Boolean).map(x => `<p class="words">${x}</p>`).join('')) + '</div>';
}
function runCore(path) {
  const r = fetched({check: path[2], run: path[3]});
  if (waiting(r)) return waiting(r);
  const setup = [['date', r.date], ['original', r.reference_build], ['our build', r.openbc_build], ['mission', r.mission], ['map', r.system], ['ships', r.ships], ['players', r.peers], ['network', r.network], ['scene', r.scene], ['recording', r.named]].filter(x => x[1]);
  const unlike = s => new Set(s.answers).size > 1;
  const steps = !me.signed_in ? signText('the recording') : !r.recordings ? '<p class="quiet">Its recording is not on this PC.</p>'
    : r.steps.length ? r.steps.map((s, i) => row(to([...path, 'step ' + (i + 1)]), '', `${i + 1}. ${esc(s.what)}`, unlike(s) ? '≠ ' + r.of.map((o, k) => `${esc(SERVER[o.server] || o.name)}: ${esc(s.answers[k] ?? 'never got here')}`).join(', ') : '', unlike(s) ? '' : esc(s.answers[0]))).join('') : '<p class="quiet">It has files, but no steps.</p>';
  const files = me.signed_in ? (r.folders || []).map((f, i) => f.files.map(n => row(to([...path, `file ${i + 1} ${n}`]), '', esc(n), `${esc(SERVER[f.server] || '')} ${esc(f.name)}`, '')).join('')).join('') : '';
  const more = [['What went in', r.inputs], ['What was expected', r.expected], ['How far apart still counts as the same', r.tolerance], ['The scene', r.scene_about]].filter(x => x[1]);
  return verdict(RUNSQ[r.status] || 'open', r.status, r.meaning, '')
    + (r.actual ? `<h3>What happened</h3>${brief('actual', r.actual)}` : '') + (r.first_difference ? `<h3>First difference</h3>${brief('first', r.first_difference)}` : '') + (r.decision ? `<h3>What we made of it</h3>${brief('decision', r.decision)}` : '')
    + `<h3>Step by step</h3>${steps}<div class="folds">`
    + fold('setup', 'How it was set up', more.map(([k, v]) => `<h3>${k}</h3>${words(v)}`).join('') + `<dl class="setup">${setup.map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl>`)
    + fold('files', 'Raw files', files) + '</div>';
}
function stepCore(path) {
  if (!me.signed_in) return signText('the recording');
  const file = /^file (\d+) (.+)$/.exec(path[4]);
  if (file) {
    const f = fetched({check: path[2], run: path[3], of: file[1] - 1, file: file[2]});
    return waiting(f) || `<p class="dim">${esc(SERVER[f.server] || '')} ${esc(f.folder)}${f.cut ? ' · only its beginning' : ''}</p><pre class="full">${esc(f.text)}</pre>`;
  }
  const s = fetched({check: path[2], run: path[3], step: parseInt(path[4].slice(5), 10) - 1});
  if (waiting(s)) return waiting(s);
  const cols = s.of.map((o, i) => `<th>${esc(SERVER[o.server] || 'recording')}${s.of.length > 2 ? ' ' + (i + 1) : ''}</th>`).join('');
  const grid = rows => `<div class="scroll"><table class="steptable"><thead><tr><th></th>${cols}</tr></thead><tbody>${rows.map(r => `<tr><td>${esc(r[0])}</td>${r.slice(1).map(v => `<td class="num" style="white-space:normal">${esc(v || '–')}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
  const all = s.screens.map(w => ({who: w.who, rows: w.rows.filter(r => r.slice(1).some(Boolean))})), pair = s.of.length > 1;
  const unlike = r => new Set(r.slice(1)).size > 1, off = all.reduce((n, w) => n + w.rows.filter(unlike).length, 0), total = all.reduce((n, w) => n + w.rows.length, 0);
  if (!pair) return `<h3>“${esc(s.what)}”</h3>` + all.map(w => `<h3>${esc(w.who)}'s screen</h3>${grid(w.rows)}`).join('');
  return `<h3>“${esc(s.what)}”: ${off ? `${off} of ${total} values differ` : `all ${total} values are the same`}</h3>`
    + (off ? '<p class="dim">Small gaps are normal: the original also varies from run to run.</p>' : '')
    + all.map(w => w.rows.some(unlike) ? `<h3>${esc(w.who)}'s screen</h3>${grid(w.rows.filter(unlike))}` : '').join('')
    + '<div class="folds">' + fold('same', `What is the same <span class="dim">${total - off}</span>`, all.map(w => `<h3>${esc(w.who)}'s screen</h3>${grid(w.rows.filter(r => !unlike(r)))}`).join('')) + '</div>';
}

/* ---- the boxes around it ---- */
// [kind, name, what it is, right-hand note] of each level down to the open one
function levels(t, path) {
  const [mile, area, id, run, step] = path, closed = cells => `${cells.filter(c => CLOSED.includes(c[2])).length} of ${cells.length} closed`;
  const all = [['The goal', 'OpenBC plays like the original', t.goal, closed(t.cells)]];
  const m = S.records.milestones.find(x => x.id === mile), cell = id && cellOf(id);
  if (mile) all.push(['Milestone ' + mile, MILE[mile]?.[0] || m?.title || mile, `${MILE[mile] ? MILE[mile][1] + ' ' : ''}Done when: ${t.done_when[mile] || 'not written down'}.`, closed(t.cells.filter(c => c[1] === mile))]);
  if (area) all.push(['Area', area, t.areas[area] || '', closed(t.cells.filter(c => c[1] === mile && c[5] === area))]);
  if (id) all.push(['Check ' + id, titleOf(id) || (cell ? cell[4] : id), titleOf(id) ? ASK[id][1] : '', cell ? cell[2] : '']);
  if (run) {
    const r = kept.get(`${me.signed_in}|${new URLSearchParams({check: id, run})}`);
    all.push(['Run', run, 'One try, on the original and on ours.', r?.status || '']);
  }
  if (step) all.push(step.startsWith('file ') ? ['File', step.replace(/^file \d+ /, ''), 'As the test tools wrote it.', '']
    : ['Step', step.slice(5), 'One order to the test pilot, and what each screen showed after it.', '']);
  return all;
}
// The names of the dolls beside the open one, in the order the level above lists them.
function beside(t, path) {
  const [mile, area, id, run, step] = path;
  if (step) {
    const r = kept.get(`${me.signed_in}|${new URLSearchParams({check: id, run})}`);
    return step.startsWith('step ') && r?.steps ? r.steps.map((_, i) => `step ${i + 1}`) : [];
  }
  if (run) return (kept.get(`${me.signed_in}|${new URLSearchParams({check: id})}`)?.runs || []).map(r => r.key);
  if (id) return sorted(t.cells.filter(c => c[1] === mile && c[5] === area)).map(c => c[0]);
  if (area) return [...new Set(t.cells.filter(c => c[1] === mile).map(c => c[5]))];
  return mile ? S.records.milestones.map(m => m.id) : [];
}
function neighbours(t, path) {
  const list = beside(t, path), i = list.indexOf(path[path.length - 1]);
  return {i, n: list.length, before: i > 0 ? to([...path.slice(0, -1), list[i - 1]]) : '', after: i >= 0 && i < list.length - 1 ? to([...path.slice(0, -1), list[i + 1]]) : ''};
}
function dolls() {
  const t = outline(), whole = dollPath().slice(0, 5), path = me.public ? whole.slice(0, 3) : whole, kept_ = whole.length > path.length;       // a link into a recording leads a visitor to its check
  if (!t) return panel('', 'Every check', 'records', '<p class="quiet">Reading…</p>');
  // A step needs its run, and a run its check, for the boxes around them.
  if (path[3]) fetched({check: path[2]});
  if (path[4]) fetched({check: path[2], run: path[3]});
  const known = !path[0] || (t.cells.some(c => c[1] === path[0] && (!path[1] || c[5] === path[1]) && (!path[2] || c[0] === path[2])));
  if (!known) return `<div class="doll core"><p>There is no such check in the records now.</p><p><a href="${to([])}">Back to all of them</a></p></div>`;
  const core = [() => goalCore(t), () => mileCore(t, path[0]), () => areaCore(t, path[0], path[1]), () => checkCore(path), () => runCore(path), () => stepCore(path)][path.length]();
  const all = levels(t, path), near = neighbours(t, path);
  const nav = path.length && near.n > 1 ? `<span class="right">${near.before ? `<a href="${near.before}" data-f="before" aria-label="the one before">←</a> ` : ''}<span class="num">${near.i + 1} of ${near.n}</span>${near.after ? ` <a href="${near.after}" data-f="after" aria-label="the next one">→</a>` : ''}</span>` : '';
  return (kept_ ? '<p class="lc-note">The summary is public. The recording stays in the lab, so this is the check it belongs to.</p>' : '') + all.reduceRight((inner, [kind, name, about, right], i) => {
    const last = i === all.length - 1;
    return `<div class="doll ${last ? 'core' : ''}"><div class="dollhead"><span class="kind">${kind}</span>${last ? `<h2>${esc(name)}</h2>${nav || `<span class="right num">${esc(right)}</span>`}` : `<a href="${to(path.slice(0, i))}" data-f="up${i}">${esc(name)}</a><span class="right num">${esc(right)}</span>`}</div>${about ? `<p class="about">${esc(about)}</p>` : ''}${last ? core : inner}</div>`;
  }, '') + (path.length ? '<p class="note faint">Keys: ← → the one beside, Esc one level out.</p>' : '');
}
function dollKey(key) {
  const path = me.public ? dollPath().slice(0, 3) : dollPath();
  if (!path.length || !top_) return false;
  const near = neighbours(top_, path), go = key === 'Escape' ? to(path.slice(0, -1)) : key === 'ArrowLeft' ? near.before : key === 'ArrowRight' ? near.after : '';
  if (go) location.hash = go;
  return !!go;
}
