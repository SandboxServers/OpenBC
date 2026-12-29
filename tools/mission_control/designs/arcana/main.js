/* Arcana: the state of things as a spread of cards. Lit web components. */
import {LitElement, html, svg, nothing} from 'lit';
import {art} from './art.js';

const go = key => ({key});
/* What each card is, how it lies, and what it says. "ill" turns it on its head,
   but for the two that mean it standing up. */
const DECK = [
  {id: 'tower', upright: true, n: 'XVI', name: 'The Tower', of: 'What is broken', ground: '#5c1418', lit: '#ffb648', sheet: 'need', ill: d => d.broken.length,
    says: d => { const slow = d.broken.filter(a => a.key.startsWith('stuck:')), rest = d.broken.filter(a => !slow.includes(a)); return !d.broken.length ? 'It stands. Nothing is broken.' : [rest.length ? rest.map(a => a.title).slice(0, 3).join('. ') + '.' : '', slow.length ? `${upper(word(slow.length))} flight${slow.length > 1 ? 's' : ''} should have come home long ago.` : ''].filter(Boolean).join(' '); }, data: d => ({broken: d.broken.length})},
  {id: 'herald', upright: true, n: 'II', name: 'The High Priestess', of: 'What waits for you', ground: '#2a2358', lit: '#ffd76a', sheet: 'need', ill: d => d.you.length,
    says: d => d.you.length ? `She holds ${d.you.length === 1 ? 'a question' : word(d.you.length) + ' questions'} only you can answer: ${d.you[0].title}` : 'She asks nothing of you.', data: d => ({you: d.you.length})},
  {id: 'chariot', n: 'VII', name: 'The Chariot', of: 'What is in the air', ground: '#113c46', lit: '#ff9c5e', sheet: 'air', ill: d => d.fly.some(f => f.over),
    says: d => d.fly.length ? `${upper(plural(d.fly.length, 'flight'))} on the way, ${word(d.waiting.length)} more in line. ${d.hour ?? 'Nobody knows how many'} came home in the last hour.` : 'The wheel is still. Nothing flies.', data: d => ({fly: d.fly})},
  {id: 'magician', n: 'I', name: 'The Magician', of: 'Who is at work', ground: '#6a2a0f', lit: '#ffe08a', sheet: 'sess', ill: d => !d.working,
    says: d => { const b = [...d.sessions].filter(s => s.state === 'working').sort((a, z) => z.recent - a.recent)[0]; return b ? `${upper(word(d.working))} hands are raised. The strongest is ${b.name}${b.says ? `: “${b.says.length > 130 ? b.says.slice(0, 130).replace(/\s\S*$/, '') + ' …' : b.says}”` : '.'}` : 'No hand is raised.'; }, data: d => ({at: d.sessions.filter(s => s.state === 'working')})},
  {id: 'world', n: 'XXI', name: 'The World', of: 'How far to parity', ground: '#17402c', lit: '#ffdf7e', sheet: 'prog', ill: () => false,
    says: d => { if (d.checks == null) return 'The wreath is not read yet.'; const m = d.milestones.filter(x => x.closed < x.checks)[0]; return `${d.closed} of ${d.checks} leaves are gold.${m ? ` Next to be finished: ${m.title}, ${m.closed} of ${m.checks}.` : ' It is complete.'}`; }, data: d => ({milestones: d.milestones, checks: d.checks})},
  {id: 'wheel', n: 'X', name: 'Wheel of Fortune', of: 'The last day', ground: '#40204e', lit: '#ff7d67', sheet: 'cap', ill: d => d.broke * 10 > d.day,
    says: d => d.day == null ? 'The day is not read yet.' : `${d.day.toLocaleString()} flights came home in a day${d.broke ? `, and ${d.broke} were lost` : ', and none was lost'}. The latest hour stands at the top.`, data: d => ({hours: d.hours})},
  {id: 'star', n: 'XVII', name: 'The Star', of: 'The machines', ground: '#0f2f5e', lit: '#fff0a8', sheet: 'cap', ill: d => d.machines.some(m => m.lost),
    says: d => { const lost = d.machines.filter(m => m.lost), on = d.machines.filter(m => m.flying); return lost.length ? `No light from ${lost.map(m => m.name).join(' and ')}.` : `${upper(word(d.machines.length))} rays, ${word(on.length)} of them alight. ${d.machines.reduce((n, m) => n + m.flying, 0)} seats are taken.`; }, data: d => ({machines: d.machines})},
  {id: 'strength', n: 'VIII', name: 'Strength', of: 'The last battle', ground: '#5a3a0c', lit: '#ff8f5a', sheet: 'battle', ill: () => false,
    says: d => { const b = d.battle; return !b ? 'No battle is on record.' : b.findings.length ? b.findings.slice(0, 2).join(' ') : `${b.live ? 'A battle is on' : 'The last battle'}: ${b.hits == null ? 'the original tells no hits' : plural(b.hits, 'hit')}.`; }, data: d => ({battle: d.battle})},
  {id: 'lovers', n: 'VI', name: 'The Lovers', of: 'What joins, what clashes', ground: '#6b1c3f', lit: '#ffc2a1', sheet: 'code', ill: d => d.watch.some(a => a.key.startsWith('clash:')),
    says: d => { const c = d.watch.filter(a => a.key.startsWith('clash:')); return c.length ? `They are tangled: ${c[0].title}.` : d.merged.length ? `Lately joined to main: ${d.merged[0].title}.` : 'Nothing has joined yet.'; }, data: d => ({clash: d.watch.some(a => a.key.startsWith('clash:')), merged: d.merged.length})},
  {id: 'hermit', n: 'IX', name: 'The Hermit', of: 'Who rests', ground: '#2d3340', lit: '#ffd46b', sheet: 'sess', ill: d => d.sessions.some(s => s.state === 'stuck'),
    says: d => { const r = d.sessions.filter(s => s.state !== 'working'), k = r.filter(s => s.state === 'stuck'); return k.length ? `${k.map(s => s.name).join(' and ')} went silent in the middle of the work.` : r.length ? `At rest: ${r.map(s => s.name).join(', ')}.` : 'Nobody rests.'; }, data: d => ({idle: d.sessions.filter(s => s.state !== 'working').length})},
];

class Card extends LitElement {
  static properties = {card: {attribute: false}, d: {attribute: false}, big: {type: Boolean}, delay: {type: Number}};
  createRenderRoot() { return this; }
  render() {
    const {card: c, d} = this; if (!c || !d) return nothing;
    const ill = !!c.ill(d);
    return html`<div class="flip" style=${`--ground:${c.ground};--lit:${c.lit};animation-delay:${this.delay || 0}ms`}>
      <div class="face"><svg viewBox="0 0 200 300" aria-hidden="true" class=${ill && !c.upright ? 'ill' : ''}><defs><clipPath id=${'cl' + c.id}><rect width="200" height="300" rx="2"/></clipPath></defs><g clip-path=${`url(#cl${c.id})`}>${art[c.id](c.data(d))}</g></svg><b class="num1">${c.n}</b><b class="title">${c.name}</b></div>
      <div class="back"><svg viewBox="0 0 100 160" preserveAspectRatio="xMidYMid slice" aria-hidden="true"><defs><pattern id="weave" width="20" height="20" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M10,0V20M0,10H20" stroke="currentColor" stroke-width=".7"/><circle cx="10" cy="10" r="3.200" fill="none" stroke="currentColor" stroke-width=".7"/></pattern></defs><rect width="100" height="160" fill="url(#weave)"/><circle cx="50" cy="80" r="24" fill="#2a1030" stroke="currentColor"/><path d="M32,80Q50,62 68,80Q50,98 32,80Z" fill="none" stroke="currentColor"/><circle cx="50" cy="80" r="6" fill="currentColor"/></svg></div></div>`;
  }
}
class Spread extends LitElement {
  static properties = {d: {attribute: false}, picked: {state: true}, turn: {state: true}};
  createRenderRoot() { return this; }
  constructor() { super(); this.picked = null; this.was = ''; this.turn = 0; }
  // The card of the hour is the one that wants most: a question, then trouble, then what flies.
  hour(d) { return DECK.find(c => c.id === 'herald' && c.ill(d)) || DECK.find(c => c.id === 'tower' && c.ill(d)) || DECK.find(c => c.ill(d)) || DECK.find(c => c.id === (d.fly.length ? 'chariot' : 'world')); }
  render() {
    const d = this.d; if (!d) return nothing;
    const now = this.hour(d), c = DECK.find(x => x.id === this.picked) || now, ill = !!c.ill(d);
    const three = [...d.sessions].filter(s => s.state === 'working').sort((a, b) => b.recent - a.recent);
    return html`<div class="table">
      <section class="drawn" style=${`--ground:${c.ground};--lit:${c.lit}`}>
        <arcana-card .card=${c} .d=${d} big key=${c.id}></arcana-card>
        <div class="reading" aria-live="polite"><p class="of">${this.picked && this.picked !== now.id ? 'You turned' : 'The card of the hour'}</p><h2>${c.name}${ill && !c.upright ? html`<i>, reversed</i>` : ''}</h2><p class="kind">${c.of}</p><p class="says">${c.says(d)}</p>
          <div class="acts"><button type="button" data-open=${c.sheet} data-f=${'look' + c.id}>Look closer</button>${this.picked && this.picked !== now.id ? html`<button type="button" data-f="back" @click=${() => { this.picked = null; }}>Back to the card of the hour</button>` : ''}</div></div>
      </section>
      <div class="spread">${DECK.map((x, i) => html`<button type="button" class=${'seat ' + (x === c ? 'up ' : '') + (x.ill(d) ? 'ill' : '')} data-f=${'card' + x.id} aria-pressed=${x === c} @click=${() => { this.picked = x.id; if (innerWidth < 800) scrollTo({top: 0, behavior: still() ? 'auto' : 'smooth'}); }}><arcana-card .card=${x} .d=${d} .delay=${still() ? 0 : 120 + i * 110}></arcana-card><span>${x.of}</span></button>`)}</div>
    </div>`;
  }
  // A card that is newly drawn turns over.
  updated() { const d = this.d; if (!d) return; const id = this.picked || this.hour(d).id; if (id !== this.was) { this.was = id; const f = this.querySelector('.drawn .flip'); if (f) { f.style.animation = 'none'; void f.offsetWidth; f.style.animation = ''; } } }
}
if (!customElements.get('arcana-card')) { customElements.define('arcana-card', Card); customElements.define('arcana-spread', Spread); }
let e = null;
Design.add('arcana', {mount(root) { e = document.createElement('arcana-spread'); root.append(e); }, update(d) { e.d = d; }, stop() { e?.remove(); e = null; }});
