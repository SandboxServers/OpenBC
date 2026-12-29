/* Studio: the last twelve hours as an arrangement. Each session is a track, its work the clips
   on it, each machine a fader, each flight a pad. Solid, in TypeScript. */
import {render} from 'solid-js/web';
import {createSignal, createMemo, For, Show, onMount, onCleanup, type JSX} from 'solid-js';
import {createStore, reconcile} from 'solid-js/store';

interface Session { key: string; name: string; state: string; long: boolean; says: string; last: number; activity: number[]; recent: number; flying: number; waits: {on?: string; what?: string}[]; }
interface Flight { key: string; scene: string; original: boolean; who: string; machine: string; part: number; over: boolean; elapsed: number; typical: number; }
interface Machine { key: string; name: string; seats: number; flying: number; lost: boolean; paused: boolean; }
interface Alarm { key: string; kind: string; title: string; detail: string; sheet: string; since: number; }
interface Digest { now: number; sessions: Session[]; fly: Flight[]; waiting: {key: string}[]; machines: Machine[]; alarms: Alarm[]; you: Alarm[]; broken: Alarm[]; hours: [number, number][]; hour: number | null; day: number | null; broke: number | null; closed: number | null; checks: number | null; working: number; battle: {hits: number | null; live: boolean} | null; milestones: {id: string; title: string; checks: number; closed: number}[]; }
declare const Design: {add(id: string, scene: object): void};
declare function dur(s: number): string; declare function gist(d: Digest): string; declare function hash(s: string, n?: number): number; declare const me: {signed_in: boolean};

const HUES = ['#ff9a3d', '#f2d13c', '#a8d84a', '#4fc98a', '#46c7c7', '#58a7f5', '#8f8cf4', '#c77ee8', '#f07fb4', '#f2725f', '#c9b28a', '#8fd0a5', '#e8b04f', '#7fb8d8', '#d88f6a'];
const STEP = 300, SPAN = 144;      // a value every five minutes, twelve hours of them
const [store, set] = createStore<{d: Digest | null}>({d: null});
const [picked, pick] = createSignal<string | null>(null);
const open = (key: string) => ({'data-open': key, 'data-f': 'o:' + key});

// The stretches a session worked without a break of more than ten minutes.
function clips(a: number[]) {
  const out: {from: number; to: number}[] = []; let from = -1, idle = 0;
  a.forEach((v, i) => { if (v) { if (from < 0) from = i; idle = 0; } else if (from >= 0 && ++idle > 2) { out.push({from, to: i - idle + 1}); from = -1; } });
  if (from >= 0) out.push({from, to: a.length - idle}); return out;
}
function Clip(p: {s: Session; from: number; to: number; most: number; hue: string}) {
  const n = () => p.to - p.from;
  const shape = createMemo(() => { const v = p.s.activity.slice(p.from, p.to); return v.map((x, i) => { const h = x ? 2 + 17 * Math.sqrt(x / p.most) : .6; return `M${i + .5},${20 - h}V${20 + h}`; }).join(''); });
  return <div class="clip" style={{left: `${100 * p.from / SPAN}%`, width: `${100 * n() / SPAN}%`, '--hue': p.hue}}>
    <Show when={n() > 13}><b>{dur(n() * STEP)}</b></Show>
    <svg viewBox={`0 0 ${n()} 40`} preserveAspectRatio="none" aria-hidden="true"><path d={shape()} stroke="currentColor" stroke-width=".72"/></svg></div>;
}
const WORD: Record<string, string> = {working: 'PLAY', stuck: 'NO SIGNAL', waiting: 'CUE', idle: 'PAUSE', ended: 'STOP'};
function Track(p: {s: Session; i: number; most: number; loud: number}) {
  const hue = () => HUES[p.i % HUES.length];
  return <div class={`track ${p.s.state}`} classList={{picked: picked() === p.s.key}}>
    <button type="button" class="head" data-f={'tr' + p.s.key} aria-pressed={picked() === p.s.key} onClick={() => pick(p.s.key)} style={{'--hue': hue()}}>
      <i class="chip">{p.i + 1}</i><b>{p.s.name}</b><span class="state">{WORD[p.s.state] ?? p.s.state}</span>
      <span class="meter" role="img" aria-label={`did ${p.s.recent} steps in half an hour`}><i style={{width: `${100 * Math.sqrt(p.s.recent / p.loud)}%`}}/></span></button>
    <div class="lane" onClick={() => pick(p.s.key)}><For each={clips(p.s.activity)}>{c => <Clip s={p.s} from={c.from} to={c.to} most={p.most} hue={hue()}/>}</For></div>
  </div>;
}
function Clock() {
  const [t, tick] = createSignal(new Date()); const id = setInterval(() => tick(new Date()), 1000); onCleanup(() => clearInterval(id));
  return <b class="time">{t().toLocaleTimeString('en-GB')}</b>;
}
function App(): JSX.Element {
  const d = () => store.d as Digest;
  const loud = createMemo(() => Math.max(1, ...d().sessions.map(s => s.recent)));
  const now = () => d().sessions.find(s => s.key === picked()) ?? [...d().sessions].sort((a, b) => b.recent - a.recent)[0];
  const marks = createMemo(() => { const out = [], end = d().now, first = Math.ceil((end - SPAN * STEP) / 3600) * 3600; for (let t = first; t < end; t += 3600) out.push({at: 100 - 100 * (end - t) / (SPAN * STEP), label: new Date(t * 1000).toLocaleTimeString('en-GB', {hour: '2-digit', minute: '2-digit'})}); return out; });
  // Flights that came home, on the same time line as the tracks: the last twelve hours of them.
  const home = () => d().hours.slice(-12), peak = () => Math.max(1, ...home().map(h => h[0] + h[1]));
  const slow = () => d().broken.filter(a => a.key.startsWith('stuck:')), clipping = () => [...d().you, ...(slow().length > 1 ? [{key: 'slow', sheet: 'need', kind: 'broken', title: `${slow().length} flights run far too long`, detail: '', since: 0}] : slow()), ...d().broken.filter(a => !slow().includes(a))];
  const pads = () => [...d().fly].sort((a, b) => a.key.localeCompare(b.key)), rest = () => Math.max(0, 32 - pads().length);
  const hueOf = (who: string) => { const i = d().sessions.findIndex(s => s.name === who); return i < 0 ? '#9aa0a6' : HUES[i % HUES.length]; };
  return <div class="daw">
    <div class="transport">
      <div class="lcd"><Clock/><span>{d().working} of {d().sessions.length} playing</span><span>{d().hour ?? '–'} flights home in the last hour</span></div>
      <div class="lights"><For each={clipping()} fallback={<span class="ok">Clean signal: nothing broken, nothing waits for you</span>}>{a => <button type="button" class={a.kind} {...open(a.sheet)}><i/>{a.title}</button>}</For></div>
      <Show when={d().battle?.hits != null}><button type="button" class="take" {...open('battle')}><b>{d().battle!.hits}</b><span>hits, {d().battle!.live ? 'on air' : 'last battle'}</span></button></Show>
      <button type="button" class="take" {...open('prog')}><b>{d().closed ?? '–'}</b><span>of {d().checks ?? '–'} takes kept</span></button>
    </div>
    <div class="arrange">
      <div class="ruler"><span class="corner">Last 12 hours</span><div class="lane"><For each={marks()}>{m => <i style={{left: m.at + '%'}}>{m.label}</i>}</For></div></div>
      <For each={d().sessions}>{(s, i) => <Track s={s} i={i()} most={Math.max(1, ...s.activity)} loud={loud()}/>}</For>
      <div class="track master"><button type="button" class="head" {...open('cap')}><i class="chip">M</i><b>Flights home</b><span class="state">per hour</span></button>
        <div class="lane"><For each={home()}>{h => <i class="hit"><u style={{height: 100 * h[1] / peak() + '%'}}/><s style={{height: 100 * h[0] / peak() + '%'}}/><em>{h[0] + h[1]}</em></i>}</For></div></div>
      <div class="grid" aria-hidden="true"><For each={marks()}>{m => <i style={{left: m.at + '%'}}/>}</For><u/></div>
    </div>
    <div class="deck">
      <section class="info" style={{'--hue': hueOf(now()?.name ?? '')}}><Show when={now()}>{s => <><h2>{s().name}</h2>
        <p class="says">{s().says || (me.signed_in ? 'It has written nothing yet.' : 'Sign in to read what it says.')}</p>
        <p class="more">{WORD[s().state]?.toLowerCase()} · last heard {dur(d().now - s().last)} ago{s().flying ? ` · ${s().flying} flying` : ''}</p>
        <Show when={s().waits.length}><p class="more">waits for {s().waits.map(w => w.what).filter(Boolean).join('; ')}</p></Show>
        <button type="button" {...open(s().key)}>everything about it</button></>}</Show></section>
      <section class="pads"><h2>{d().fly.length} flights <small>{d().waiting.length} waiting · colour: who sent it, grey the scheduler · notch: on our server</small></h2>
        <div class="matrix"><For each={pads()}>{f => <button type="button" class="pad" classList={{ours: !f.original, late: f.over}} style={{'--hue': hueOf(f.who), '--p': `${100 * f.part}%`}} {...open('fl:' + f.key)} title={`${f.scene}, ${f.who}`}><span>{f.scene}</span></button>}</For>
          <For each={Array.from({length: rest()})}>{() => <i class="pad off"/>}</For></div></section>
      <section class="mixer"><h2>Machines <small>seats in use</small></h2><div class="strips"><For each={d().machines}>{m => <button type="button" class="strip" classList={{lost: m.lost}} {...open(m.key)}>
        <span class="leds"><For each={Array.from({length: Math.max(1, m.seats, m.flying)}, (_, i) => i).reverse()}>{i => <i classList={{on: i < m.flying && !m.lost, hot: i >= m.seats}}/>}</For></span>
        <b>{m.lost ? 'lost' : `${m.flying}/${m.seats}`}</b><small>{m.name}</small></button>}</For></div></section>
    </div>
  </div>;
}
let off: (() => void) | null = null;
Design.add('studio', {
  mount(root: HTMLElement) { off = render(() => <Show when={store.d} keyed={false}><App/></Show>, root); },
  update(d: Digest) { set('d', reconcile({...d, away: null, causes: null, campaign: [], events: [], host: {}} as unknown as Digest, {key: 'key'})); },
  stop() { off?.(); off = null; set('d', null); },
});
