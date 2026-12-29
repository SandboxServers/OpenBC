/* The pictures on the cards, drawn from the numbers. 200 by 300, one line colour (currentColor)
   and one light (var(--lit)). */
import {svg} from 'lit';
const P = Math.PI, C = Math.cos, S = Math.sin, r1 = x => Math.round(x * 100) / 100;
const pt = (cx, cy, r, a) => `${r1(cx + C(a) * r)},${r1(cy + S(a) * r)}`;
const star = (cx, cy, R, r, n = 5, t = -P / 2) => 'M' + Array.from({length: n * 2}, (_, i) => pt(cx, cy, i % 2 ? r : R, t + i * P / n)).join('L') + 'Z';
const many = (n, f) => Array.from({length: n}, (_, i) => f(i));
const line = (d, w = 1.4, o = 1) => svg`<path d=${d} fill="none" stroke="currentColor" stroke-width=${w} opacity=${o} stroke-linecap="round" stroke-linejoin="round"/>`;
const lit = (d, o = 1) => svg`<path d=${d} fill="var(--lit)" opacity=${o}/>`;
const ink = d => svg`<path d=${d} fill="var(--ground)" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round"/>`;
const rays = (cx, cy, a, b, n, w = 1) => line(many(n, i => `M${pt(cx, cy, a, i * 2 * P / n)}L${pt(cx, cy, i % 2 ? b * .86 : b, i * 2 * P / n)}`).join(''), w);
const hills = y => svg`${ink(`M0,${y + 14}Q50,${y - 12} 104,${y + 8}T200,${y}V300H0Z`)}${many(6, i => line(`M${-10 + i * 6},${y + 26 + i * 9}Q80,${y + 4 + i * 9} 210,${y + 22 + i * 8}`, .7, .55))}`;
const sky = (seed, n = 14, y = 150) => many(n, i => lit(star(14 + 172 * hash(i, seed), 16 + y * hash(i, seed + 1), 1.4 + 2.6 * hash(i, seed + 2), .7, 4), .45 + .5 * hash(i, seed + 3)));

export const art = {
  // The Tower stands, or is struck once for each thing that is broken.
  tower: ({broken}) => {
    const hit = broken > 0;
    const bolt = (x, k) => lit(`M${x},6L${x - 15 * k},52L${x - 3 * k},50L${x - 17 * k},94L${x + 15 * k},42L${x + 3 * k},45L${x + 13 * k},6Z`);
    return svg`${hit ? many(9, i => line(`M${8 + i * 23},${22 + 9 * S(i * 2)}q12,-13 24,0`, 1, .6)) : svg`${sky(41, 18, 110)}${lit('M150,30a19,19 0 1 0 14,33a15.500,15.500 0 1 1 -14,-33Z')}`}
      ${hills(232)}
      <g transform=${hit ? 'rotate(4 100 240)' : ''}>${ink('M70,246L75,108H125L130,246Z')}${many(9, r => line(`M${74.6 - r * .5},${124 + r * 14}H${125.400 + r * .5}` + many(4, k => `M${80 + k * 13 + r % 2 * 6},${124 + r * 14}v14`).join(''), .6, .55))}
      ${hit ? svg`<g transform="translate(30 -18) rotate(24 100 100)">${ink('M68,108H132V92H124V99H113V92H105V99H95V92H87V99H76V92H68Z')}</g>` : svg`${ink('M68,108H132V92H124V99H113V92H105V99H95V92H87V99H76V92H68Z')}${line('M100,92V62')}${lit('M100,62L124,69L100,77Z')}`}
      ${[[100, 132], [100, 168], [100, 204]].map(([x, y]) => hit ? lit(`M${x - 6},${y + 16}V${y + 4}a6,6 0 0 1 12,0V${y + 16}Z`) : svg`${line(`M${x - 6},${y + 16}V${y + 4}a6,6 0 0 1 12,0V${y + 16}Z`)}`)}</g>
      ${hit ? svg`${many(Math.min(4, broken), i => bolt([96, 40, 158, 126][i], [1, .62, .7, .5][i]))}${many(10, i => ink(`M${40 + 120 * hash(i, 5)},${120 + 110 * hash(i, 6)}l7,3l-2,7l-8,-2Z`))}` : ''}`;
  },
  // The Herald: a sealed letter for each question.
  herald: ({you}) => svg`${rays(100, 82, 34, 62, 32, 1)}<circle cx="100" cy="82" r="28" fill="var(--ground)" stroke="currentColor" stroke-width="1.4"/>
      ${line('M76,82Q100,58 124,82Q100,106 76,82Z', 1.6)}<circle cx="100" cy="82" r="8.500" fill=${you ? 'var(--lit)' : 'none'} stroke="currentColor" stroke-width="1.4"/><circle cx="100" cy="82" r="3" fill="currentColor"/>
      ${ink('M42,166Q34,157 25,166V262Q34,253 42,262Z')}${ink('M158,166Q166,157 175,166V262Q166,253 158,262Z')}${ink('M42,170H158V258H42Z')}${many(6, i => line(`M56,${184 + i * 10}H${i === 5 ? 104 : 144}`, .9, .6))}
      ${you ? svg`${many(Math.min(3, you), i => svg`${lit(star(100 + (i - (Math.min(3, you) - 1) / 2) * 42, 258, 17, 14, 12))}<circle cx=${100 + (i - (Math.min(3, you) - 1) / 2) * 42} cy="258" r="9" fill="none" stroke="var(--ground)" stroke-width="1.5"/>`)}` : line('M88,240l8,9l18,-21', 2.6)}${line('M60,134H140M72,144H128', 1)}`,
  // The Chariot: a wheel with one spoke a flight, filled as far as it has flown.
  chariot: ({fly}) => {
    const n = Math.max(8, fly.length), a = i => -P / 2 + i * 2 * P / n;
    return svg`${sky(61, 12, 70)}${many(2, s => { const m = s ? -1 : 1; return svg`<g transform=${`translate(100 158) scale(${m} 1)`}>${many(6, i => ink(`M58,${-10 + i * 7}Q${98 - i * 4},${-64 + i * 17} ${101 - i * 9},${-74 + i * 19}Q${84 - i * 5},${-24 + i * 12} 57,${2 + i * 6}Z`))}</g>`; })}
      <circle cx="100" cy="160" r="66" fill="var(--ground)" stroke="currentColor" stroke-width="2.4"/><circle cx="100" cy="160" r="58" fill="none" stroke="currentColor" stroke-width=".9"/>
      ${many(n, i => svg`${line(`M${pt(100, 160, 13, a(i))}L${pt(100, 160, 58, a(i))}`, 1, .4)}${fly[i] ? svg`<path d=${`M${pt(100, 160, 13, a(i))}L${pt(100, 160, 13 + 45 * fly[i].part, a(i))}`} stroke=${fly[i].original ? 'var(--lit)' : 'currentColor'} stroke-width=${Math.min(5, 90 / n)} stroke-linecap="round"/>` : ''}`)}
      <circle cx="100" cy="160" r="11" fill="var(--ground)" stroke="currentColor" stroke-width="2"/>${lit(star(100, 160, 7, 3, 6))}${hills(256)}`;
  },
  // The Magician: a wand, and a spark for each who works, larger the more it did.
  magician: ({at}) => {
    const most = Math.max(1, ...at.map(s => s.recent));
    return svg`${line('M66,40c0,-20 28,-20 34,0s34,20 34,0s-28,-20 -34,0s-34,20 -34,0Z', 2)}
      <g transform="rotate(28 100 170)"><path d="M96,120H104V262H96Z" fill="currentColor"/><path d="M96,120H104V136H96ZM96,246H104V262H96Z" fill="var(--lit)"/></g>
      ${at.map((s, i) => { const a = -P * .98 + i / Math.max(1, at.length - 1) * P * .96 + .15, d = 62 + 24 * hash(s.name, 4), z = 4 + 13 * Math.sqrt(s.recent / most); return lit(star(124 + C(a) * d * .92 - 14, 138 + S(a) * d * .9, z, z * .24, 4)); })}
      ${rays(124, 125, 7, 17, 12, 1.2)}${ink('M22,262H178V272H22Z')}${ink('M34,262l4,-26h16l4,26Z')}${ink('M146,262a11,11 0 1 1 22,0Z')}${line('M36,246H56M150,254H164', .9)}`;
  },
  // The Hermit: a lantern on the hill, a small lamp for each who rests.
  hermit: ({idle}) => svg`${sky(83, 22, 120)}${ink('M0,300L64,150L98,206L124,176L200,300Z')}${many(7, i => line(`M${64 - i * 3},${158 + i * 17}l${13 + i * 2},${22 + i * 2}`, .8, .55))}
      <g transform="translate(116 74)">${rays(0, 28, 34, 58, 28, .9)}${line('M-9,-2a9,9 0 0 1 18,0', 1.6)}${ink('M-15,8L-10,-2H10L15,8Z')}${ink('M-13,8H13L10,50H-10Z')}${lit(star(0, 29, 14, 5, 6))}${ink('M-14,50H14V56H-14Z')}</g>
      ${many(Math.min(9, idle), i => svg`${lit(`M${24 + i * 19},${270 - 10 * hash(i, 7)}q5,-9 0,-15q-5,6 0,15Z`)}<circle cx=${24 + i * 19} cy=${264 - 10 * hash(i, 7)} r="9" fill="var(--lit)" opacity=".2"/>`)}`,
  // The Wheel: a day, one spoke an hour, as long as flights came home in it.
  wheel: ({hours}) => {
    const most = Math.max(1, ...hours.map(h => h[0] + h[1])), a = i => -P / 2 + (i + 1) * 2 * P / 24, seg = (i, r0, r) => { const w = .105; return `M${pt(100, 146, r0, a(i) - w)}L${pt(100, 146, r, a(i) - w)}A${r1(r)},${r1(r)} 0 0 1 ${pt(100, 146, r, a(i) + w)}L${pt(100, 146, r0, a(i) + w)}A${r0},${r0} 0 0 0 ${pt(100, 146, r0, a(i) - w)}Z`; };
    return svg`<circle cx="100" cy="146" r="86" fill="none" stroke="currentColor" stroke-width="2.2"/><circle cx="100" cy="146" r="80" fill="none" stroke="currentColor" stroke-width=".8"/>
      ${hours.map((h, i) => svg`<path d=${seg(i, 24, 26 + 50 * h[0] / most)} fill="currentColor" opacity=${i === 23 ? 1 : .72}/>${h[1] ? svg`<path d=${seg(i, 27 + 50 * h[0] / most, 28.500 + 50 * (h[0] + h[1]) / most)} fill="var(--lit)"/>` : ''}`)}
      ${many(24, i => line(`M${pt(100, 146, 80, a(i))}L${pt(100, 146, 86, a(i))}`, 1))}<circle cx="100" cy="146" r="19" fill="var(--ground)" stroke="currentColor" stroke-width="1.5"/>${lit(star(100, 146, 13, 4.500, 8))}
      ${[[18, 32], [182, 32], [18, 262], [182, 262]].map(([x, y]) => svg`${rays(x, y, 7, 13, 12, .9)}<circle cx=${x} cy=${y} r="4.500" fill="var(--lit)"/>`)}`;
  },
  // Strength: two ships' blades crossed, sparks for the hits, one for every twenty.
  strength: ({battle}) => svg`${rays(100, 128, 26, 74, 40, .9)}${[1, -1].map(s => svg`<g transform=${`translate(100 128) scale(${s} 1) rotate(38)`}><path d="M-5,70V-92L0,-108L5,-92V70Z" fill="var(--ground)" stroke="currentColor" stroke-width="1.4"/>${line('M0,66V-96', .8)}${ink('M-24,70H24V78H-24Z')}${ink('M-5,78H5V108H-5Z')}<circle cx="0" cy="114" r="6.500" fill="var(--lit)"/></g>`)}
    ${lit(star(100, 128, 21, 7, 8))}${many(Math.min(60, Math.round((battle?.hits || 0) / 20)), i => lit(star(100 + (28 + 66 * hash(i, 71)) * C(i * 2.4), 118 + (24 + 72 * hash(i, 72)) * S(i * 2.4), 3.400, 1.200, 4)))}${many(Math.min(8, battle?.lost || 0), i => line(`M${100 - 6 + (i - (battle.lost - 1) / 2) * 20},258l12,12m0,-12l-12,12`, 2.6))}`,
  // The Star: a ray a machine, its lights the seats in use.
  star: ({machines}) => {
    const n = Math.max(5, machines.length), a = i => -P / 2 + i * 2 * P / n;
    return svg`${sky(17, 16, 210)}<path d=${star(100, 128, 78, 24, n)} fill="var(--ground)" stroke="currentColor" stroke-width="1.6" stroke-linejoin="round"/>${many(n, i => line(`M100,128L${pt(100, 128, 78, a(i))}`, .7, .5))}
      ${machines.map((m, i) => svg`${many(Math.min(12, m.seats), k => svg`<circle cx=${r1(100 + C(a(i)) * (18 + k * 4.700))} cy=${r1(128 + S(a(i)) * (18 + k * 4.700))} r="1.900" fill=${m.lost ? 'none' : k < m.flying ? 'var(--lit)' : 'var(--ground)'} stroke="currentColor" stroke-width=".6"/>`)}${m.lost ? line(`M${pt(100, 128, 84, a(i) - .05)}L${pt(100, 128, 92, a(i) + .05)}M${pt(100, 128, 92, a(i) - .05)}L${pt(100, 128, 84, a(i) + .05)}`, 2) : ''}`)}
      ${many(6, i => line(`M${10 + i * 5},${240 + i * 9}q22,-9 45,0t45,0t45,0t${40 - i * 10},0`, 1, .8 - i * .08))}`;
  },
  // The Lovers: two serpents, parted or tangled.
  lovers: ({clash, merged}) => {
    const w = (s, d) => { let p = ''; for (let i = 0; i <= 60; i++) { const y = 56 + i * 3.500, x = 100 + s * S(i / 60 * P * (clash ? 5 : 3)) * (30 - i * .2); p += (i ? 'L' : 'M') + r1(x) + ',' + r1(y); } return svg`<path d=${p} fill="none" stroke="currentColor" stroke-width="11" stroke-linecap="round"/><path d=${p} fill="none" stroke=${d ? 'var(--lit)' : 'var(--ground)'} stroke-width="7.500" stroke-linecap="round" stroke-dasharray="7 4"/>`; };
    return svg`${line('M100,30V280', 2.4)}${rays(100, 34, 11, 25, 16)}<circle cx="100" cy="34" r="9" fill="var(--lit)"/>${w(1, 0)}${w(-1, 1)}${[1, -1].map(s => svg`<g transform=${`translate(100 56) scale(${s} 1)`}>${ink('M-6,4Q4,-12 21,-6Q26,-1 19,4Q6,10 -6,4Z')}<circle cx="13" cy="-2" r="1.700" fill="currentColor"/>${line('M24,-2l8,-3M24,-2l8,2', 1)}</g>`)}
      ${many(Math.min(8, merged), i => lit(star(i % 2 ? 166 + 8 * (i % 3) : 34 - 8 * (i % 3), 84 + i * 24, 5, 2, 5)))}`;
  },
  // The World: a wreath with a leaf for every check, stage by stage, bright when it is closed.
  world: ({milestones, checks}) => {
    const all = milestones.flatMap((m, k) => many(m.checks, i => ({on: i < m.closed, first: i === 0}))), rows = 4, n = Math.ceil(all.length / rows) || 1;
    return svg`${all.map((l, i) => { const c = Math.floor(i / rows), r = 62 + (i % rows) * 7.500, a = -P / 2 + c / n * 2 * P + (i % 2 ? .02 : -.02), x = 100 + C(a) * r, y = 146 + S(a) * r * 1.27; return svg`<ellipse cx=${r1(x)} cy=${r1(y)} rx="4" ry="1.700" transform=${`rotate(${r1(a * 57.3 + 62)} ${r1(x)} ${r1(y)})`} fill=${l.on ? 'var(--lit)' : 'none'} stroke="currentColor" stroke-width=${l.on ? 0 : .5} opacity=${l.on ? 1 : .6}/>`; })}
      <circle cx="100" cy="146" r="35" fill="var(--ground)" stroke="currentColor" stroke-width="1.6"/>${[12, 24].map(q => svg`<ellipse cx="100" cy="146" rx=${q} ry="35" fill="none" stroke="currentColor" stroke-width=".8"/>`)}${line('M65,146H135M69,130H131M69,162H131', .8)}`;
  },
};
