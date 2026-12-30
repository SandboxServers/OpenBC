/* The captain's log (captains-log.md, written by hand), the ships, and where the two servers differ. */
let LOG = null, logAsked = false;
function readLog(text) {
  const chapters = [];
  let e = null;
  for (const block of text.replace(/<!--[^]*?-->/g, '').split(/\n\s*\n/)) for (const line of block.trim().split('\n')) {
    const part = line.split(' | ');
    if (line.startsWith('# ')) chapters.push({id: part[0].slice(2), title: part[1], about: part[2], entries: []});
    else if (line.startsWith('## ')) {
      const [kind, name, ...more] = part[0].slice(3).split(' '), pr = kind === 'pr' ? +name : 0;
      e = {id: pr ? 'pr-' + pr : name, pr, also: more.map(Number), state: pr ? part[1] : '', at: Date.parse(part[pr ? 2 : 1]) / 1000, title: part.slice(pr ? 3 : 2).join(' | '), gist: '', text: [], note: []};
      chapters[chapters.length - 1].entries.push(e);
    } else if (line.startsWith('= ')) e.gist = line.slice(2);
    else if (line.startsWith('> ')) e.note.push(line.slice(2));
    else if (line) e.text.push(line);
  }
  chapters.forEach(c => c.entries.sort((a, b) => a.at - b.at));
  return chapters;
}
function theLog() {
  if (!LOG && !logAsked) {
    logAsked = true;
    fetch('captains-log.md').then(r => { if (!r.ok) throw new Error(r.status); return r.text(); }).then(t => { LOG = readLog(t); draw(); }, () => setTimeout(() => { logAsked = false; }, 15000));
  }
  return LOG;
}
// The year, the day of the year and the tenth of the day.
function stardate(at) {
  const d = new Date(at * 1000), day = (at * 1000 - Date.UTC(d.getUTCFullYear(), 0, 1)) / 864e5 + 1;
  return String(d.getUTCFullYear() % 100).padStart(2, '0') + String(Math.floor(day)).padStart(3, '0') + '.' + Math.floor(day % 1 * 10);
}
const logDay = at => new Date(at * 1000).toLocaleDateString([], {year: 'numeric', month: 'short', day: 'numeric'});
const inline = t => esc(t).replace(/`([^`]+)`/g, '<code>$1</code>');
// A line "! one.svg two.svg | what they show": pictures side by side, or one below the other on a phone.
const picture = t => { const [files, says] = t.slice(2).split(' | '); return `<figure><div>${files.split(' ').map((f, i) => `<img src="log/${esc(f)}" alt="${i ? '' : esc(says)}" loading="lazy">`).join('')}</div><figcaption>${inline(says)}</figcaption></figure>`; };
const stateOf = e => S.pulls?.pulls?.find(p => p.number === e.pr)?.state || e.state;       // GitHub's word is newer than the file's
const STATE = {open: 'Not in the server yet', closed: 'Not used'};
function logEntry(e, short) {
  const link = n => repoUrl() ? out(`${repoUrl()}/pull/${n}`, `Change #${n}`) : `Change #${n}`, change = e.pr ? [e.pr, ...e.also].map(link).join(' · ') : '<b>Milestone</b>', state = e.pr && STATE[stateOf(e)];
  return `<article class="clog${e.pr ? '' : ' mile'}" id="log-${esc(e.id)}"><p class="when">Stardate <span class="num">${stardate(e.at)}</span> · ${esc(logDay(e.at))} · ${change}${state ? ` · <span class="warn">${state}</span>` : ''}</p>
    <h3>${short ? `<a href="#log/${esc(e.id)}" data-f="le${esc(e.id)}">${inline(e.title)}</a>` : inline(e.title)}</h3><p class="gist">${inline(e.gist)}</p>${short ? '' : e.text.map(t => t.startsWith('! ') ? picture(t) : `<p>${inline(t)}</p>`).join('') + (e.note.length ? `<aside><b>Developers’ note</b>${e.note.map(t => `<p>${inline(t)}</p>`).join('')}</aside>` : '')}</article>`;
}
const logPath = () => { try { return decodeURIComponent(location.hash.slice(1).split('/')[1] || ''); } catch { return ''; } };
const chapterOf = id => LOG?.find(c => c.id === id || c.entries.some(e => e.id === id));
const newestEntries = n => (LOG || []).flatMap(c => c.entries).sort((a, b) => b.at - a.at).slice(0, n);
const logSpan = c => { const a = logDay(c.entries[0].at), b = logDay(c.entries[c.entries.length - 1].at); return a === b ? a : `${a} to ${b}`; };
const chapterLink = (c, text) => `<a class="chapter" href="#log/${esc(c.id)}" data-f="ch${esc(c.id)}">${text}</a>`;
function logView() {
  if (!theLog()) return panel('', 'Captain’s log', null, '<p class="quiet">Opening the log…</p>');
  const c = chapterOf(logPath());
  if (c) {
    const i = LOG.indexOf(c), next = LOG[i + 1], before = LOG[i - 1];
    return `<div class="stack">${panel('logbook', `Chapter ${i + 1} · ${esc(c.title)}`, null, `<p class="lead">${esc(c.about)}</p>${c.entries.map(e => logEntry(e)).join('')}`)}
      <nav class="chapters" aria-label="Chapters">${before ? chapterLink(before, `<small>Chapter before</small><b>${esc(before.title)}</b>`) : ''}<a class="chapter" href="#log" data-f="chall"><small>Back to</small><b>All chapters</b></a>${next ? chapterLink(next, `<small>Next chapter</small><b>${esc(next.title)}</b>`) : ''}</nav></div>`;
  }
  const open_ = newestEntries().filter(e => e.pr && stateOf(e) === 'open');
  const known = new Set(LOG.flatMap(x => x.entries).flatMap(e => [e.pr, ...e.also])), late = new Map();
  for (const p of S.pulls?.pulls || []) if (p.state === 'merged' && !known.has(p.number)) late.set(p.number, p.title);
  const missing = [...late].map(([n, title]) => `<li>${repoUrl() ? out(`${repoUrl()}/pull/${n}`, `Change #${n}`) : `Change #${n}`}: ${esc(title)}</li>`).join('');
  return `<div class="stack">${panel('', 'Read it from the start', null, `<div class="chapters">${LOG.map((x, i) => chapterLink(x, `<small>Chapter ${i + 1} · ${esc(logSpan(x))}</small><b>${esc(x.title)}</b><span>${esc(x.about)}</span><small>${plural(x.entries.length, 'entry', 'entries')}</small>`)).join('')}</div>`)}
    ${missing ? panel('', 'Still to be written', null, `<p>These changes are in, and the captain hasn’t got to them yet.</p><ul class="plainlist">${missing}</ul>`) : ''}
    ${panel('logbook', 'Newest entries', null, newestEntries().filter(e => !open_.includes(e)).slice(0, 4).map(e => logEntry(e)).join(''))}
    ${open_.length ? panel('logbook', 'Still in dock', null, `<p class="lead">Changes that aren’t in the server yet.</p>${open_.map(e => logEntry(e, true)).join('')}`) : ''}
    ${panel('', 'Milestones', null, `<ol class="miles">${LOG.flatMap(x => x.entries).filter(e => !e.pr).sort((a, b) => b.at - a.at).map(e => `<li><span class="num">${stardate(e.at)}</span><div><a href="#log/${esc(e.id)}" data-f="mi${esc(e.id)}">${esc(e.title)}</a><p>${esc(e.gist)}</p></div></li>`).join('')}</ol>`)}
    <p class="faint">Written afterwards from the project’s own records, with some licence on the bridge scenes. The changes, dates and numbers are real; every entry links to its change. A stardate here is the year, the day of the year and the tenth of the day.</p></div>`;
}

/* ---------- the ships ---------- */
const SIDE = {Akira: 'Federation', Ambassador: 'Federation', Galaxy: 'Federation', Nebula: 'Federation', Sovereign: 'Federation', Shuttle: 'Federation', BirdOfPrey: 'Klingon', Vorcha: 'Klingon', Warbird: 'Romulan', Marauder: 'Ferengi',
  Galor: 'Cardassian', Keldon: 'Cardassian', CardHybrid: 'Cardassian', CardFreighter: 'Cardassian', KessokHeavy: 'Kessok', KessokLight: 'Kessok'};
const SIDES = ['Federation', 'Klingon', 'Romulan', 'Cardassian', 'Ferengi', 'Kessok', 'Others'];
function shipsView() {
  const b = S.scoreboard, list = (b?.sessions || []).filter(s => s.count?.shots), all = Object.entries(addUp(list, c => c.ship));
  if (!all.length) return panel('', 'Ships', b ? 'scoreboard' : null, '<p class="quiet">No ship has been counted yet. The numbers come from long matches on the OpenBC server.</p>');
  const card = ([k, v]) => {
    const most = Math.max(v.kills, v.losses, 1), bar = (n, what, cls) => `<div class="duel"><span>${what}</span><i class="${cls}" style="width:${(55 * n / most).toFixed(1)}%"></i><b class="num">${N(n)}</b></div>`;
    return `<article class="shipcard" id="ship-${esc(k)}"><h3>${esc(ship(k))}</h3>${bar(v.kills, 'destroyed', 'won')}${bar(v.losses, 'lost', 'gone')}
      <dl><dt>Flown</dt><dd class="num">${plural(v.flights, 'time')}</dd><dt>Shots that hit</dt><dd class="num">${v.shots ? `${N(v.hits)} of ${N(v.shots)}` : 'none fired'}</dd><dt>Damage per flight</dt><dd class="num">${v.flights ? N(v.damage / v.flights) : 'not known'}</dd></dl></article>`;
  };
  const groups = SIDES.map(side => [side, all.filter(([k]) => (SIDE[k] || 'Others') === side).sort((x, y) => y[1].flights - x[1].flights)]).filter(g => g[1].length);
  return `<div class="stack">${groups.map(([side, l]) => panel('', side, 'scoreboard', `<div class="shipcards">${l.map(card).join('')}</div>`)).join('')}
    <p class="faint">From ${plural(list.length, 'long match', 'long matches')} on the OpenBC server, flown by software pilots. A hit can be counted more than once for a shot, and the original keeps no such record. This says how our tests went, not which ship is best in your hands.</p></div>`;
}

/* ---------- the same, or not ---------- */
function differencesView() {
  const t = outline();
  if (!t) return panel('', 'Differences', 'records', '<p class="quiet">Reading the records…</p>');
  const of = s => t.cells.filter(c => c[2] === s), row = c => { const q = ASK[c[0]]?.[0] || c[4], why = t.say?.[c[0]] || ASK[c[0]]?.[1]; return `<a class="dollrow" href="${toCheck(c[0])}" data-f="dv${esc(c[0])}"><i class="sq ${c[2] === 'Deviation' ? 'done' : stands(c)}"></i><span class="grow"><b>${esc(q)}</b> <span class="faint">${esc(c[0])}</span>${why ? `<br><span class="dim">${esc(why)}</span>` : ''}</span><span class="go">›</span></a>`; };
  const group = (title, about, list, none) => panel('', `${title} · ${list.length}`, 'records', `<p class="lead">${about}</p>${list.map(row).join('') || `<p class="quiet">${none}</p>`}`);
  const seen_ = staged('seen').map(d => cellOf(d.id)).filter(c => c && c[2] !== 'Deviation' && c[2] !== 'Different');
  return `<div class="stack">${group('Different, and we’re on it', 'In repeated tests the two servers did not do the same. We’re looking into each of these.', of('Different'), 'No check is judged different right now.')}
    ${group('Different on purpose', 'Here we decided not to copy the original, mostly because it has a fault, or because we ship no files of the game.', of('Deviation'), 'None.')}
    ${group('Seen, not settled', 'Something didn’t look the same in a test. It may be a fault of ours, a wanted difference, or chance, and needs more flights.', seen_, 'Nothing is waiting.')}</div>`;
}
