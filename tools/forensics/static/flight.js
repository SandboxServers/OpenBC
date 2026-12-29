'use strict';
// The flight recorder: ours over one run of the original, seen from above, on one clock.
{
  const COLOUR = {original: '#8a8a8a', ours: '#338ced'};
  let kept = {};
  window.fxForget = () => { kept = {}; };

  // The row of a ship at a time: between two rows its place is in between.
  function at(rows, t) {
    if (!rows || !rows.length || t < rows[0][0] - 1.5) return null;
    let low = 0, high = rows.length;
    while (low < high) { const m = (low + high) >> 1; if (rows[m][0] <= t) low = m + 1; else high = m; }
    const a = rows[Math.max(0, low - 1)], b = rows[low];
    if (!b) return t - a[0] > 3 ? null : a;
    if (low === 0) return a;
    if (b[0] - a[0] > 3) return t - a[0] > 3 ? null : a;
    const f = (t - a[0]) / (b[0] - a[0]), out = a.slice();
    for (let i = 1; i <= 3; i++) out[i] = a[i] + (b[i] - a[i]) * f;
    return out;
  }

  // Which game's word is taken for a ship: its own player's, or the one picked.
  // A player who came back writes a second record (beta2): the one that has this moment.
  function rowsOf(run, ship, observer, t) {
    if (!run) return null;
    if (observer !== 'own') return run.seen[observer]?.[ship];
    const name = ship.toLowerCase();
    const theirs = Object.keys(run.seen).filter(k => k.startsWith(name) && /^\d*$/.test(k.slice(name.length)));
    const tracks = [...theirs, 'server', ...Object.keys(run.seen)].map(k => run.seen[k]?.[ship]).filter(Boolean);
    return tracks.find(rows => at(rows, t)) || tracks[0];
  }

  const WHAT = {place: 'where it is', speed: 'how fast it goes', facing: 'which way it faces', hull: 'its hull', shields: 'its shields', systems: 'its systems', missing: 'that it is there', leftover: 'that it is gone', twice: 'that there is one of it', clash: 'which ship it is'};

  // Who held something else than whom, in each run, and where in time.
  function ghosts(out, runs, jump) {
    const said = ['ours', 'original'].filter(side => runs[side]).map(side => {
      const g = runs[side].ghosts, name = side === 'ours' ? 'In ours' : 'In the original';
      if (!g) return `<p class="dim">${name}: not known, there are no two records to hold against each other.</p>`;
      if (!g.list.length) return `<p class="dim">${name}: every game saw the same ships, within the allowance for delay.</p>`;
      const pairs = {};
      for (const e of g.list) { const k = e.seer + ' against ' + e.against; (pairs[k] ||= []).push(e); }
      const rows = Object.entries(pairs).map(([pair, list]) => det(`fx:g:${side}:${pair}`, 'fold',
        `${esc(pair)} <span class="dim">${list.length} time${list.length > 1 ? 's' : ''}, longest ${Math.max(...list.map(e => e.for))} s</span>`,
        list.map(e => `<div class="row"><button type="button" data-t0="${e.from}">${e.from.toFixed(0)} s</button><span class="grow">${esc(e.ship)}: ${esc(WHAT[e.what] || e.what)}${e.worst ? `, off by up to ${e.worst}` : ''}</span><span class="num dim">${e['to the end'] ? 'to the end' : e.for + ' s'}</span></div>`).join(''))).join('');
      return `<p>${name}, ${g.list.length} stretch${g.list.length > 1 ? 'es' : ''} in which a game held something else than another:</p><div class="folds">${rows}</div>`;
    }).join('');
    out.innerHTML = said;
    out.querySelectorAll('[data-t0]').forEach(b => b.onclick = () => jump(+b.dataset.t0));
  }

  // What the grader saw differ, in a line: at that moment the picture may show nothing.
  const differs = i => [i.ship && i.ship + "'s", i.quantity].filter(Boolean).join(' ') + (i.off !== undefined ? `, ${i.off} from the original's`
    : i.original !== undefined ? `: ${i.ours.slice(0, 60)} on ours, ${i.original.slice(0, 80)} on the original` : ' did not happen on ours')
    + (i.screen ? ` (${i.screen}'s screen)` : '');

  function build(box, data, first, items) {
    const runs = {original: data.original, ours: data.ours};
    const ships = [...new Set(Object.values(runs).filter(Boolean).flatMap(r => Object.values(r.seen).flatMap(Object.keys)))].sort();
    const observers = [...new Set(Object.values(runs).filter(Boolean).flatMap(r => Object.keys(r.seen)))];
    const length = data.ours.length;
    let t = first !== null && data.ours.steps[first] ? data.ours.steps[first].at : 0;
    let observer = 'own', playing = null;
    const fromBase = !!data.ours.base && (!data.original || !!data.original.base);
    let frame = fromBase ? 'base' : 'map';
    // A row's place in a frame: of the map, or from where that run's starbase was.
    const moved = (row, run, way) => way === 'map' || !run.base ? row : row.map((v, i) => i >= 1 && i <= 3 ? v - run.base[i - 1] : v);
    box.innerHTML = `<p class="dim">${data.original ? `<b style="color:${COLOUR.ours}">▲ ours</b> over <b style="color:${COLOUR.original}">▲ the original</b> (${esc(data.with)}).` : 'No run of the original is alike enough to lay under it.'}
        ${esc(data.note)}</p>
      ${fromBase ? `<p class="dim">The starbase is elsewhere in every launch. ${esc(data.ours.placed.join(' and '))} ${data.ours.placed.length > 1 ? 'were' : 'was'} put beside it, so ${data.ours.placed.length > 1 ? 'their' : 'its'} distance apart is measured from the starbase; other ships' from the map.</p>` : ''}
      <div class="fx-bar"><button type="button" data-do="play">▶</button><input type="range" min="0" max="${length}" step="0.25" aria-label="time"><span class="num" data-out="time"></span></div>
      <div class="fx-bar"><label>Seen by <select data-do="observer"><option value="own">each ship's own game</option>${observers.map(o => `<option>${esc(o)}</option>`).join('')}</select></label>
        ${fromBase ? '<label>Picture from <select data-do="frame"><option value="base">the starbase</option><option value="map">the map</option></select></label>' : ''}
        ${first !== null ? '<button type="button" data-do="mark">⚑ where they part</button>' : ''}<span class="dim" data-out="step"></span></div>
      ${items?.length ? `<p>⚑ First difference: ${esc(differs(items[0]))}${items.length > 1 ? `, and ${items.length - 1} more` : ''}.</p>` : ''}
      <canvas class="fx-canvas"></canvas>
      <div class="scroll"><table><thead><tr><th>Ship</th><th>Apart</th><th>Hull, original · ours</th><th>Shields, original</th><th>Shields, ours</th></tr></thead><tbody data-out="ships"></tbody></table></div>
      <div data-out="ghosts"></div>`;
    const canvas = box.querySelector('canvas'), slider = box.querySelector('input');

    // One frame for the whole flight, so that nothing jumps: seen from above.
    const xs = [], ys = [];
    for (const r of Object.values(runs)) if (r) for (const s of Object.values(r.seen)) for (const rows of Object.values(s)) for (const row of rows)
      for (const way of fromBase ? ['base', 'map'] : ['map']) { const m = moved(row, r, way); xs.push(m[1]); ys.push(m[2]); }
    const span = Math.max(20, Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys)) * 1.15;
    const mid = [(Math.max(...xs) + Math.min(...xs)) / 2, (Math.max(...ys) + Math.min(...ys)) / 2];

    function draw1() {
      const size = Math.min(canvas.clientWidth, 640) || 320, ratio = window.devicePixelRatio || 1;
      canvas.style.height = size + 'px';
      canvas.width = canvas.clientWidth * ratio; canvas.height = size * ratio;
      const c = canvas.getContext('2d');
      c.scale(ratio, ratio);
      const scale = size / span;
      const place = (row, run) => { const m = moved(row, run, frame); return [canvas.clientWidth / 2 + (m[1] - mid[0]) * scale, size / 2 - (m[2] - mid[1]) * scale]; };
      const unit = [1, 10, 100, 1000].find(u => u * scale > 40) || 1000;
      c.strokeStyle = c.fillStyle = '#999'; c.font = '11px sans-serif';
      c.beginPath(); c.moveTo(8, size - 10); c.lineTo(8 + unit * scale, size - 10); c.stroke(); c.fillText(unit + ' units, from above', 8, size - 16);
      const rows = [];
      for (const ship of ships) {
        const here = {};
        for (const [side, run] of Object.entries(runs)) {
          const track = rowsOf(run, ship, observer, t), row = at(track, t);
          if (!row) continue;
          here[side] = row;
          c.strokeStyle = c.fillStyle = COLOUR[side];
          c.globalAlpha = 0.5; c.beginPath();
          let pen = false;
          for (const past of track) if (past[0] > t - 15 && past[0] <= t) { const [x, y] = place(past, run); pen ? c.lineTo(x, y) : c.moveTo(x, y); pen = true; }
          c.stroke(); c.globalAlpha = 1;
          const [x, y] = place(row, run);
          c.lineWidth = 2;
          if (row[9]) { c.beginPath(); c.moveTo(x - 6, y - 6); c.lineTo(x + 6, y + 6); c.moveTo(x + 6, y - 6); c.lineTo(x - 6, y + 6); c.stroke(); }
          else {
            const angle = row[4] === null ? Math.PI / 2 : Math.atan2(row[5], row[4]);
            c.save(); c.translate(x, y); c.rotate(-angle);
            c.beginPath(); c.moveTo(9, 0); c.lineTo(-6, 5); c.lineTo(-6, -5); c.closePath();
            side === 'ours' ? c.fill() : c.stroke(); c.restore();
          }
          if (side === 'ours' || !runs.ours) c.fillText(ship, x + 9, y - 6);
        }
        rows.push([ship, here]);
      }
      const shields = row => row ? row[8].map(v => `<i class="fx-shield" title="${v}" style="height:${Math.max(1, (v || 0) / 6)}px"></i>`).join('') : '<span class="faint">not there</span>';
      const hull = row => row ? (row[9] ? 'dead' : row[7] ?? '?') : '–';
      box.querySelector('[data-out=ships]').innerHTML = rows.map(([ship, h]) => {
        const way = fromBase && (ship === 'Starbase' || data.ours.placed.includes(ship)) ? 'base' : 'map';
        const [o, u] = ['original', 'ours'].map(side => h[side] && moved(h[side], runs[side], way));
        const apart = o && u ? Math.hypot(u[1] - o[1], u[2] - o[2], u[3] - o[3]).toFixed(1) : '–';
        return `<tr><td>${esc(ship)}</td><td class="num">${apart}</td><td class="num">${hull(h.original)} · ${hull(h.ours)}</td><td>${shields(h.original)}</td><td>${shields(h.ours)}</td></tr>`;
      }).join('');
      const steps = data.ours.steps, k = steps.reduce((n, s, i) => s.at <= t ? i : n, 0);
      box.querySelector('[data-out=step]').textContent = `step ${k + 1} of ${steps.length}: ${steps[k].do}${first === k ? ' — first difference' : ''}`;
      box.querySelector('[data-out=time]').textContent = `${t.toFixed(1)} / ${length.toFixed(0)} s`;
      slider.value = t;
    }

    const stop = () => { clearInterval(playing); playing = null; box.querySelector('[data-do=play]').textContent = '▶'; };
    slider.oninput = () => { t = +slider.value; draw1(); };
    box.querySelector('[data-do=observer]').onchange = e => { observer = e.target.value; draw1(); };
    ghosts(box.querySelector('[data-out=ghosts]'), runs, time => { stop(); t = Math.max(0, Math.min(length, time)); draw1(); });
    const picker = box.querySelector('[data-do=frame]');
    if (picker) picker.onchange = e => { frame = e.target.value; draw1(); };
    const mark = box.querySelector('[data-do=mark]');
    if (mark) mark.onclick = () => { stop(); t = data.ours.steps[first].at; draw1(); };
    box.querySelector('[data-do=play]').onclick = e => {
      if (playing) return stop();
      e.target.textContent = '❚❚';
      if (t >= length) t = 0;
      playing = setInterval(() => { if (!canvas.isConnected) return stop(); t = Math.min(length, t + 0.2); draw1(); if (t >= length) stop(); }, 100);
    };
    draw1();
  }

  window.fxFlight = async (box, run, judged) => {
    box.innerHTML = '<p class="quiet">Reading the recording…</p>';
    let data;
    try {
      const cache = kept;                   // an answer of an earlier sign-in stays with it
      data = cache[run] || await api('api/forensics/flight?run=' + encodeURIComponent(run));
      if (!data.error) cache[run] = data;
      judged ||= await api('api/forensics/run?run=' + encodeURIComponent(run)).catch(() => null);
    } catch (e) { box.innerHTML = `<p class="quiet">${esc(e.message)}</p>`; return; }
    if (!box.isConnected) return;
    if (data.error) { box.innerHTML = `<p class="quiet">${esc(data.error)}</p>`; return; }
    const first = judged?.found?.first;
    build(box, data, first ? first.step : null, first?.items);
  };
}
