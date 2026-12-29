'use strict';
/* Poster: four statements, one a screen. No library: layout, fitting and movement are CSS. */
(() => {
  let said = '';
  // Breaks a statement into lines of like length, so that it fills the sheet.
  function breaks(text, tall) {
    const w = text.split(' '), best = {score: Infinity, lines: [text]};
    const target = tall ? Math.max(6, Math.sqrt(text.length * 1.1)) : Math.max(9, Math.sqrt(text.length * 4.6));
    (function go(i, lines) {
      if (i === w.length) {
        const max = Math.max(...lines.map(l => l.length)), score = lines.reduce((a, l) => a + (max - l.length) ** 2, 0) + (max - target) ** 2 * 3;
        if (score < best.score) { best.score = score; best.lines = lines; }
        return;
      }
      for (let j = i + 1; j <= w.length; j++) go(j, [...lines, w.slice(i, j).join(' ')]);
    })(0, []);
    return best.lines;
  }
  function fit(h, room) {
    h.style.setProperty('--fit', '100px');
    const wide = Math.max(...[...h.children].map(l => { const r = document.createRange(); r.selectNodeContents(l); return r.getBoundingClientRect().width; }));
    const box = h.parentElement.getBoundingClientRect(), pad = parseFloat(getComputedStyle(h.parentElement).paddingLeft) * 2;
    h.style.setProperty('--fit', Math.floor(Math.min(98 * (box.width - pad) / wide, room / (h.children.length * .86))) + 'px');
  }
  let watch = null;
  function setHead(root) {
    const h = root.querySelector('h1'), tall = innerWidth < innerHeight;
    h.innerHTML = breaks(said, tall).map((l, i) => `<span class="ln" style="--i:${i}"><span>${esc(l)}</span></span>`).join(' ');
    fit(h, innerHeight * (tall ? .62 : .66));
  }
  Design.add('poster', {
    mount(root) {
      said = '';
      root.innerHTML = `<div class="sheet one1"><h1 aria-live="polite"></h1><div class="causes"></div></div>
        <div class="sheet s-air" ${opens('air', 'flights in the air')}><div class="marks" aria-hidden="true"></div><div class="big" data-n="fly"></div><div class="cap2" data-n="flysay"></div></div>
        <div class="sheet s-who"><div class="cap2" data-n="who"></div><div class="crowd"></div></div>
        <div class="sheet s-war" ${opens('battle', 'the last battle')} hidden><div class="big" data-n="hits"></div><div class="cap2" data-n="war"></div></div>
        <div class="sheet s-far" ${opens('prog', 'progress toward parity')}><div class="cap2" data-n="far"></div><div class="bars"></div></div>`;
      watch = () => said && setHead(root);
      addEventListener('resize', watch);
    },
    stop() { removeEventListener('resize', watch); document.documentElement.style.removeProperty('--sheet'); document.documentElement.style.removeProperty('--type'); },
    update(d, root) {
      const put = (n, html) => { const e = root.querySelector(`[data-n="${n}"]`); if (e.dataset.was !== html) { e.innerHTML = html; e.dataset.was = html; } };
      const mood = d.starting.length ? 'asleep' : d.you.length ? 'you' : d.broken.length ? 'broken' : 'well';
      root.dataset.mood = mood;
      const paint = getComputedStyle(root.querySelector('.one1'));
      const colours = {well: ['#1a3fd6', '#f3efe6'], broken: ['#f2311b', '#16130f'], you: ['#ffc800', '#16130f'], asleep: ['#b9b2a3', '#16130f']}[mood];
      document.documentElement.style.setProperty('--sheet', colours[0]); document.documentElement.style.setProperty('--type', colours[1]);
      const text = gist(d);
      if (text !== said) { said = text; setHead(root); }
      const slow = d.broken.filter(a => a.key.startsWith('stuck:')), rest = [...d.you, ...d.broken.filter(a => !slow.includes(a) || slow.length < 2)].slice(0, 4);
      const causes = rest.map(a => `<button type="button" ${opens(a.sheet)}>${esc(a.title)}<small>${a.since ? `for ${dur(d.now - a.since)}` : esc(a.detail)}</small></button>`);
      if (slow.length > 1) causes.push(`<button type="button" ${opens('need')}>${upper(word(slow.length))} flights run far too long<small>the oldest for ${dur(d.now - Math.min(...slow.map(a => a.since)))}</small></button>`);
      if (!causes.length) causes.push(`<button type="button" ${opens('since')}>${d.day == null ? 'The recordings are not read yet' : `${d.day.toLocaleString()} test flights in a day`}<small>${d.broke ? `${d.broke} broke` : ''}</small></button>`);
      if (d.watch.length) causes.push(`<button type="button" ${opens('need')}>${upper(plural(d.watch.length, 'thing'))} worth a look<small>nothing urgent</small></button>`);
      const box = root.querySelector('.causes'), html = causes.join('');
      if (box.dataset.was !== html) { box.innerHTML = html; box.dataset.was = html; }

      put('fly', d.fly.length);
      put('flysay', `in the air.<small>${d.waiting.length} more are waiting. ${d.hour ?? 'An unknown number'} landed in the last hour. Each line is one flight, and the edge is when it should be done: red on the original server, yellow on ours.</small>`);
      const marks = root.querySelector('.marks');
      keyed(marks, [...d.fly].sort((a, b) => a.key.localeCompare(b.key)), () => node('<i></i>'), (e, j, i) => {
        e.style.top = (i + .7) / (d.fly.length + .4) * 100 + '%'; e.style.transform = `translateX(${Math.max(1, j.part * 98) - 100}%)`; e.classList.toggle('ours', !j.original);
      });
      put('who', `${upper(word(d.working))} ${d.working === 1 ? 'is' : 'are'} at work.<small>The bigger the name, the more it did in the last half hour. Outlined ones rest.</small>`);
      const most = Math.max(1, ...d.sessions.map(s => s.recent));
      keyed(root.querySelector('.crowd'), [...d.sessions].sort((a, b) => b.recent - a.recent), s => node(`<span ${opens(s.key)}>${esc(s.name)}</span>`), (e, s) => {
        e.className = s.state; e.style.setProperty('--z', `calc(${(1.2 + 11.5 * s.recent / most).toFixed(1)}cqw + 13px)`);
      });
      const w = d.battle; root.querySelector('.s-war').hidden = !w || w.hits == null;
      if (w) { put('hits', w.hits ?? ''); put('war', `hits in ${w.live ? 'the battle that is on' : 'the last battle'}.<small>${esc(w.findings.slice(0, 3).join(' ') || `${plural(w.ships || 0, 'ship')} in it, ${w.lost} lost.`)}</small>`); }
      put('far', d.checks == null ? 'Progress is not read yet.' : `${d.closed} of ${d.checks} checks closed.<small>Each block is a stage of the plan, as wide as it has checks and as full as they are done.</small>`);
      keyed(root.querySelector('.bars'), d.milestones.map(m => ({...m, key: m.id})), () => node('<div><span></span><b></b><i></i></div>'), (e, m) => {
        e.style.setProperty('--n', m.checks); e.style.setProperty('--h', 100 * m.closed / m.checks + '%');
        e.children[1].innerHTML = `${m.closed}<small> of ${m.checks}</small>`; e.children[0].textContent = m.title;
      });
    },
  });
})();
