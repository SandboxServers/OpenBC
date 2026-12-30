'use strict';
/* The original games of a fight side by side: view.py has what each figure is. */
(() => {
const R = {d: null, error: '', at: 0, pick: null};
const HUES = {Alpha: '#338ced', Beta: '#e76624', Gamma: '#00a888', Delta: '#d28e05'}, hue = g => HUES[g.who] || 'var(--ink2)';
const n0 = x => x == null ? 'not known' : Math.round(x).toLocaleString('en-US');
const mins = s => s == null ? 'not known' : s < 90 ? Math.round(s) + ' s' : s >= 10800 ? Math.round(s / 3600) + ' h' : Math.round(s / 60) + ' min';
const total = g => g.aboard.reduce((n, [a, b]) => n + b - a, 0);
const fix = g => g.reserve ? (g.fix ? 'in place, with a large reserve' : 'the large reserve only') : g.fix == null ? 'not told' : g.fix ? 'in place' : 'not there';
const helped = g => g.reserve && !g.fix ? 'with the large reserve only' : g.fix == null ? '' : g.fix ? 'with the fix' : 'without the fix';
const chose = g => ({accepted: 'said OK to it', refused: 'said Cancel to it'})[g.choice] || '';
const END = {crashed: '▲ crashed', refused: 'said Cancel and went back', left: 'left as planned', stayed: '✓ flew to the end', unknown: 'its log stops early; why isn’t known'};
const shot = x => x == null ? 'not known' : `${n0(x.torpedo)} and ${n0(x.pulse)}`;
const short = r => r.id.replace(/-(ours|original)-client/, '');
const flew = r => r.games.filter(g => g.line.length > 1);
const here = () => { const id = decodeURIComponent(location.hash.split('/')[1] || ''); return R.all.find(r => r.id === id) || R.d.runs[0]; };

async function load() {
  R.at = Date.now();
  try { const d = await api('api/realgames'); R.all = d.runs; d.runs = d.runs.filter(r => flew(r).length); R.d = d; R.error = ''; } catch (e) { R.error = e.message; }
  draw();
}
// One sentence a game: what became of its count.
function sentence(g) {
  const from = (g.line.find(p => p[0] >= g.joined + 30) || g.line[0])[1], a = Math.max(...g.line.map(p => p[1])), b = g.line[g.line.length - 1][1], with_ = helped(g) && ' ' + helped(g);
  if (g.why === 'crashed') return `<b>${esc(g.who)}</b>${with_} crashed after ${mins(g.ended - g.joined)} with ${n0(b)} left of ${n0(a)}.`;
  if (from - b < 6) return `<b>${esc(g.who)}</b>${with_} kept its reserve: ${n0(b)} at the end.`;
  return `<b>${esc(g.who)}</b>${with_} went down from ${n0(from)} to ${n0(b)} in ${mins(g.ended - g.joined)}.${g.left ? ` At that pace it would last about ${mins(g.left)} more (estimated).` : ''}${g.ships_left ? ` It fell only when ${g.who} lost a ship, by about ${n0(g.falls[0] / g.deaths)} each time, and not for shots.` : ''}`;
}
function chart(r) {
  const games = flew(r), w = 1000, h = 260, to = Math.max(...games.map(g => g.ended)), top = Math.max(...games.flatMap(g => g.line.map(p => p[1]))) * 1.06;
  const x = t => (t / to * w).toFixed(1), y = v => (h - v / top * h).toFixed(1), step = [1, 2, 5, 10, 20, 30, 60].find(m => to / 60 / m <= 7) || 120, marks = [];
  for (let m = step; m * 60 < to * .95; m += step) marks.push(m);
  const ten = 10 ** Math.floor(Math.log10(top)), rung = [.1, .25, .5, 1, 2.5].map(k => k * ten).find(k => top / k <= 5), each = [1, 2, 3, 4, 5].map(k => k * rung).filter(v => v < top);
  R.scale = {to, games};
  return `<div id="rgchart" style="position:relative;touch-action:pan-y"><svg viewBox="0 0 ${w} ${h}" preserveAspectRatio="none" style="width:100%;height:260px;display:block" role="img" aria-label="What each game has left, over the test; the table below has the figures">
    ${each.map(v => `<line x1="0" x2="${w}" y1="${y(v)}" y2="${y(v)}" stroke="var(--line)" vector-effect="non-scaling-stroke"/>`).join('')}<line x1="0" x2="${w}" y1="${h}" y2="${h}" stroke="var(--ink2)" vector-effect="non-scaling-stroke"/>
    ${games.map(g => `<path d="M${g.line.map(p => x(p[0]) + ',' + y(p[1])).join('L')}" fill="none" stroke="${hue(g)}" stroke-width="2.5" ${g.fix === false && !g.reserve ? 'stroke-dasharray="7 4"' : ''} vector-effect="non-scaling-stroke"/>`).join('')}
    <line id="rgcur" y1="0" y2="${h}" stroke="var(--ink)" vector-effect="non-scaling-stroke" style="display:none"/></svg>
    ${each.map(v => `<span class="faint num" style="position:absolute;left:4px;top:${y(v)}px;font-size:13px">${n0(v)}</span>`).join('')}
    ${games.filter(g => g.why === 'crashed').map(g => { const p = g.line[g.line.length - 1]; return `<b style="position:absolute;left:${x(p[0]) / 10}%;top:${y(p[1])}px;transform:translate(-100%,-110%);white-space:nowrap">▲ ${esc(g.who)} crashed</b>`; }).join('')}</div>
  <div class="faint num" style="position:relative;height:22px;font-size:13px">${marks.map(m => `<span style="position:absolute;left:${x(m * 60) / 10}%;transform:translateX(-50%)">${m} min</span>`).join('')}</div>
  <p class="blegend">${games.map(g => `<span><i style="background:${hue(g)}"></i>${esc(g.who)}${helped(g) && ', ' + helped(g)}${g.fix === false && !g.reserve ? ' (dashed)' : ''}</span>`).join('')}</p><p id="rgtip" class="num" style="min-height:1.6em"></p>`;
}
function table(r) {
  const g = r.games, line = (name, of, about = '') => `<tr><th scope="row">${name}${about ? `<div class="faint">${about}</div>` : ''}</th>${g.map(x => `<td class="num">${of(x)}</td>`).join('')}</tr>`;
  const last = x => x.line.length ? x.line[x.line.length - 1][1] : null;
  return `<div class="scroll"><table><thead><tr><th></th>${g.map(x => `<th>${esc(x.who)}${/\d$/.test(x.name) ? ', back again' : ''}</th>`).join('')}</tr></thead><tbody>
    ${line('How it ended', x => END[x.why])}
    ${line('The fix', x => `${x.joined == null ? 'never got in' : fix(x)}${chose(x) ? `<div class="faint">${chose(x)}</div>` : ''}`)}
    ${line('Reserve left', x => x.joined == null ? '–' : n0(last(x)), 'at nought the game crashes')}
    ${line('Lost with its ships', x => !x.falls ? '–' : `${n0(x.falls[0])}<div class="faint">otherwise ${n0(x.falls[1])}</div>`, 'of the reserve, in the seconds around each loss')}
    ${line('Would last', x => x.left || x.ships_left ? `about ${x.left ? mins(x.left) : plural(Math.round(x.ships_left), 'lost ship')} more<div class="faint">estimated</div>` : '–', 'at the pace so far')}
    ${line('Connected', x => x.joined == null ? '–' : mins(x.ended - x.joined))}
    ${line('Aboard a ship', x => x.joined == null ? '–' : mins(total(x)), 'the rest is loading, or between two ships')}
    ${line('Ships lost', x => n0(x.deaths))}
    ${line('Others’ shots seen', x => x.joined == null ? '–' : shot(x.seen), 'torpedoes and pulse bolts sent the ordinary way; quieter ones aren’t counted')}
    ${line('Own shots', x => x.joined == null ? '–' : shot(x.shots), 'torpedoes and pulse bolts, by the server’s log')}
    ${line('Quieter shots', () => r.quiet == null ? 'not told' : (r.quiet ? 'on' : 'off') + (r.quiet_told ? '<div class="faint">as the testers told</div>' : ''), 'the server’s other way to spare the reserve')}
    ${line('Longest standstill', x => x.stall ? `${x.stall[0].toFixed(1)} s<div class="faint">at ${mins(x.stall[1])}</div>` : 'not known', 'one picture to the next, after the start')}
  </tbody></table></div>`;
}
function html() {
  if (!R.busy && Date.now() - R.at > 20000) { R.busy = true; setTimeout(() => load().finally(() => { R.busy = false; })); }
  if (!R.d) return panel('', 'The original games in a fight', null, `<p class="quiet">${R.error ? 'Cannot be read just now: ' + esc(R.error) : 'Loading…'}</p>`);
  const {runs, reading, named} = R.d, more = reading ? `<p class="quiet">${plural(reading, 'recording')} still being read.</p>` : '';
  if (!runs.length) return panel('', 'The original games in a fight', null, more || `<p class="quiet">${named ? 'No recording here in which the games counted.' : 'No folder of recordings is named in the configuration (“real_games”).'}</p>`);
  const r = here(), games = flew(r);
  return panel('', 'The original games in a fight', null, `<p>The original game has a fault: every torpedo and every pulse shot uses up a little of a reserve that never comes back, and when it’s gone, the game crashes. This is how far each game got.</p>
      <p>${games.map(sentence).join('<br>') || 'No game of this test got as far as a fight.'}</p>${games.some(g => g.ships_left) ? '<p class="faint">Why a lost ship costs something: when the new ship comes in, the game uses up about one for every shot in the air just then. Shown in two test flights: with nobody firing it cost nothing, with 60 captains firing about 80 to 110 each time. The fix doesn’t cause it; without it a new ship cost more.</p>' : ''}${games.length ? chart(r) : ''}`)
    + panel('', 'Game by game', null, table(r) + `<p class="faint" style="margin-bottom:1.5em">Test ${esc(short(r))}, ${esc(new Date(r.began * 1000).toLocaleString([], {dateStyle: 'medium', timeStyle: 'short'}))}, on ${r.server === 'ours' ? 'our server' : 'the original server'}${r.build ? `, build ${esc(r.build)}` : ''}, ${r.drawn ? 'drawn' : 'without a picture'}. The reserve is measured inside each game, once a second. One test is one test: it takes several to call the fix proven.</p>`)
    + panel('', 'Other tests', null, `${more}${list(runs.slice(0, 6), r)}${runs.length > 6 ? det('rg:more', 'fold', plural(runs.length - 6, 'older one'), list(runs.slice(6), r)) : ''}${R.all.length > runs.length ? det('rg:none', 'fold', `${plural(R.all.length - runs.length, 'attempt')} in which no game got in`, list(R.all.filter(o => !runs.includes(o)), r)) : ''}`);
}
const list = (runs, r) => `<div class="scroll"><table><tbody>${runs.map(o => `<tr${o === r ? ' aria-current="true"' : ''}><td><a href="#realgames/${encodeURIComponent(o.id)}" data-f="rg:${esc(o.id)}">${esc(short(o))}</a></td><td>${esc(new Date(o.began * 1000).toLocaleString([], {dateStyle: 'medium', timeStyle: 'short'}))}</td><td>${plural(flew(o).length, 'game')}</td><td>${(n => n ? `▲ ${n} crashed` : 'none crashed')(o.games.filter(g => g.why === 'crashed').length)}</td></tr>`).join('')}</tbody></table></div>`;
function after() {
  const c = document.querySelector('#rgchart'), tip = document.querySelector('#rgtip'), cur = document.querySelector('#rgcur'); if (!c) return;
  c.onpointermove = e => {
    const box = c.getBoundingClientRect(), f = Math.max(0, Math.min(1, (e.clientX - box.left) / box.width)), t = f * R.scale.to;
    cur.style.display = ''; cur.setAttribute('x1', f * 1000); cur.setAttribute('x2', f * 1000);
    tip.textContent = `${mins(t)}: ` + R.scale.games.map(g => { const p = g.line.filter(q => q[0] <= t).pop(); return `${g.who} ${!p ? 'not in yet' : t > g.ended + 15 ? 'gone' : n0(p[1])}`; }).join(' · ');
  };
  c.onpointerleave = () => { cur.style.display = 'none'; tip.textContent = ''; };
}
addView('realgames', html, after);
load();
})();
