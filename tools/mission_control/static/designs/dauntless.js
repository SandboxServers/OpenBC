'use strict';
/* USS Dauntless: the console of the ship the player commands in Bridge Commander, in three
   displays. A frame round every page (stations at the side, one heading, a sentence of what
   the page is), a front page for somebody who comes for the first time, a guide and a tour.
   The pages themselves are app.js, battle.js and dolls.js; nothing here asks the server for
   anything they do not ask for. No number on a page is written here. */
const Dauntless = (() => {
const ERAS = [['tng', 'TNG', 'The television look: broad, warm and friendly.'], ['contact', 'First Contact', 'The early films, Insurrection included: amber, cream and steel, more closely set.'],
  ['nemesis', 'Nemesis', 'The late film: cool blue, fine lines.']];
// Every page has a key of its own. The first four are the bridge; the rest stand in their departments.
const DECKS = [['', [['now', 'Overview'], ['battle', 'Battles'], ['progress', 'Progress'], ['log', 'Captain’s log']]], ['Science', [['ships', 'Ships'], ['differences', 'Differences']]],
  ['Test lab', [['tests', 'Tests'], ['fleet', 'Computers'], ['campaign', 'Long matches'], ['telemetry', 'Data delivery']]], ['Engineering', [['sessions', 'Work sessions'], ['code', 'Code changes'], ['builds', 'Builds'], ['events', 'Activity']]]];
const STATIONS = DECKS.flatMap(d => d[1]);
// Heading and first words of a page: what it is, for somebody who does not know the project.
const PAGE = {
  ships: ['Ships', 'What the ships did in our long matches: how often each flew, what she destroyed and how often she was lost.'],
  differences: ['Differences', 'Where OpenBC doesn’t do what the original does. Some of it is a fault we’re working on, and some of it is on purpose.'],
  events: ['Activity', 'Everything that changed lately, newest first, noted by the computer. The story behind it is in the <a href="#log">captain’s log</a>.'],
  tests: ['Test lab', 'Software pilots fly the same situations on OpenBC and on the original game, and we compare what each player could see. A flight is one attempt at one test. A slow one can still be healthy.'],
  fleet: ['Computers running tests', 'Each of these machines can fly several tests at once. A slot is room for one test, not a place for a player.'],
  campaign: ['Long matches', 'Computers fly whole matches for hours, on both servers. That shows whether a server stays up and what goes wrong over time. It does not by itself show that both behave alike.'],
  telemetry: ['Data delivery', 'Games and servers send measurements while they fly. A battle can only be shown properly when enough of them arrived, and this page says how many did.'],
  sessions: ['Work sessions', 'Automated contributors at work on OpenBC. Each has one subject. These are programs, not a count of people.'],
  code: ['Code changes', 'What is being changed, and what is still on its way into the main version. A change that is in the code has not necessarily been tested in a game.'],
  builds: ['Builds', 'A build is one version of OpenBC, made ready to run. A good build means that it was put together and passed its own tests. It says nothing yet about how it plays.'],
};
// Told on the front page, the first of them that the records have an answer for.
const FEATURED = ['REPAIR-02', 'CLOAK-08', 'JOIN-10', 'END-16', 'HOST-10', 'POWER-02', 'JOIN-11', 'CLOAK-06'];
const keep = (k, v) => { try { if (v === undefined) return localStorage.getItem(k); localStorage.setItem(k, v); } catch { /* a private window: not kept */ } return null; };
const isEra = e => ERAS.some(x => x[0] === e);
const labels = v => STATIONS.find(l => l[0] === v)?.[1] || VIEWS.find(x => x[0] === v)?.[1] || v;
const seen = {run: null, feature: null, met: !!keep('dauntless.met'), view: null};
let era = 'tng';

/* ---------- the frame ---------- */
const make = (tag, cls, html, at) => { const e = document.createElement(tag); e.className = cls; e.innerHTML = html; at(e); return e; };
function show(id, chosen) {
  era = isEra(id) ? id : 'tng'; document.documentElement.dataset.era = era;
  document.querySelectorAll('[data-era-key]').forEach(b => b.setAttribute('aria-pressed', b.dataset.eraKey === era));
  if (chosen) {
    keep('dauntless.era', era);
    const url = new URL(location.href);
    if (url.searchParams.has('era')) { url.searchParams.set('era', era); history.replaceState(history.state, '', url); }
  }
  B.look = null; if ($('#battle')) battleLine();      // the canvases read the colours anew
}
const key = (id, name, deck) => `<a href="#${id}" data-station="${id}"${deck ? ' class="small"' : ''}><i class="num"></i><b>${esc(name)}</b></a>`;
function on() {
  const body = document.body; body.classList.add('lc');
  make('div', 'lc-top', `<i></i><i></i><i></i><i></i><p>OpenBC <span>Mission Control</span></p><i class="end"></i>`, e => { e.setAttribute('aria-label', 'OpenBC Mission Control'); $('header').before(e); });
  make('div', 'lc-rail', `<div class="lc-id"><b><span>USS </span>Dauntless</b><small>NCC-71879</small></div>
    <nav class="lc-nav" aria-label="Stations">${DECKS.map(([deck, l], i) => (deck ? `<p class="lc-deck">${deck}</p>` : '') + l.map(([id, name]) => key(id, name, i)).join('')).join('')}<button type="button" class="lc-guide" data-guide><i></i><b>Guide</b></button><button type="button" class="lc-morekey" data-more aria-expanded="false"><b>More</b></button></nav>
    <div class="lc-fill" aria-hidden="true"></div><div class="lc-base" aria-hidden="true"></div>`, e => $('header').after(e));
  make('div', 'lc-eras', `<span>Display</span>${ERAS.map(([id, name]) => `<button type="button" data-era-key="${id}">${name}</button>`).join('')}`, e => { e.setAttribute('role', 'group'); e.setAttribute('aria-label', 'Display era'); $('#tools').before(e); });
  make('footer', 'lc-foot', `<p>A community project, not connected with the owners of Star Trek. <button type="button" class="link" data-guide>What is OpenBC?</button></p><div aria-hidden="true"><i></i><i></i><i></i><i></i><i class="end"></i></div>`, e => body.append(e));
  make('dialog', 'lc-dialog', '', e => { e.id = 'guide'; e.setAttribute('aria-labelledby', 'guidehead'); body.append(e); });
  make('dialog', 'lc-dialog lc-tour', '', e => { e.id = 'tour'; e.setAttribute('aria-labelledby', 'tourhead'); body.append(e); });
  document.addEventListener('click', click); addEventListener('hashchange', moved);
  const asked = new URLSearchParams(location.search).get('era');
  show(isEra(asked) ? asked : keep('dauntless.era'));
  seen.view = view();
}
function click(e) {
  const b = e.target.closest('[data-era-key], [data-guide], [data-tour], [data-shut], [data-more]'); if (!b) return;
  if (b.dataset.more !== undefined) return b.setAttribute('aria-expanded', document.body.classList.toggle('lc-open'));
  if (b.dataset.eraKey) show(b.dataset.eraKey, true);
  else if (b.dataset.guide !== undefined) guide();
  else if (b.dataset.tour !== undefined) tour(+b.dataset.tour);
  else b.closest('dialog').close();
}
// A new page is begun at its heading; a step inside the same page leaves the focus alone.
function moved() {
  const v = view(), other = v !== seen.view || v === 'battle';
  document.body.classList.remove('lc-open'); $('[data-more]').setAttribute('aria-expanded', 'false');
  if (v !== 'now') { seen.met = true; keep('dauntless.met', '1'); }
  if (other && !document.querySelector('dialog[open]') && document.activeElement?.id !== 'bpick') $('#content').focus({preventScroll: true});
  seen.view = v;
}

/* ---------- what is true now ---------- */
const flying = () => S.flights ? jobs().filter(j => j.state === 'run').length : null;
const liveRuns = () => battleRuns().filter(r => r.live && r.ships !== 0);
const toRun = r => '#battle/' + encodeURIComponent(r.run);
const server = r => r.server === 'ours' ? 'the OpenBC server' : 'the original server';
const gist = () => { const n = k => S.alarms.filter(a => a.kind === k).length; return S.starting.length ? 'Still waking up.' : n('you') ? `${plural(n('you'), 'thing')} for you to decide or do.` : n('broken') ? `${plural(n('broken'), 'thing')} broken.` : 'All is well.'; };
const kind = r => (r.scene === 'campaign' ? 'A long match' : r.scene ? `Test: ${esc(r.scene.replace(/[-_]/g, ' '))}` : 'A test battle') + (r.modded ? `, with ${esc(modWord(r.modded))} (experimental)` : '');
const counts = r => [r.ships != null && plural(r.ships, 'ship'), r.hits != null && `${r.hits.toLocaleString()} hits`, r.lost != null && (r.lost ? `${plural(r.lost, 'ship')} destroyed` : 'no ship destroyed')].filter(Boolean).join(' · ');
// The battle of the front page: one that is on, or the newest that can be seen again. It stays while it can.
function battleOf() {
  const runs = battleRuns(), was = runs.find(r => r.run === seen.run), live = liveRuns();
  const r = was && (was.live || !live.length) ? was : live[0] || runs.find(x => x.hits) || runs.find(x => x.ships) || runs[0] || null;
  seen.run = r?.run ?? null; return r;
}
// A question the records can answer now. No answer, no story.
function feature() {
  const t = outline(); if (!t) return null;
  if (!seen.feature || !cellOf(seen.feature)) { const there = FEATURED.filter(id => cellOf(id)); seen.feature = there.find(id => ['Matched', 'Proven'].includes(cellOf(id)[2])) || there[0] || null; }
  const c = seen.feature && fetched({check: seen.feature});
  return c && !c.failed && c.summary ? c : null;
}

/* ---------- the pages ---------- */
const go = (href, text, cls) => `<a class="lc-act ${cls || ''}" href="${href}" data-f="go${esc(href)}">${text} <span aria-hidden="true">→</span></a>`;
const more = (href, text) => `<a class="lc-more" href="${href}" data-f="more${esc(href)}">${text}</a>`;
const tourButton = '<button type="button" class="lc-act calm" data-tour="0" data-f="tour">Take a tour <span aria-hidden="true">→</span></button>';
function intro() {
  const v = view(), path = dollPath();
  const head = (title, text, extra) => `<div class="lc-intro"><div><h1>${title}</h1>${text ? `<p>${text}</p>` : ''}</div>${extra || ''}</div>`;
  if (v === 'now') {
    if (seen.met || me.signed_in) return head('Bridge overview', me.public ? 'What the test lab is doing, and how close OpenBC is to the original game. <button type="button" class="link" data-guide>What is OpenBC?</button>' : gist(), me.public ? tourButton : '');
    return head('Welcome aboard', 'OpenBC is rebuilding multiplayer for Star Trek: Bridge Commander. Watch automated ships fight and see how closely the new server matches the original game.', tourButton);
  }
  if (v === 'battle') {
    const run = runOf(); if (!run) return head('Battles', 'Watch a test as it happens, or see one again. Software pilots fly these ships, so this is recorded test data and not a game you can join.');
    const r = battleRuns().find(x => x.run === run), other = !r?.live && liveRuns().find(x => x.run !== run);
    return head(r?.live ? 'Live battle' : 'Battle replay', `This is a reconstruction from recorded positions and events. Select a ship to follow it.${r ? ` <span class="faint">${esc(r.run)}</span>` : ''}`, '<a class="lc-act calm" href="#battle" data-f="allb"><span aria-hidden="true">←</span> All battles</a>')
      + (!r && S.battles ? '<p class="lc-note">This battle is no longer on the list, so it may not open.</p>' : '') + (other ? `<p class="lc-note">Another battle is live. <a href="${toRun(other)}">Watch it</a></p>` : '');
  }
  if (v === 'progress') return path.length ? `<div class="lc-intro small"><div><h1>${path[2] ? 'One question about the game' : 'Progress'}</h1></div><a class="lc-act calm" href="#progress" data-f="allp"><span aria-hidden="true">←</span> All progress</a></div>`
    : head('Progress', 'We run the same situations on two servers: OpenBC and the original Bridge Commander 1.1, which we call stock. A captain’s decisions should have the same consequences on both.');
  if (v === 'log') return logPath() ? `<div class="lc-intro small"><div><h1>Captain’s log</h1></div><a class="lc-act calm" href="#log" data-f="alll"><span aria-hidden="true">←</span> All chapters</a></div>`
    : head('Captain’s log', 'How we got from an empty dock to here, told from the bridge. Each entry begins with what it means for you as a player.', LOG ? `<a class="lc-act calm" href="#log/${esc(LOG[0].id)}" data-f="logstart">Start at the beginning <span aria-hidden="true">→</span></a>` : '');
  const [title, text] = PAGE[v] || [esc(labels(v)), ''];
  return head(title, text);
}
const page = v => v === 'now' ? home() : v === 'battle' && !runOf() && S.battles && battleRuns().length ? battleList() : v === 'events' ? activity() : v === 'tests' && me.public ? VIEW.tests() + `<div class="lc-after">${needPanel()}</div>` : VIEW[v]();

const diagram = () => {
  const spokes = Array.from({length: 24}, (_, i) => `<path transform="rotate(${i * 15} 285 150)" d="M285 26V${i % 3 ? 32 : 39}"/>`).join('');
  return `<figure class="lc-plot"><svg viewBox="0 0 570 300" role="img" aria-label="An example of the battle display. Two arrows are ships. A line from one to the other is a beam. A curve in front of the ship that is hit is its forward shield.">
    <g stroke="var(--lc-grid)" fill="none" stroke-width="1.4"><path d="M0 150H570M285 0V300"/><circle cx="285" cy="150" r="62"/><circle cx="285" cy="150" r="126"/><circle cx="285" cy="150" r="101" stroke-dasharray="2 6"/><path d="M71 280L489 21M106 40L471 260"/></g>
    <g fill="none" stroke="var(--lc-b)" stroke-width="2">${spokes}</g>
    <g fill="none" stroke-width="2" stroke-dasharray="3 6" opacity=".75"><path stroke="var(--lc-c)" d="M19 282Q142 278 208 193"/><path stroke="var(--lc-e)" d="M534 19Q461 23 362 107"/></g>
    <path d="M228 182L335 121" stroke="var(--lc-t)" stroke-width="3"/><circle cx="335" cy="121" r="6" fill="var(--lc-fg)"/>
    <g transform="translate(360 107) rotate(241)"><path fill="var(--lc-e)" d="M0-20L13 14 0 8-13 14Z"/><path d="M-21-21Q0-40 21-21" stroke="var(--lc-t)" stroke-width="4" fill="none"/></g>
    <g transform="translate(208 193) rotate(62)"><path fill="var(--lc-c)" d="M0-18L17 12 8 15 0 3-8 15-17 12Z"/><circle r="26" fill="none" stroke="var(--lc-c)" stroke-width="2" stroke-dasharray="10 4"/></g>
    <g class="t"><path d="M376 91L403 64H548M187 212L147 240H20M300 141L322 196H430" fill="none" stroke="var(--lc-dim)" stroke-width="1.5"/><text x="413" y="54">A ship and its shield</text><text x="24" y="231">Another ship</text><text x="330" y="190">A beam</text></g></svg>
    <figcaption>How to read the battle display. This picture is an example, not a real battle.</figcaption></figure>`;
};
function tactical() {
  const r = battleOf(), fly = flying(), t = (name, body) => panel('lc-tac', name, 'battles', body);
  if (!r) return t('Tactical', `<h3>${!S.battles ? 'Waiting for the battles' : fly ? 'Tests are running' : 'There’s no battle to show yet'}</h3><p>${!S.battles ? 'The list of battles has not arrived yet.' : fly ? 'No battle is sharing its positions yet. When one does, you can follow its ships here.' : 'When a test shares its positions, you can follow its ships here.'}</p>${go('#progress', 'Explore progress')}`);
  const what = `<div class="lc-watch"><div><h3>${kind(r)} on ${server(r)}</h3><p>${counts(r)}${r.track ? `<br><span class="dim">Positions ${TRACK_FILE}</span>` : ''}<br>${r.live ? `<b class="good">● Live</b>, started ${age(r.started)} ago` : `Recorded ${age(r.last)} ago`}</p></div>${go(toRun(r), r.live ? 'Watch live' : 'View replay', 'main')}</div>`;
  const n = liveRuns().length;
  return t(r.live ? 'Tactical · Live now' : 'Tactical · Battle replay', what + diagram() + more('#battle', n > 1 ? `All battles, ${n} of them live` : 'All battles'));
}
function closeness() {
  const r = S.records; if (!r) return panel('lc-close', 'Progress · Original game', 'records', '<p>The records have not arrived yet.</p>');
  const t = outline(), n = s => t.cells.filter(c => s.includes(c[2])).length, same = t && t.commit === (r.commit || '').slice(0, 7) && t.cells.length === r.checks && n(CLOSED) === r.closed;       // told apart only when both are of one version
  const parts = same ? [[n(['Matched', 'Proven']), 'proven or matched'], [n(['Excluded']), 'outside the project’s scope'], [n(['Deviation']), 'different on purpose']] : [];
  return panel('lc-close', 'Progress · Original game', 'records', `<p class="lc-big"><b class="num">${r.closed}</b> of ${r.checks} questions answered</p>
    <div class="lc-strip" aria-hidden="true">${(same ? parts.map(p => p[0]) : [r.closed]).map(x => `<i style="width:${100 * x / r.checks}%"></i>`).join('')}</div>
    ${same ? `<p>${parts.map(([k, name]) => `<b>${k}</b> ${name}`).join(' · ')}</p>` : ''}
    ${pilotWaits(r)}
    <p>${r.ref === 'origin/main' ? 'In the main version' : 'Under development, version'} <span class="num">${esc(r.commit || r.ref.replace('origin/', ''))}</span>.${r.ref === 'origin/main' ? '' : ` In the main version it is <b>${r.closed_main}</b>.`}</p>
    ${det('lc:closed', 'fold', '<span>What counts as answered?</span>', '<p>Each question is one check of the game, such as “does the password keep strangers out?”. It is answered when the original and OpenBC agreed in repeated tests, when it was proven another way, when we decided to differ on purpose, or when it turned out to be outside the project.</p><p>This is not a percentage of the work. Some questions take one test, others dozens.</p>')}
    ${more('#progress', 'Explore progress')}`);
}
// What of all this holds today, in three plain sentences. What is not known is left out.
function solid() {
  const r = S.records, t = outline(), c = S.scoreboard?.clients, facts = [];
  if (t?.held && !me.public) {        // the snapshot can be days old, so its number stays at home
    const closed = t.cells.filter(x => CLOSED.includes(x[2])), still = closed.filter(x => ['Final', 'Prefinal'].includes(x[8])).length;
    facts.push([still, `of the ${closed.length} answers still count, as of ${esc(t.held.date)}. The others have to be shown again, mostly because code under them has changed.`]);
  }
  if (r) { const n = r.differences.filter(d => d.stage === 'fixed' && !CLOSED.includes(d.status)).length; facts.push([n, `${n === 1 ? 'question is' : 'questions are'} fixed and waiting for a last look beside the original.`]); }
  if (c) {
    const h = x => (x / 3600).toFixed(1).replace(/\.0$/, '');
    facts.push([`${h(c.longest)} h`, `is the longest an original game has lasted on our server in an automated match. On the newest build with enough hours: ${h(c.seconds)} hours on board, ${c.lost ? `${plural(c.lost, 'game')} lost to a crash, a freeze or a dropped connection` : 'no game lost'}.${c.never ? ` <span class="dim">Not counted: ${plural(c.never, 'game')} that never got a ship.</span>` : ''}${c.unknown ? ` <span class="dim">Left out: ${c.unknown === 1 ? '1 match' : c.unknown + ' matches'} whose records don’t tell.</span>` : ''}`]);
  }
  return facts.length ? panel('lc-solid', 'What holds today', null, `<dl class="lc-facts">${facts.map(([n, text]) => `<div><dt class="num">${n}</dt><dd>${text}</dd></div>`).join('')}</dl>`) : '';
}
function story() {
  const c = feature(); if (!c) return '';
  const [q, why] = ASK[c.id];
  return `<section class="lc-story"><h2><span>One question</span></h2><h3>${esc(q)}</h3><p>${esc(why)}</p><p><b class="say ${stands(cellOf(c.id))}">${markOf(c.status)} ${esc(PLAIN[c.status] || c.status)}.</b> ${esc(c.summary)}</p>${more(toCheck(c.id), 'Read the comparison')}</section>`;
}
function news() {
  theLog(); const e = newestEntries(9).find(x => !x.pr || stateOf(x) === 'merged'); if (!e) return '';
  return `<section class="lc-news"><h2><span>Captain’s log</span></h2>${logEntry(e, true)}${more('#log/' + e.id, 'Read this entry')}</section>`;
}
function home() {
  const wait = me.public && !S.heard ? '<p class="lc-note">Waiting for the first report from the test lab. The guide and the battles already work.</p>' : '';
  const front = `<div class="lc-split"><div class="stack">${tactical()}</div><div class="stack">${closeness()}${me.public ? solid() : ''}${story()}</div></div>`;
  if (me.public) return wait + front + news();
  // At home the page is a tool first: what waits and what broke, then the lab, then what a visitor sees.
  return `<div class="lc-ops"><div class="stack">${needPanel()}${solid()}${sincePanel()}${capPanel()}</div><div class="stack">${sessionPanel()}</div></div>${front}<div class="lc-ops"><div class="stack">${oldPanel()}${wrongPanel()}${pulsePanel()}</div><div class="stack">${codePanel()}${progressPanel()}${logPanel(8)}</div></div>`;
}
function battleList() {
  const all = battleRuns(), live = liveRuns(), old = all.filter(r => !live.includes(r));
  const item = r => `<li><div><h3>${kind(r)} <span>on ${server(r)}</span></h3><p>${r.live ? `<b class="good">● Live</b>, started ${age(r.started)} ago` : `${esc(day(r.started))} · recorded ${age(r.last)} ago`}${counts(r) ? ' · ' + counts(r) : ''}${r.track ? ` · positions ${TRACK_FILE}` : ''}</p><p class="faint">${esc(r.run)}${r.build ? ` · build ${esc(String(r.build).slice(0, 12))}` : ''}</p></div>${go(toRun(r), r.live ? 'Watch live' : 'View replay', r.live ? 'main' : 'calm')}</li>`;
  return `<div class="stack">${panel('', `Live now · ${live.length}`, 'battles', live.length ? `<ul class="lc-list">${live.map(item).join('')}</ul>` : '<p>No battle is live right now. The replays below work at any time.</p>')}${panel('', 'Available replays', 'battles', old.length ? `<ul class="lc-list">${old.map(item).join('')}</ul>` : '<p>No replay is available.</p>')}</div>`;
}
/* The activity says what a public record says and no more: "merged" is not "tested". */
function entry(e) {
  const pr = /^PR #(\d+) (opened|merged|closed)[^:]*: (.+)$/.exec(e.text), n = /^Checks closed: (\d+) to (\d+) of (\d+)$/.exec(e.text);
  const link = pr && repoUrl() ? out(`${repoUrl()}/pull/${pr[1]}`, `Change #${pr[1]}`) : pr ? `Change #${pr[1]}` : '';
  const [head, text] = pr ? [pr[3], {merged: 'This is in the code now.', opened: 'This was proposed and is being checked.', closed: 'This proposal was closed.'}[pr[2]]]
    : n ? [`${n[2]} of ${n[3]} questions answered`, +n[2] > +n[1] ? `${plural(n[2] - n[1], 'more question')} answered. Before, it was ${n[1]}.` : `It was ${n[1]} before: an earlier answer is open again and needs more evidence.`] : [e.text, ''];
  return `<article class="lc-entry"><time datetime="${new Date(e.at * 1000).toISOString()}" title="${esc(new Date(e.at * 1000).toLocaleString([], {dateStyle: 'full', timeStyle: 'long'}))}">${clock(e.at)}</time><div><h3>${e.kind === 'broken' ? '▲ ' : e.kind === 'you' ? '◆ ' : e.kind === 'cleared' ? '✓ ' : ''}${esc(head)}</h3>${text || link ? `<p>${text}${link ? ` ${link}` : ''}</p>` : ''}</div></article>`;
}
function activity() {
  const days = new Map(), name = t => new Date(t * 1000).toLocaleDateString([], {weekday: 'long', month: 'long', day: 'numeric'}), today = name(now());
  for (const e of events) { const d = name(e.at); days.set(d, [...(days.get(d) || []), e]); }
  return `<div class="stack">${me.public ? '' : signText('the reports of the sessions')}${[...days].map(([d, l]) => `<section><h2><span>${d === today ? 'Today' : esc(d)}</span></h2>${l.map(entry).join('')}</section>`).join('') || '<p class="quiet">Nothing has changed since this page started to remember.</p>'}${more('#progress', 'See what still needs testing')}</div>`;
}

/* ---------- kept up with every reading ---------- */
function sync() {
  const html = intro(), box = $('#intro');
  if (box.dataset.was !== html) { const t = document.createElement('template'); t.innerHTML = html; morph(box, t.content); box.dataset.was = html; }
  const nav = $('.lc-nav .lc-guide');
  for (const [id] of VIEWS) if (!document.querySelector(`[data-station="${CSS.escape(id)}"]`)) make('a', 'small', `<i class="num"></i><b>${esc(labels(id))}</b>`, e => { e.href = '#' + id; e.dataset.station = id; nav.before(e); });       // pages of others, where there are any
  const v = view(), live = liveRuns().length, fly = flying(), say = {battle: live ? `${live} live` : '', progress: S.records ? `${S.records.closed}/${S.records.checks}` : '', tests: fly ? `${fly} flying` : ''};
  document.querySelectorAll('[data-station]').forEach(a => {
    v === a.dataset.station ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current');
    const i = a.firstElementChild, text = say[a.dataset.station] || ''; if (i.textContent !== text) i.textContent = text;
  });
  document.body.classList.toggle('lc-public', !!me.public);
  if (me.public) document.title = `${$('#intro h1')?.textContent || 'Mission control'} · OpenBC mission control`;
}

/* ---------- guide and tour ---------- */
const fold_ = (q, a) => `<details class="fold" data-k="guide:${q}"><summary><span>${q}</span></summary><div class="body"><p>${a}</p></div></details>`;
const shut = '<button type="button" class="lc-act calm" data-shut>Close</button>';
function guide() {
  const d = $('#guide'), repo = repoUrl();
  d.innerHTML = `<div class="lc-dtop"><h2 id="guidehead">Guide</h2>${shut}</div>
    <p>OpenBC is a new multiplayer server for the 2002 game Star Trek: Bridge Commander, built by its community. This page shows the tests that help us get the game right. You cannot break anything here.</p>
    <p>${tourButton}</p><h3>Questions</h3>
    ${fold_('Can I play here?', 'This page lets you watch tests. To play you need Bridge Commander and a server accepting players.')}
    ${fold_('Is someone flying those ships?', 'Software pilots fly the tests. A ship on the display does not mean that a person is playing.')}
    ${fold_('Why do the same test twice?', 'We do it once on the original server and once on OpenBC, and then again. Even the original does not give the same result every time, so one pair proves little.')}
    ${fold_('Is the Dauntless in this battle?', 'No. The Dauntless is the ship you command in the game, and this page is made to look like her console. A battle can have any ship a test asks for.')}
    <h3>Words you’ll see</h3>
    ${fold_('Stock', 'The original game and its server, version 1.1, as it was sold and patched.')}
    ${fold_('Check, flight, match', 'A check is one question about the game. A flight is one attempt to test it. A match is a whole game with its rounds.')}
    ${fold_('Matched, proven, different', `✓ Matched: both servers agreed in repeated tests. ✓ Proven: shown another way, for example from the code. ≠ Different: they did not agree, and we are on it. ◇ Different on purpose: we decided to do it another way. ◷ Waiting: not settled yet.`)}
    ${fold_('Telemetry', 'Measurements with a time on them, sent by the games and servers while they fly. The battle display is drawn from them.')}
    ${fold_('Build', 'One particular version of OpenBC. When the code changes, some tests have to be flown again.')}
    <h3>Displays</h3><p>All three show the same information.</p><dl class="setup">${ERAS.map(([, n, t]) => `<dt>${n}</dt><dd>${t}</dd>`).join('')}</dl>
    <h3>Keys</h3><dl class="setup">${VIEWS.slice(0, 9).filter(v => !v[2]).map((v, i) => `<dt>${i + 1}</dt><dd>${esc(STATIONS.find(s => s[0] === v[0])?.[1] || labels(v[0]))}</dd>`).join('')}<dt>D</dt><dd>the next display</dd><dt>Space, ← →</dt><dd>in a battle: play or pause, five seconds back or on</dd><dt>← →, Esc</dt><dd>in Progress: the question beside, one level out</dd></dl>
    ${repo ? `<p>${out(repo, 'OpenBC on GitHub')}</p>` : ''}<p class="faint">Lettering: Antonio, under the <a href="designs/antonio-OFL.txt">SIL Open Font License</a>.</p>`;
  if (!d.open) d.showModal(); d.scrollTop = 0;
}
function tour(i) {
  const r = battleOf(), d = $('#tour'), g = $('#guide');
  const steps = [['Welcome aboard', 'We’re building a new multiplayer server for Bridge Commander. You can watch the tests without changing anything.'],
    ['Follow a battle', r ? 'Choose a ship. The display shows what the server recorded. Follow a hit to see which shield changed.' : 'In a test, ships fight in the original game and on OpenBC. When a battle is on record, you can choose a ship and see each hit it takes.'],
    ['Compare the results', 'We repeat the same situation in the original game and in OpenBC. See what agreed, what differed and what we still need to test.']];
  const end = r ? go(toRun(r), r.live ? 'Watch live' : 'View replay', 'main') : go(seen.feature ? toCheck(seen.feature) : '#progress', 'Read a comparison', 'main');
  d.innerHTML = `<p class="lc-step">${i + 1} of 3</p><h2 id="tourhead" tabindex="-1">${steps[i][0]}</h2><p>${steps[i][1]}</p><div class="lc-row">${shut}${i ? `<button type="button" class="lc-act calm" data-tour="${i - 1}">Back</button>` : ''}${i < 2 ? `<button type="button" class="lc-act" data-tour="${i + 1}">Next</button>` : end}</div>`;
  d.querySelector('.lc-row a')?.addEventListener('click', () => d.close());
  if (g.open) g.close();
  if (!d.open) d.showModal();
  $('#tourhead').focus();
}
const next = way => show(ERAS[(ERAS.findIndex(e => e[0] === era) + way + ERAS.length) % ERAS.length][0], true);
document.addEventListener('keydown', e => {
  if (e.key.toLowerCase() !== 'd' || e.ctrlKey || e.metaKey || e.altKey || /INPUT|TEXTAREA|SELECT/.test(e.target.tagName) || document.querySelector('dialog[open]')) return;
  next(e.shiftKey ? -1 : 1);
});
on();
return {page, sync};
})();
draw();
