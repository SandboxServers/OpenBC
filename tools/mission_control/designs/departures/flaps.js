/* One clock turns every flap that is not where it should be, one leaf at a time, through the
   alphabet, as the real ones do. */
const LEAVES = ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.-/%';
const turning = new Set();
let timer = 0;
export const engine = {
  start() { timer = setInterval(turn, 38); },
  stop() { clearInterval(timer); turning.clear(); },
};
function turn() {
  for (const c of turning) {
    if (c.wait > 0) { c.wait--; continue; }
    if (!c.e.isConnected) { turning.delete(c); continue; }
    // Far away it skips leaves, so that no letter takes longer than about a second.
    const n = LEAVES.length, left = (c.to - c.at + n) % n;
    c.at = left > 14 ? (c.at + 3) % n : (c.at + 1) % n;
    c.e.textContent = LEAVES[c.at];
    if (c.at === c.to) { c.e.classList.remove('mv'); turning.delete(c); }
  }
}
export function flaps(box, {text, n}) {
  let cells = [];
  const make = n => {
    box.textContent = '';
    cells = Array.from({length: n}, () => { const e = document.createElement('i'); e.textContent = ' '; box.append(e); return {e, at: 0, to: 0, wait: 0}; });
  };
  const show = (text, n) => {
    if (cells.length !== n) make(n);
    const t = String(text).toUpperCase().padEnd(n).slice(0, n);
    box.setAttribute('aria-label', String(text));
    cells.forEach((c, i) => {
      const to = Math.max(0, LEAVES.indexOf(t[i]));
      if (to === c.to) return;
      c.to = to;
      if (still()) { c.at = to; c.e.textContent = LEAVES[to]; return; }
      c.wait = Math.random() * 5 | 0; c.e.classList.add('mv'); turning.add(c);
    });
  };
  show(text, n);
  return {update({text, n}) { show(text, n); }, destroy() { cells.forEach(c => turning.delete(c)); }};
}
