/* The Courier's press: hands the digest to the Elm program. */
(() => {
  let app = null, last = null;
  const fit = d => {
    const w = new Date(d.now * 1000);
    return {...d, signed: me.signed_in, war: !d.battle ? [] : d.battle.findings.length ? d.battle.findings : [upper(battleWord(d.battle)) + '.'], away: d.away || {}, waiting: d.waiting.map(() => 0), date: w.toLocaleDateString('en-GB', {weekday: 'long', day: 'numeric', month: 'long', year: 'numeric'}), time: w.toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'}),
      sessions: d.sessions.map(s => ({...s, waits: s.waits.map(x => ({on: x.on || '', what: x.what || ''}))})), alarms: d.alarms.map(a => ({...a, detail: a.detail || '', since: a.since || 0}))};
  };
  Design.add('courier', {
    mount(root) { const e = document.createElement('div'); root.append(e); app = courierPress.Elm.Courier.init({node: e}); },
    update(d) { app.ports.news.send(fit(d)); },
    stop() { app = null; },
  });
})();
