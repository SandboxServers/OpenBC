'use strict';
// "Still true?": which of the results we rely on still hold on main and on the next batch.
let holdsData = null, holdsAsked = 0, holdsTarget = 0;
const HOLDS = {
  differs: ['bad', '✕', 'flown again: no longer the same'],
  old: ['bad', '▲', 'code it rests on has changed'],
  unknown: ['warn', '?', 'no build recorded'],
  ground: ['dim', '~', 'only common code changed'],
  holds: ['good', '✓', 'still holds'],
};
function holdsFetch() {
  if (Date.now() - holdsAsked < (holdsData && holdsData.report && !holdsData.making ? 60000 : 8000)) return;
  holdsAsked = Date.now();
  api('api/holds').then(d => { holdsData = d; draw(); }, () => {});
}
// A match takes three pairs of runs.
function holdsNeed(j) {
  if (j['on disk'] >= 3) return `<span class="good">${j['on disk']} runs of ours already on disk: grade them, don’t fly</span>`;
  return j.originals ? `fly ${j.ours} of ours and ${j.originals} of the original` : `fly ${j.ours} of ours; the original’s runs are on disk`;
}
const holdsMark = s => `<span class="${HOLDS[s][0]}">${HOLDS[s][1]}</span>`;
const holdsChange = c => `<li><code>${esc(c.commit)}</code> ${esc(c.subject)}${c.missing ? ' <span class="warn">(in the proven build, not in this one)</span>' : ''} <span class="faint">${esc(c.changes.join(', '))}${c.count > c.changes.length ? ` and ${c.count - c.changes.length} more` : ''}</span></li>`;

// How fine a match can see: coarse ones look weaker.
const holdsCoarse = v => v.fineness > 0.25;
function holdsFine(v) {
  if (!v.fineness) return '';
  return `<span class="${holdsCoarse(v) ? 'warn' : 'dim'}">${holdsCoarse(v) ? '◔ coarse: ' : ''}${v.pairs} pairs of runs; a difference that shows in fewer than ${Math.round(100 * v.fineness)}% of games could easily have been missed.</span>`;
}

function holdsCheck(v, name) {
  const changes = v.own.length ? v.own : v.ground;
  const builds = [...new Set(v.variants.flatMap(x => x.builds))];
  const how = {pairs: 'compared against the original', test: 'by a test of our own', audit: 'by going through everything',
    source: 'from the original’s source', 'our test': 'a fix that only our own test holds', packets: 'from recorded messages', statistics: 'from many runs', hand: 'looked at by a person'}[v.by] || v.by;
  return `<details data-k="holds:${name}:${esc(v.id)}"><summary>${holdsMark(v.state)}${holdsCoarse(v) ? '<span class="warn" title="coarse match">◔</span>' : ''} <b>${esc(v.id)}</b> <span class="dim">${esc(v.action)}</span></summary>
    <div style="margin:2px 0 8px 18px"><p class="dim">Recorded as ${esc(v.status)}${v.finding ? ', finding ' + esc(v.finding) : ''}, ${how}${builds.length ? `, on build ${esc(builds.join(', '))}` : ''}. ${esc(v.why.join(' '))} <a href="${toCheck(v.id)}">The check</a></p>
    <p>${holdsFine(v)}</p>${v.renewed ? `<p class="dim">Flown again: ${esc(v.renewed.map(f => `${f.scene.split(' ')[0]}, ${f.pairs} pairs on ${f.builds.join(' ')}`).join('; '))}.</p>` : ''}
    ${changes.length ? `<ul style="margin-left:16px">${changes.slice(0, 12).map(holdsChange).join('')}</ul>${changes.length > 12 ? `<p class="faint">and ${changes.length - 12} more commits</p>` : ''}` : ''}</div></details>`;
}

// How much the original varies by itself, and whether ours goes beyond that.
function holdsSpread(spread) {
  if (!spread) return '<p class="quiet">Not worked out yet.</p>';
  const judged = spread.scenes.filter(s => s.ours), more = judged.filter(s => s.ours['more often']);
  const conditions = spread.scenes.flatMap(s => s.conditions.map(c => ({s, c}))), odd = conditions.filter(x => x.c['more often']);
  const share = (k, n) => `${k} of ${n}`;
  const row = s => {
    const o = s.ours;
    return `<tr><td>${o ? (o['more often'] ? '<span class="bad">▲</span>' : '<span class="good">✓</span>') : '<span class="faint">–</span>'} ${esc(s.scene)}</td>
      <td class="num">${o ? share(o['runs with new'], o.runs) : '–'}</td><td class="num">${o ? share(o['original runs with new'], o['original runs']) : s['original runs'] + ' runs'}</td>
      <td class="faint">${o ? `${esc(o.builds.join(' '))}${o.behind ? `, ${o.behind} changes old` : ''}` : 'too few runs of ours'}</td></tr>`;
  };
  const values = more.map(s => `<p><b>${esc(s.scene)}</b></p><ul style="margin-left:16px">${s.ours.bigger.map(b => `<li>${esc(b.value)}: <span class="num">${share(b.new, b.of)}</span> <span class="faint">(original ${share(b['original new'], b['original of'])})</span></li>`).join('') || '<li class="faint">no single value stands out</li>'}</ul>`).join('');
  return `<p style="font-size:15px">${more.length ? `In <b class="bad">${more.length}</b> of ${judged.length} scenes our runs show things the original never showed, more often than its own runs do.` : `In none of ${judged.length} scenes do our runs stray further than the original’s own runs.`}</p>
    <p class="dim">This sees what lies outside everything the original did, not a shift inside its spread. It is a description, not a verdict.</p>
    <details data-k="holds:spread"><summary class="dim">Scene by scene</summary><div class="scroll"><table><thead><tr><th>scene</th><th>ours with something new</th><th>original’s own</th><th>our build</th></tr></thead><tbody>${[...spread.scenes].sort((a, b) => !!b.ours?.['more often'] - !!a.ours?.['more often']).map(row).join('')}</tbody></table></div></details>
    ${more.length ? `<details data-k="holds:values"><summary class="dim">What differs</summary>${values}</details>` : ''}
    <details data-k="holds:conditions"><summary class="dim">Does speed, drawing, the machine or a bot change the original? ${odd.length ? `In ${odd.length} of ${conditions.length} comparisons it shows.` : `Not in any of ${conditions.length} comparisons.`}</summary>
      ${odd.map(x => `<p>${esc(x.s.scene)}: ${esc(x.c.other)} against ${esc(x.c.base)}, <span class="num">${share(x.c['runs with new'], x.c.runs)}</span> runs with something new, the others ${share(x.c['original runs with new'], x.c['original runs'])}</p>`).join('')}</details>
    <p class="faint">Worked out ${age(spread.made)} ago from recordings on this PC.</p>`;
}

// What was tried at all.
function holdsAtlas(t) {
  if (!t) return '<p class="quiet">Not worked out yet.</p>';
  const d = Object.fromEntries(t.atlas.dimensions.map(x => [x.dimension, x]));
  const never = x => x.rows.filter(r => !r.stock && !r.ours).map(r => r.value);
  const blind = t.atlas.blind || [];
  return `<p style="font-size:15px">A match would not see ${blind.length} kinds of thing. The most visible to a player: ${blind[0] ? esc(blind[0].what.toLowerCase()) : 'none'}.</p>
    <details data-k="holds:blind"><summary>What a match would not see, the most visible first</summary>${blind.map(x => `<details data-k="holds:blind:${esc(x.what)}" style="margin-left:14px"><summary>${esc(x.what)}</summary><p class="dim" style="margin-left:14px">${esc(x.detail)}</p></details>`).join('')}</details>
    <p class="dim">Tried so far, by kind (long sessions and recordings without a scene are not counted):</p>
    ${t.atlas.dimensions.map(x => `<details data-k="holds:tried:${x.dimension}"><summary>${esc(x.dimension)} <span class="faint">${x.open ? `${x.rows.length} tried` : `${x.both} on both, ${x.one} on one, ${x.never} never`}</span></summary>
      <div class="scroll"><table><thead><tr><th></th><th>runs on the original</th><th>on ours</th></tr></thead><tbody>${x.rows.map(r => `<tr><td>${!r.stock && !r.ours ? '<span class="bad">▲ </span>' : ''}${esc(r.value)}</td><td class="num">${r.stock || '–'}</td><td class="num">${r.ours || '–'}</td></tr>`).join('')}</tbody></table></div></details>`).join('')}`;
}

// Useful work, and what each machine is trusted for.
function holdsMachines(t) {
  if (!t) return '<p class="quiet">Not worked out yet.</p>';
  const w = t.work, sum = k => w.day.reduce((n, m) => n + m[k], 0);
  const table = rows => `<div class="scroll"><table><thead><tr><th>machine</th><th>flights</th><th>failed</th><th>needed another try</th><th>matched / different against several originals</th><th>named in the records</th></tr></thead><tbody>${rows.map(m => `<tr><td>${esc(m.machine)}</td><td class="num">${m.flights} <span class="faint">in ${m.hours} h</span></td><td class="num">${m.failed || '–'}</td><td class="num">${m['needed another try'] || '–'}</td><td class="num">${m['pairs settled'] ? `${m['pairs settled'] - m['pairs different']} / ${m['pairs different']}` : '–'}</td><td class="num">${m['in the records'] || '–'}</td></tr>`).join('')}</tbody></table></div>`;
  const pass = w.passports.map(p => `<tr><td>${esc(p.machine)}</td><td>${p.kind === 'drawn' ? 'drawn' : p.kind + 'x'}</td><td>${p.good ? '<span class="good">✓ trusted</span>' : '<span class="bad">▲ not</span>'}${p['at once'] ? ` <span class="faint">${p['at once']} at once</span>` : ''}</td><td>${age(p.when)} ago <span class="faint">${esc(p.by)}</span></td>
    <td class="num">${p['first tries failed since']} of ${p['flights since']}</td><td>${p['changes since'].length ? `<details data-k="holds:pass:${p.machine}${p.kind}"><summary class="warn">${p['changes since'].length} changes</summary>${p['changes since'].map(c => `<p class="faint">${esc(c)}</p>`).join('')}</details>` : '<span class="faint">none</span>'}</td></tr>`).join('');
  const o = t.orphans, lost = o ? `<details data-k="holds:orphans"><summary class="dim">${o.orphans} of ${o.runs} runs of ours have no original they can be held against</summary><p>A change of pilot or clock helper leaves older runs without a partner. ${Object.entries(o.why).map(([k, n]) => `${esc(k)}: ${n}`).join(', ')}.</p><p class="faint">Most in ${Object.entries(o.scenes).map(([k, n]) => `${esc(k)} ${n}`).join(', ')}.</p></details>` : '';
  return `<p style="font-size:15px">In the last day ${sum('flights')} flights, ${sum('failed')} failed; <b>${sum('in the records')}</b> of them are named as proof of a result.</p>
    ${lost}
    <details data-k="holds:work"><summary class="dim">By machine, the last day</summary>${table(w.day)}</details>
    <details data-k="holds:workall"><summary class="dim">By machine, since ${age(w.since)} ago</summary>${table(w.all)}</details>
    <details data-k="holds:passports"><summary class="dim">What each machine is trusted for, and what has changed since</summary><div class="scroll"><table><thead><tr><th>machine</th><th>speed</th><th>trust</th><th>found</th><th>first tries failed since</th><th>pilot or clock changes since</th></tr></thead><tbody>${pass}</tbody></table></div></details>`;
}

function holdsPage() {
  holdsFetch();
  const d = holdsData, r = d && d.report;
  if (!r) return panel('', 'Still true?', null, `<p class="quiet">${d && d.failed ? 'Cannot be worked out: ' + esc(d.failed === true ? 'sign in to read why' : d.failed) : 'Being worked out, a minute or two the first time.'}</p>`);
  const t = r.targets[holdsTarget] || r.targets[0];
  const n = s => t.checks.filter(v => v.state === s).length;
  const own = t.checks.filter(v => v.state === 'holds' && ['test', 'audit', 'source', 'our test'].includes(v.by)).length;
  const label = x => x.ref === 'origin/main' ? 'main' : `next batch (${x.ref.replace('origin/', '')})`;
  const pick = r.targets.map((x, i) => `<button type="button" data-holds="${i}" ${i === holdsTarget ? 'aria-current="page" style="border-color:var(--blue)"' : ''}>${esc(label(x))} <span class="faint">${esc(x.target.slice(0, 7))}</span></button>`).join(' ');

  const coarse = t.checks.filter(holdsCoarse).length;
  const stale = d.failed ? `<p class="warn">What follows is from an earlier run: working it out again failed (${esc(d.failed === true ? 'sign in to read why' : d.failed)}).</p>` : '';
  const top = `${stale}<p style="font-size:17px">On ${esc(label(t))}, <b class="good">${n('holds') + n('ground')}</b> of ${t.checks.length} results we rely on still stand; <b class="bad">${n('old')}</b> were measured before code they rest on changed${n('differs') ? `, and <b class="bad">${n('differs')}</b> flown again no longer match` : ''}.</p>
    <p class="dim">That does not make them wrong: nobody has confirmed them on this build.</p>
    <details data-k="holds:counts"><summary class="dim">The counts</summary>
      <p>${Object.keys(HOLDS).map(s => `${holdsMark(s)} <span class="num">${n(s)}</span> <span class="dim">${HOLDS[s][2]}</span>`).join(' &nbsp; ')}</p>
      ${coarse ? `<p class="dim">${coarse} matches rest on so few runs that they would only notice a frequent difference (<span class="warn">◔</span> below).</p>` : ''}
      <p class="faint">${own} of those that hold renew themselves (a test, an audit, or read from the source). Worked out ${age(r.made)} ago from ${esc(r.records)}${d.making ? '; being worked out again' : ''}.</p></details>`;

  const flown = new Set(t.jobs.flatMap(j => j.checks));
  const rest = [...new Set(t.renew.flatMap(e => e.checks).filter(c => !flown.has(c)))];
  const flights = t.jobs.map(j => `<tr><td>${esc(j.scene)}</td><td>${j.checks.map(c => `<a href="${toCheck(c)}">${esc(c)}</a>`).join(', ')}</td>
    <td>${holdsNeed(j)}${j['also needs'].length ? ` <span class="faint">(${esc(j['also needs'].join(', '))} measures more than a flight’s grade)</span>` : ''}</td></tr>`).join('');
  const renew = `<p>${t.jobs.length ? `Flying ${t.jobs.length} scenes would renew ${flown.size} of them.` : 'No scene renews any of them.'} ${rest.length} more were proven outside a scene.</p>
    ${flights ? `<div class="scroll"><table><tbody>${flights}</tbody></table></div>` : ''}
    <details data-k="holds:rest"><summary class="dim">Proven outside a scene</summary><p>${rest.map(c => `<a href="${toCheck(c)}">${esc(c)}</a>`).join(', ')}</p></details>`;

  const commits = {};
  for (const v of t.checks) if (v.state === 'old') for (const c of v.own) (commits[c.commit] ||= {c, checks: new Set()}).checks.add(v.id);
  const causes = Object.values(commits).sort((a, b) => b.checks.size - a.checks.size);
  const why = `<p>${causes.length ? `${causes.length} commits are behind it.` : 'Nothing.'}</p><details data-k="holds:causes"><summary class="dim">The commits, the widest first</summary>
    <div class="scroll"><table><tbody>${causes.slice(0, 40).map(x => `<tr><td><code>${esc(x.c.commit)}</code></td><td>${esc(x.c.subject)}</td><td class="num">${x.checks.size} checks</td></tr>`).join('')}</tbody></table></div></details>`;

  const groups = {};
  for (const v of t.checks) (groups[v.group] ||= []).push(v);
  const order = ['differs', 'old', 'unknown', 'ground', 'holds'];
  const list = Object.entries(groups).sort((a, b) => b[1].filter(v => v.state === 'old').length - a[1].filter(v => v.state === 'old').length).map(([group, vs]) =>
    `<details data-k="holds:g:${esc(group)}"><summary>${esc(group)} <span class="faint">${order.map(s => { const k = vs.filter(v => v.state === s).length; return k ? `${holdsMark(s)} ${k}` : ''; }).join(' ')}</span></summary>
      <div style="margin-left:14px">${vs.sort((a, b) => order.indexOf(a.state) - order.indexOf(b.state)).map(v => holdsCheck(v, t.name)).join('')}</div></details>`).join('');

  const about = `<details data-k="holds:how"><summary class="dim">How this is worked out, and how far to trust it</summary>
    <p>Each result is recorded with the build it was flown on. The code of that build is compared with this one, function by function (comments, layout and moved files do not count), and a change counts against a result when it is in an area the result judges.</p>
    <p>Which function belongs to which area is a map written by hand (tools/evidence/areas.py), not a measurement. It errs towards “changed”. A change in common code (the dispatcher, the transport, joining) is shown as “only common code changed” and does not count as old.</p></details>`;

  return `<div class="col">${panel('', 'Still true?', null, `<p style="margin-bottom:8px">${pick}</p>${top}${about}`)}
    ${panel('', 'What would renew them', null, renew)}${panel('', 'What made them old', null, why)}${panel('', 'Is it more than the original varies by itself?', null, holdsSpread(d.spread))}${panel('', 'What has been tried', null, holdsAtlas(d.tried))}${panel('', 'What the flying brought', null, holdsMachines(d.tried))}${panel('', 'Every result', null, list)}</div>`;
}
document.addEventListener('click', e => {
  const b = e.target.closest('[data-holds]');
  if (b) { holdsTarget = +b.dataset.holds; draw(); }
});
addView('holds', holdsPage);
