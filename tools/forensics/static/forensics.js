'use strict';
// "#forensics" is the list of causes, "#forensics/<run>" one run's first difference.
{
  let list = null, graded = null, failed = '';
  const runs = {};
  const link = run => `#forensics/${encodeURIComponent(run)}`;
  const named = run => esc(run.replace(/^fights-/, ''));
  const scenes = s => Object.entries(s).sort((a, b) => b[1] - a[1]).map(([n, c]) => `${esc(n)} ${c}`).join(', ');

  async function load() {
    try {
      [list, graded] = await Promise.all([api('api/forensics/causes'), api('api/forensics/regraded').catch(() => null)]);
      failed = '';
    } catch (e) { failed = e.message; }
    draw();
  }
  load();
  setInterval(load, 60000);

  function cause(c) {
    const newest = Object.entries(c.newest).map(([s, n]) =>
      `<tr><td>${esc(s)}</td><td>${n.showing} of ${n.flown} runs show it</td><td class="faint">${esc(n.build)}</td></tr>`).join('');
    const rows = c.list.slice(0, 40).map(r =>
      `<div class="row"><a class="grow one" href="${link(r.run)}">${named(r.run)}</a><span class="faint">step ${r.step + 1} · ${esc(r.do)}</span></div>`).join('');
    const more = c.list.length > 40 ? `<p class="quiet">and ${c.list.length - 40} more</p>` : '';
    const tag = c.explained && !c.repeats.length ? `<span class="tag">explained</span>` : c.repeats.length ? `<span class="tag warn">repeats in ${esc(c.repeats.join(', '))}</span>` : `<span class="tag">${c.still ? 'seen on a newest build, not repeating' : 'only on older builds'}</span>`;
    return det('fx:' + c.cause, 'fold', `${esc(c.text)} ${tag} <span class="dim">${c.runs} run${c.runs > 1 ? 's' : ''}</span>`,
      `${c.explained ? `<p>${esc(c.explained)}.</p>` : ''}<p class="dim">Kind: ${esc(c.kind)}. Scenes: ${scenes(c.scenes)}.</p><table><thead><tr><th>Scene</th><th>Newest build flown</th><th>Build</th></tr></thead><tbody>${newest}</tbody></table>${rows}${more}`);
  }

  function regraded() {
    if (!graded || !graded.changed.length) return '';
    const rows = graded.changed.map(r =>
      `<div class="row"><a class="grow one" href="${link(r.run)}">${named(r.run)}</a><span>${esc(r.before)} → <b>${esc(r.now)}</b></span></div>`).join('');
    const green = graded.changed.filter(r => r.now === 'MATCHED').length;
    return det('fx:regraded', 'fold', `${green} runs turned green without a new flight, because the grader now measures from the starbase`,
      `<p class="dim">Because the grader now measures from the starbase: it is somewhere else in every launch, and a ship put beside it went with it. These scenes judge only where ships are, not how the starbase fired.</p>${rows}`);
  }

  function all() {
    if (!list) return panel('', 'Where ours first leaves the original', null, `<p class="quiet">${failed ? 'No sums yet: ' + esc(failed) : 'Loading…'}</p>`);
    const still = list.causes.filter(c => c.repeats.length), gone = list.causes.filter(c => !c.repeats.length);
    const places = new Set(still.flatMap(c => c.repeats)).size;
    const n = list.counts, total = Object.values(n).reduce((a, b) => a + b, 0);
    return panel('', 'Where ours first leaves the original', null,
      `<p class="fx-lead">${still.length} difference${still.length === 1 ? ' repeats' : 's repeat'} on the newest build flown, in ${places} scene${places === 1 ? '' : 's'}.</p>
       <p class="dim">${total} runs of ours, each against every run of the original it may be held against: ${n.MATCHED || 0} matched, ${n.DIFFERENT || 0} differ, ${n.INCONCLUSIVE || 0} can't be told, ${n['NO COMPARISON'] || 0} can't be compared. Added up ${age(list.made)} ago. “Newest flown” can be older than today's code.</p>
       <p><a href="#forensics/explain">Why did a shot, death or repair happen? →</a></p>
       <div class="folds">${still.map(cause).join('')}</div>
       <div class="folds">${gone.length ? det('fx:gone', 'fold', `${gone.length} other kinds: explained, seen once, or only on older builds`, gone.map(cause).join('')) : ''}${regraded()}</div>`);
  }

  function item(i) {
    const what = [i.screen && i.screen + ' sees', i.ship && i.ship + "'s", i.quantity].filter(Boolean).join(' ');
    const value = i.off !== undefined ? `${i.off} away from the original's` : i.original !== undefined
      ? `original ${esc(i.original)} · ours ${esc(i.ours)}` : '';
    return `<tr><td>${esc(what)}</td><td>${value}</td></tr>`;
  }

  function single(run) {
    let got = runs[run];
    if (got === undefined) {
      runs[run] = null;
      api('api/forensics/run?run=' + encodeURIComponent(run)).then(r => { runs[run] = r; draw(); })
        .catch(e => { runs[run] = {error: e.message}; draw(); });
    }
    got = runs[run];
    const back = '<p><a href="#forensics">← all differences</a></p>';
    if (!got) return panel('', named(run), null, back + '<p class="quiet">Loading…</p>');
    if (got.error) return panel('', named(run), null, back + `<p class="quiet">${esc(got.error)}</p>`);
    const f = got.found, first = f.first;
    let body = back;
    if (!first) body += `<p class="fx-lead">${f.verdict === 'MATCHED' ? 'No step differs from the original.' : esc(f.refused || 'No step is marked different, but it cannot be called a match.')}</p>`;
    else {
      body += `<p class="fx-lead">Ours first differs at step ${first.step + 1}, “${esc(first.do)}”: ${esc(first.kind)}.</p>`;
      if (first.items) {
        body += `<table class="fx-lines"><tbody>${first.items.map(item).join('')}</tbody></table>`;
        if (first['unclear before'].length) body += det('fx:unclear', 'fold', `${first['unclear before'].length} earlier steps where the original itself varies or evidence is missing`,
          first['unclear before'].map(s => `<p class="fx-lines"><b>Step ${s.step + 1}, ${esc(s.do)}</b><br>${s.lines.map(esc).join('<br>')}</p>`).join(''));
      } else body += signText('what differs');
    }
    body += `<p><a href="${link(run)}/fly">▶ Watch this flight, ours over the original</a></p>`;
    body += `<p class="faint">Verdict of the grader: ${esc(f.verdict)}, against ${f.originals} run${f.originals === 1 ? '' : 's'} of the original. Judged ${age(got.judged)} ago.</p>`;
    return panel('', named(run), null, body);
  }

  const whys = {};
  function whyPage(run) {
    const key = run || '';
    if (!me.signed_in) return panel('', 'Why did that happen?', null, signText('the flights'));
    if (!(key in whys)) {
      whys[key] = null;
      api('api/forensics/why' + (run ? '?run=' + encodeURIComponent(run) : ''))
        .then(d => { whys[key] = d; draw(); }, e => { whys[key] = { error: e.message }; draw(); });
    }
    const d = whys[key], back = `<p><a href="#forensics${run ? '/explain' : ''}">← ${run ? 'other flights' : 'differences'}</a></p>`;
    if (!d) return panel('', 'Why did that happen?', null, back + '<p class="quiet">Asking…</p>');
    if (d.error) return panel('', 'Why did that happen?', null, back + `<p>${esc(d.error)}</p>`);
    if (!run) return panel('', 'Why did that happen?', null, back + '<p>Flights whose server told its decisions, newest first.</p>' +
      d.runs.map(r => `<div class="row"><a class="grow one" href="#forensics/explain/${encodeURIComponent(r.run)}">${esc(r.run || '(no name)')}</a><span class="faint">${esc(r.began.slice(0, 16))} UTC</span></div>`).join(''));
    if (!d.players.length) return panel('', esc(run), null, back + '<p>This flight told no decisions.</p>');
    const line = l => `<div class="row"><span class="faint">${l.from.toFixed(0)}${l.to - l.from >= 1 ? '–' + l.to.toFixed(0) : ''} s${l.times > 1 ? ' · ' + l.times + '×' : ''}</span><span class="grow" title="${esc(l.detail)}">${esc(l.text)}</span></div>`;
    const players = d.players.map(p => det(`fx-why:${run}:${p.player}`, 'fold', (p.player < 0 ? 'The server' : `Player ${p.player}`) + (p.summed ? ` <span class="dim">${esc(p.summed)}</span>` : ''),
      p.kinds.map(k => det(`fx-why:${run}:${p.player}:${k.kind}`, 'fold', `${esc(k.kind)} <span class="dim">${k.lines.length}</span>`, k.lines.map(line).join(''))).join(''))).join('');
    return panel('', esc(run), null, back +
      (d.until !== null ? `<p><b>Only up to ${d.until.toFixed(0)} s is shown; the flight has more.</b></p>` : '') +
      d.lead.map(t => `<p class="fx-lead">${esc(t)}</p>`).join('') + `<div class="folds">${players}</div>`);
  }

  function asked() {
    const [, rest, what] = location.hash.split('/');
    let run = null;
    try { run = rest && decodeURIComponent(rest); } catch {}
    return [run, what];
  }

  // The picture lives outside the page's string: flight.js fills the empty div.
  addView('forensics', () => {
    const [run, what] = asked();
    if (run === 'explain') return whyPage(what && decodeURIComponent(what));
    if (!run) return all();
    if (what !== 'fly') return single(run);
    return panel('', named(run), null, `<p><a href="${link(run)}">← what differs</a></p>` +
      (me.signed_in ? `<div id="fx-flight" data-run="${esc(run)}"></div>` : signText('the recordings')));
  }, () => {
    const box = document.querySelector('#fx-flight');
    if (box && window.fxFlight) window.fxFlight(box, box.dataset.run, runs[box.dataset.run]);
  });
}
