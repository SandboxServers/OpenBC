<script>
  import {hall} from './hall.svelte.js';
  import {flaps} from './flaps.js';
  const PER = 11;
  let wide = $state(innerWidth > 760), tick = $state(0);
  $effect(() => {
    const size = () => { wide = innerWidth > 760; };
    addEventListener('resize', size);
    const t = setInterval(() => { if (!document.hidden) tick++; }, 14000);
    return () => { removeEventListener('resize', size); clearInterval(t); };
  });
  const d = $derived(hall.d);
  // By the time they are due, the overdue on top.
  const flights = $derived(d ? [...d.fly].sort((a, b) => b.over - a.over || a.began + a.typical - b.began - b.typical) : []);
  const pages = $derived(Math.max(1, Math.ceil(flights.length / PER)));
  const page = $derived(tick % pages);
  const rows = $derived(Array.from({length: PER}, (_, i) => flights[page * PER + i] || null));
  const landed = $derived(d ? d.recent.slice(0, wide ? d.sessions.length : 9) : []);
  const time = t => new Date(t * 1000).toLocaleTimeString('en-GB', {hour: '2-digit', minute: '2-digit'});
  function remark(j) {
    const left = j.typical - j.elapsed;
    if (j.over) return ['OVERDUE ' + dur(-left), 'bad'];
    if (left < -20) return ['LATE ' + dur(-left), 'warn'];
    if (left < 25) return ['LANDING', 'go'];
    return ['DUE IN ' + dur(left), ''];
  }
  const STATE = {working: ['ON DUTY', ''], stuck: ['NO ANSWER', 'bad'], waiting: ['CALLS YOU', 'warn'], idle: ['RESTING', 'off'], ended: ['OFF DUTY', 'off']};
  const go = key => ({'data-open': key, 'data-f': 'o:' + key, tabindex: 0, role: 'button'});
  const slow = $derived(d ? d.broken.filter(a => a.key.startsWith('stuck:')) : []);
  const signs = $derived(!d ? [] : [
    ...d.you.map(a => ({key: a.sheet, mark: '◆', text: a.title, kind: 'you'})),
    ...(slow.length > 1 ? [{key: 'need', mark: '▲', text: `${slow.length} flights overdue`, kind: 'bad'}] : []),
    ...d.broken.filter(a => slow.length < 2 || !slow.includes(a)).map(a => ({key: a.sheet, mark: '▲', text: a.title, kind: 'bad'})),
    ...(d.watch.length ? [{key: 'need', mark: 'i', text: plural(d.watch.length, 'thing') + ' worth a look', kind: 'info'}] : []),
  ].slice(0, 5));
</script>

{#if d}
<div class="signs">
  <div class="sign head"><svg viewBox="0 0 64 64" aria-hidden="true"><path d="M6 50h52v5H6zM8 34l6-2 8 5 12-5L18 15l7-3 22 15 9-4c4-1.500 8 0 9 2s-2 5-6 7L24 46z"/></svg><b>Departures</b></div>
  {#each signs as s (s.key + s.text)}
    <button type="button" class="sign {s.kind}" {...go(s.key)}><i>{s.mark}</i><span>{s.text}</span></button>
  {:else}<div class="sign info"><i>✓</i><span>Nothing needs you</span></div>{/each}
</div>

<section class="board" aria-label="Flights in the air">
  <div class="top"><h2>In the air</h2><span class="much">{d.fly.length} flying · {d.waiting.length} waiting{pages > 1 ? ` · part ${page + 1} of ${pages}` : ''}</span>
    <span class="clock" use:flaps={{text: time(d.now), n: 5}}></span></div>
  <div class="line titles"><span>Left</span><span>Flight</span>{#if wide}<span>Server</span><span>Sent by</span><span>Gate</span>{/if}<span>Remarks</span></div>
  {#each rows as j, i (i)}
    {@const r = j ? remark(j) : ['', '']}
    <div class="line {r[1]}" class:none={!j} {...(j ? go('fl:' + j.key) : {})}>
      <span class="f" use:flaps={{text: j ? time(j.began) : '', n: 5}}></span>
      <span class="f" use:flaps={{text: j ? j.scene : '', n: wide ? 15 : 12}}></span>
      {#if wide}
        <span class="f dimmer" use:flaps={{text: j ? (j.original ? 'original' : 'ours') : '', n: 8}}></span>
        <span class="f dimmer" use:flaps={{text: j ? j.who : '', n: 16}}></span>
        <span class="f" use:flaps={{text: j ? j.machine : '', n: 6}}></span>
      {/if}
      <span class="f re" use:flaps={{text: r[0], n: wide ? 15 : 13}}></span>
    </div>
  {/each}
</section>

<div class="pair">
  <section class="board small" aria-label="Flights that landed">
    <div class="top"><h2>Arrivals</h2><span class="much">{d.hour ?? '–'} in the last hour · {d.day?.toLocaleString() ?? '–'} in a day{d.broke ? `, ${d.broke} lost` : ''}</span></div>
    {#each landed as j, i (i)}
      <div class="line {j.bad ? 'bad' : 'go'}" {...go('air')}><span class="f" use:flaps={{text: time(j.end), n: 5}}></span><span class="f" use:flaps={{text: j.scene, n: wide ? 15 : 12}}></span>
        {#if wide}<span class="f dimmer" use:flaps={{text: j.original ? 'original' : 'ours', n: 8}}></span>{/if}<span class="f re" use:flaps={{text: j.bad ? 'lost' : 'landed', n: 6}}></span></div>
    {/each}
  </section>
  <section class="board small" aria-label="The sessions">
    <div class="top"><h2>Crew</h2><span class="much">{d.working} of {d.sessions.length} on duty</span></div>
    {#each d.sessions as s (s.key)}
      <div class="line {STATE[s.state]?.[1]}" {...go(s.key)}><span class="f" use:flaps={{text: s.name, n: wide ? 21 : 19}}></span>{#if s.flying && wide}<span class="f" use:flaps={{text: s.flying + ' up', n: 5}}></span>{:else if wide}<span class="f" use:flaps={{text: '', n: 5}}></span>{/if}<span class="f re" use:flaps={{text: STATE[s.state]?.[0] ?? s.state, n: 9}}></span></div>
    {/each}
  </section>
</div>

<div class="gates">
  {#each d.machines as m (m.key)}
    <button type="button" class="gate" class:lost={m.lost} {...go(m.key)}><b>{m.name}</b><span class="seats">{#each Array(Math.max(m.seats, m.flying)) as _, i}<i class:on={i < m.flying}></i>{/each}</span><small>{m.lost ? 'closed: not heard from' : m.paused ? 'paused' : m.flying ? `${m.flying} of ${m.seats} taken` : m.seats ? 'free' : 'no seats'}</small></button>
  {/each}
  {#if d.battle && d.battle.hits != null}<button type="button" class="gate far" {...go('battle')}><b>{d.battle.hits}</b><small>hits in {d.battle.live ? 'the battle that is on' : 'the last battle'}, {d.battle.lost || 'no'} ship{d.battle.lost === 1 ? '' : 's'} lost</small></button>{/if}
  <button type="button" class="gate far" {...go('prog')}><b>{d.closed ?? '–'}<em>/{d.checks ?? '–'}</em></b><span class="track"><i style="width:{d.checks ? 100 * d.closed / d.checks : 0}%"></i></span><small>checks closed toward parity</small></button>
</div>
{/if}
