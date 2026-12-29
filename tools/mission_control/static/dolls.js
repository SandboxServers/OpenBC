'use strict';
/* Progress, opened level by level, each inside the last like nesting dolls:
   goal > milestone > area > check > run > step (or a file) of its recording.
   The address holds the path, so "back", a reload and a link to one level all work. */
const CLOSED = ['Matched', 'Proven', 'Excluded', 'Deviation'];
const stands = c => c[3] === 'seen' || c[2] === 'Different' ? 'seen' : c[3] === 'fixed' ? 'fixed' : CLOSED.includes(c[2]) ? 'done' : c[2] === 'Open' ? 'open' : 'doing';
const RANK = {seen: 0, fixed: 1, done: 2, doing: 3, open: 4};
const KEY = [['done', 'closed'], ['doing', 'under way'], ['fixed', 'fix not yet flown'], ['seen', 'differs, not fixed'], ['open', 'not started']];
const RUNSQ = {Matched: 'done', Different: 'seen', Deviation: 'fixed', 'In progress': 'doing', Inconclusive: 'open'};
const SERVER = {stock: 'original', ours: 'OpenBC'};

const dollPath = () => {
  try { return location.hash.slice(1).split('/').slice(1).map(decodeURIComponent).filter(Boolean); } catch { return []; }
};
const to = path => '#' + ['progress', ...path].map(encodeURIComponent).join('/');
let top_ = null, topOf = '';
const kept = new Map();         // what was asked for -> the answer, or 'asked', or {failed}
const cellOf = id => top_?.cells.find(c => c[0] === id);
const toCheck = id => { const c = cellOf(id); return c ? to([c[1], c[5], id]) : to([]); };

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
function goalCore(t) {
  return legend() + S.records.milestones.map(m => group(to([m.id]), `${m.id} ${esc(m.title)}`, `Done when: ${t.done_when[m.id] || 'not written down'}.`, t.cells.filter(c => c[1] === m.id))).join('');
}
function mileCore(t, id) {
  const cells = t.cells.filter(c => c[1] === id), areas = [...new Set(cells.map(c => c[5]))];
  return `<p class="dim">${cells.length} checks in ${areas.length} areas: ${inWords(cells)}.</p>` + legend()
    + areas.map(a => group(to([id, a]), esc(a), t.areas[a], cells.filter(c => c[5] === a))).join('');
}
function areaCore(t, id, area) {
  const cells = sorted(t.cells.filter(c => c[1] === id && c[5] === area));
  return `<p class="dim">${cells.length} checks: ${inWords(cells)}.</p>` + cells.map(c =>
    row(to([id, area, c[0]]), stands(c), `<b>${esc(c[0])}</b> ${esc(c[4])}`, `<b>${esc(c[2])}.</b> ${esc(c[6])}`, '')).join('');
}
function checkCore(path) {
  const c = fetched({check: path[2]});
  if (waiting(c)) return waiting(c);
  const last = c.changes[c.changes.length - 1], variants = [...new Set(c.runs.map(r => r.variant))];
  const part = (title, body) => body ? `<h3>${title}</h3>${body}` : '';
  const line = r => r.actual || r.first_difference || 'nothing was written down';
  return `<div class="verdict"><i class="sq ${stands(['', '', c.status, c.finding])}"></i><div><b>${esc(c.status)}</b> <span class="dim">${esc(c.meaning)}.</span><p>${esc(c.why)}</p>
      <p class="dim">${last ? `In this state since ${day(last.at)}. ` : ''}${c.main === c.status ? 'main says the same.' : c.main ? `main still says “${esc(c.main)}”: this newer record is not merged yet.` : 'main does not have this check yet.'}</p></div></div>
    ${part('What has to come out', `<p class="words">${esc(c.expect)}</p>`)}
    ${part('What is known', c.known ? words(c.known) : '<p class="quiet">Nothing is written down yet.</p>')}
    ${c.proof ? part(`The proof: ${esc(c.way || c.proof.way)}`, words(c.proof.proof)) : ''}
    ${c.finding ? part('The difference', `<p class="words">${esc(c.finding_means)}.${c.build ? ` Build ${esc(c.build)}.` : ''}</p>`) : ''}
    ${part(`Runs on record: ${c.runs.length}`, c.runs.length ? variants.map(v => `${variants.length > 1 || v ? `<p class="dim" style="margin-top:8px">${esc(v || 'no variant named')}</p>` : ''}${c.runs.filter(r => r.variant === v).map(r => row(to([...path, r.key]), RUNSQ[r.status] || 'open', `<b>${esc(r.key)}</b> ${esc(r.status)}`, esc(line(r)), esc(r.date))).join('')}`).join('')
      : `<p class="quiet">None. ${c.proof ? 'The proof above stands in for them.' : c.status === 'Open' ? 'Nobody has worked on it yet.' : 'What is known comes from the text above.'}</p>`)}
    ${c.rules.length ? part('What the original\'s code decides here', c.rules.map(r => `<div class="row"><span class="grow words">${esc(r.rule)}<span class="why" style="display:block">Ours: ${esc({same: 'the same', differs: 'different', unread: 'there, not compared yet'}[r.decides] || (r.there === 'not-ours' ? 'the player\'s game decides it, not the server' : r.there || 'not said'))}${r.remark ? '. ' + esc(r.remark) : ''}</span></span></div>`).join('')) : ''}
    ${part('How it got here', c.changes.slice().reverse().map(x => `<div class="row"><span class="num faint">${day(x.at)}</span><span class="grow words"><b>${esc(x.status)}</b>${x.finding ? ` (${esc(x.finding)})` : ''}<span class="why" style="display:block">${esc(x.why)} · ${out(repoUrl() + '/commit/' + x.commit, x.commit)}</span></span></div>`).join(''))}
    ${part('Where to look', [c.ref && `original: ${out(c.reference + c.ref, c.source || c.ref)}`, c.hook && `ours: ${out(`${repoUrl()}/blob/${c.commit}/${c.hook}`, c.hook)}`, c.issue && `issue ${out(`${repoUrl()}/issues/${c.issue}`, '#' + c.issue)}`, c.remark && esc(c.remark)].filter(Boolean).map(x => `<p class="words">${x}</p>`).join(''))}`;
}
function runCore(path) {
  const r = fetched({check: path[2], run: path[3]});
  if (waiting(r)) return waiting(r);
  const part = (title, text) => text ? `<h3>${title}</h3>${words(text)}` : '';
  const setup = [['date', r.date], ['original', r.reference_build], ['our build', r.openbc_build], ['mission', r.mission], ['map', r.system], ['ships', r.ships], ['players', r.peers], ['network', r.network], ['scene', r.scene], ['recording', r.named]].filter(x => x[1]);
  const steps = !me.signed_in ? signText('the recordings') : !r.recordings ? '<p class="quiet">The recording this run names is not on this PC any more, or is named in a way this page cannot follow.</p>'
    : r.steps.length ? r.steps.map((s, i) => row(to([...path, 'step ' + (i + 1)]), '', `${i + 1}. ${esc(s.what)}`, r.of.map((o, k) => `${esc(SERVER[o.server] || o.name)}: ${esc(s.answers[k] ?? 'never got here')}`).join(' · '), '')).join('') : '<p class="quiet">This recording has no steps, only files.</p>';
  const files = me.signed_in ? (r.folders || []).map((f, i) => f.files.map(n => row(to([...path, `file ${i + 1} ${n}`]), '', esc(n), `${esc(SERVER[f.server] || '')} ${esc(f.name)}`, '')).join('')).join('') : '';
  return `<div class="verdict"><i class="sq ${RUNSQ[r.status] || 'open'}"></i><div><b>${esc(r.status)}</b> <p>${esc(r.meaning)}</p></div></div>
    ${part('What came out', r.actual)}${part('The first difference', r.first_difference)}${part('What was made of it', r.decision)}
    ${part('What was put in', r.inputs)}${part('What was expected', r.expected)}${part('How far apart is still the same', r.tolerance)}
    ${part('The scene that was flown', r.scene_about)}
    <h3>How it was set up</h3><dl class="setup">${setup.map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl>
    <h3>Step by step</h3>${steps}${files ? det('files:' + path.join('/'), '', '<div class="row dim">The recording\'s own files ▸</div>', files) : ''}`;
}
function stepCore(path) {
  if (!me.signed_in) return signText('the recordings');
  const file = /^file (\d+) (.+)$/.exec(path[4]);
  if (file) {
    const f = fetched({check: path[2], run: path[3], of: file[1] - 1, file: file[2]});
    return waiting(f) || `<p class="dim">${esc(SERVER[f.server] || '')} ${esc(f.folder)}${f.cut ? ' · only its beginning' : ''}</p><pre class="full">${esc(f.text)}</pre>`;
  }
  const s = fetched({check: path[2], run: path[3], step: parseInt(path[4].slice(5), 10) - 1});
  if (waiting(s)) return waiting(s);
  const cols = s.of.map((o, i) => `<th>${esc(SERVER[o.server] || 'recording')}${s.of.length > 2 ? ' ' + (i + 1) : ''}</th>`).join('');
  return `<p class="words">The pilot was told “${esc(s.what)}”. ${s.of.map((o, i) => `${esc(SERVER[o.server] || o.name)}: ${esc(s.answers[i] || 'no answer')}${s.seconds[i] === null ? '' : ` after ${s.seconds[i]} s`}`).join('; ')}.</p>
    ${s.of.length > 1 ? '<p class="dim">≠ marks values that are not written alike. That alone is no fault: the original also varies between its own runs, and the run\'s verdict above allows for it.</p>' : ''}
    ${s.screens.map(w => `<h3>What ${esc(w.who)}'s screen had at the end of it</h3><div class="scroll"><table class="steptable"><thead><tr><th></th>${cols}</tr></thead><tbody>${w.rows.filter(r => r.slice(1).some(Boolean)).map(r => {
      const unlike = new Set(r.slice(1)).size > 1;
      return `<tr class="${unlike ? 'unlike' : ''}"><td>${unlike ? '≠ ' : ''}${esc(r[0])}</td>${r.slice(1).map(v => `<td class="num" style="white-space:normal">${esc(v || '–')}</td>`).join('')}</tr>`;
    }).join('')}</tbody></table></div>`).join('')}`;
}

/* ---- the boxes around it ---- */
// [kind, name, what it is, right-hand note] of each level down to the open one
function levels(t, path) {
  const [mile, area, id, run, step] = path, closed = cells => `${cells.filter(c => CLOSED.includes(c[2])).length} of ${cells.length} closed`;
  const all = [['The goal', 'OpenBC plays like the original', t.goal, closed(t.cells)]];
  const m = S.records.milestones.find(x => x.id === mile), cell = id && cellOf(id);
  if (mile) all.push(['Milestone', `${mile} ${m?.title || ''}`, `Done when: ${t.done_when[mile] || 'not written down'}.`, closed(t.cells.filter(c => c[1] === mile))]);
  if (area) all.push(['Area', area, t.areas[area] || '', closed(t.cells.filter(c => c[1] === mile && c[5] === area))]);
  if (id) all.push(['Check', id, cell ? cell[4] : '', cell ? cell[2] : '']);
  if (run) {
    const r = kept.get(`${me.signed_in}|${new URLSearchParams({check: id, run})}`);
    all.push(['Run', run, 'One time this was tried: the same thing done on the original and on ours, or on one of them.', r?.status || '']);
  }
  if (step) all.push(step.startsWith('file ') ? ['File', step.replace(/^file \d+ /, ''), 'What the test tools wrote down during this run, as it is.', '']
    : ['Step', step.slice(5), 'One order to the test pilot, and what every player\'s screen had when it was carried out.', '']);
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
  const t = outline(), path = dollPath().slice(0, 5);
  if (!t) return panel('', 'Every check', 'records', '<p class="quiet">Reading…</p>');
  // A step needs its run, and a run its check, for the boxes around them.
  if (path[3]) fetched({check: path[2]});
  if (path[4]) fetched({check: path[2], run: path[3]});
  const known = !path[0] || (t.cells.some(c => c[1] === path[0] && (!path[1] || c[5] === path[1]) && (!path[2] || c[0] === path[2])));
  if (!known) return `<div class="doll core"><p>There is no such check in the records now.</p><p><a href="${to([])}">Back to all of them</a></p></div>`;
  const core = [() => goalCore(t), () => mileCore(t, path[0]), () => areaCore(t, path[0], path[1]), () => checkCore(path), () => runCore(path), () => stepCore(path)][path.length]();
  const all = levels(t, path), near = neighbours(t, path);
  const nav = path.length && near.n > 1 ? `<span class="right">${near.before ? `<a href="${near.before}" data-f="before" aria-label="the one before">←</a> ` : ''}<span class="num">${near.i + 1} of ${near.n}</span>${near.after ? ` <a href="${near.after}" data-f="after" aria-label="the next one">→</a>` : ''}</span>` : '';
  return all.reduceRight((inner, [kind, name, about, right], i) => {
    const last = i === all.length - 1;
    return `<div class="doll ${last ? 'core' : ''}"><div class="dollhead"><span class="kind">${kind}</span>${last ? `<h2>${esc(name)}</h2>${nav || `<span class="right num">${esc(right)}</span>`}` : `<a href="${to(path.slice(0, i))}" data-f="up${i}">${esc(name)}</a><span class="right num">${esc(right)}</span>`}</div><p class="about">${esc(about)}</p>${last ? core : inner}</div>`;
  }, '') + (path.length ? '<p class="note faint">Keys: ← → the one beside, Esc one level out.</p>' : '');
}
function dollKey(key) {
  const path = dollPath();
  if (!path.length || !top_) return false;
  const near = neighbours(top_, path), go = key === 'Escape' ? to(path.slice(0, -1)) : key === 'ArrowLeft' ? near.before : key === 'ArrowRight' ? near.after : '';
  if (go) location.hash = go;
  return !!go;
}
