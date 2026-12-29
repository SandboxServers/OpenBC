/* Orrery: main is the sun, each session a world with an orbit of its own. Three.js. */
import * as T from 'three';
import {OrbitControls} from 'three/addons/controls/OrbitControls.js';
import {EffectComposer} from 'three/addons/postprocessing/EffectComposer.js';
import {RenderPass} from 'three/addons/postprocessing/RenderPass.js';
import {UnrealBloomPass} from 'three/addons/postprocessing/UnrealBloomPass.js';
import {OutputPass} from 'three/addons/postprocessing/OutputPass.js';

const NOISE = `
float h3(vec3 p){p=fract(p*.3183099+.1);p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float n3(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);
 return mix(mix(mix(h3(i),h3(i+vec3(1,0,0)),f.x),mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),f.x),f.y),mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),f.x),mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),f.x),f.y),f.z);}
float fbm(vec3 p){float a=.5,s=0.;for(int i=0;i<5;i++){s+=a*n3(p);p=p*2.03+7.1;a*=.5;}return s;}`;
const VERT = `varying vec3 P;varying vec3 N;varying vec3 W;void main(){P=position;N=normalize(mat3(modelMatrix)*normal);vec4 w=modelMatrix*vec4(position,1.);W=w.xyz;gl_Position=projectionMatrix*viewMatrix*w;}`;
// Three kinds of world: banded gas, land and sea, cracked ice. Lit by the sun at the centre.
const WORLD = `varying vec3 P;varying vec3 N;varying vec3 W;uniform vec3 a,b,c;uniform float kind,seed,awake,time;${NOISE}
void main(){vec3 p=normalize(P);vec3 col;float cloud=0.;
 if(kind<.5){float w=fbm(p*3.+seed);float y=p.y*7.+w*1.8+sin(p.y*19.+seed)*.35;col=mix(a,b,smoothstep(-.4,.6,sin(y)));col=mix(col,c,smoothstep(.62,.9,fbm(vec3(p.x*2.+time*.02,p.y*13.,p.z*2.)+seed)));}
 else if(kind<1.5){float h=fbm(p*2.6+seed);col=h<.5?mix(a*.55,a,h*2.):mix(b,c,smoothstep(.5,.72,h));cloud=smoothstep(.55,.75,fbm(p*3.4+vec3(time*.03,seed,0.)));col=mix(col,vec3(.93),cloud*.75);}
 else{float h=abs(fbm(p*4.+seed)-.5);col=mix(b,a,smoothstep(0.,.13,h));col=mix(col,c,smoothstep(.6,.8,fbm(p*9.+seed))*.5);}
 vec3 L=normalize(-W),V=normalize(cameraPosition-W);float d=dot(N,L);float lit=smoothstep(-.18,.75,d);float rim=pow(1.-max(dot(N,V),0.),3.);
 float fill=max(dot(N,V),0.);col=col*(.05+.2*fill+lit*1.3)+mix(a,c,.5)*rim*(.3+lit*1.1);col=mix(vec3(dot(col,vec3(.3,.6,.1)))*.62,col,awake);gl_FragColor=vec4(col,1.);}`;
const SUN = `varying vec3 P;varying vec3 N;varying vec3 W;uniform float time,mood;${NOISE}
void main(){vec3 p=normalize(P);float f=fbm(p*3.2+vec3(0,time*.05,0)+fbm(p*6.-time*.04));vec3 V=normalize(cameraPosition-W);float e=max(dot(N,V),0.);
 vec3 hot=mix(vec3(1.,.42,.08),vec3(1.,.9,.62),smoothstep(.3,.72,f));hot=mix(hot,mix(vec3(.75,.05,.02),vec3(1.,.42,.2),f),mood);gl_FragColor=vec4(hot*(.75+.9*pow(e,.6)),1.);}`;
// a, b, c of a world; picked by its name.
const LOOKS = [['#d9a066', '#7a3b2e', '#f3dcb4'], ['#1c5d8c', '#3f7d4a', '#cdbb8a'], ['#9fd6de', '#2b5a78', '#ffffff'], ['#c4553b', '#5a1f1f', '#f0a66b'], ['#5e7f9e', '#26384f', '#c9dbe8'], ['#b6a13e', '#4c5a2a', '#f1e7a8'],
  ['#178a86', '#0e4350', '#a6ece0'], ['#a86f8e', '#4a2647', '#f2cbd8'], ['#d8d2c4', '#7e7666', '#ffffff'], ['#3f8f5f', '#13412f', '#d0f0b0']];

let sky, strays, R, scene, cam, ctl, post, sun, worlds = new Map(), comets = new Map(), belt, stars, run, labels, box, pointer = null, data = null, sees = null, ring, loose = [], size = [0, 0];
const ball = new T.SphereGeometry(1, 48, 32), pebble = new T.IcosahedronGeometry(1, 0), small = new T.SphereGeometry(1, 16, 12);
const orbitOf = i => 7.5 + i * 2.15;

function start(root) {
  root.innerHTML = '<canvas aria-hidden="true"></canvas><div class="labels"></div><div class="say"></div><ul class="key" aria-label="How to read it"></ul>';
  labels = root.querySelector('.labels'); box = root;
  R = new T.WebGLRenderer({canvas: root.querySelector('canvas'), antialias: true, powerPreference: 'low-power'});
  R.setPixelRatio(Math.min(devicePixelRatio, 1.75)); R.toneMapping = T.ACESFilmicToneMapping;
  scene = new T.Scene(); scene.background = new T.Color('#05080c');
  cam = new T.PerspectiveCamera(38, 1, .1, 900);
  ctl = new OrbitControls(cam, R.domElement); Object.assign(ctl, {enableDamping: true, enablePan: false, minDistance: 14, maxDistance: 150, maxPolarAngle: 1.5, autoRotate: !still(), autoRotateSpeed: .22, enableZoom: matchMedia('(pointer: fine)').matches});
  R.domElement.style.touchAction = 'pan-y';
  sun = new T.Mesh(new T.SphereGeometry(3.4, 64, 48), new T.ShaderMaterial({vertexShader: VERT, fragmentShader: SUN, uniforms: {time: {value: 0}, mood: {value: 0}}}));
  scene.add(sun);
  // The sky: more stars along one band.
  const n = 5200, at = new Float32Array(n * 3), tint = new Float32Array(n * 3), c = new T.Color();
  for (let i = 0; i < n; i++) {
    const u = hash(i, 1) * 6.283, band = i % 3 ? (hash(i, 2) + hash(i, 3) + hash(i, 4) - 1.5) * .28 : Math.asin(hash(i, 5) * 2 - 1);
    const v = new T.Vector3(Math.cos(u) * Math.cos(band), Math.sin(band), Math.sin(u) * Math.cos(band)).applyAxisAngle(new T.Vector3(1, 0, .4).normalize(), 1.05).multiplyScalar(400);
    at.set([v.x, v.y, v.z], i * 3); c.setHSL(hash(i, 6) < .5 ? .58 : .09, .5, .72).multiplyScalar(.15 + .85 * hash(i, 7) ** 3); tint.set([c.r, c.g, c.b], i * 3);
  }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(at, 3)); g.setAttribute('color', new T.BufferAttribute(tint, 3));
  stars = new T.Points(g, new T.PointsMaterial({size: 2.1, sizeAttenuation: false, vertexColors: true, transparent: true, depthWrite: false})); scene.add(stars);
  // A thin cloud of light along the band.
  sky = new T.Mesh(new T.SphereGeometry(500, 32, 24), new T.ShaderMaterial({side: T.BackSide, depthWrite: false, vertexShader: 'varying vec3 P;void main(){P=normalize(position);gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
    fragmentShader: `varying vec3 P;${NOISE}void main(){vec3 n=normalize(vec3(.35,.5,-.8));float d=dot(P,n);float f=fbm(P*4.+2.),g=fbm(P*9.);float band=exp(-d*d*9.)*smoothstep(.28,.85,f);vec3 c=mix(vec3(.02,.075,.1),vec3(.15,.085,.05),g)*band*1.05+vec3(.008,.014,.02);gl_FragColor=vec4(c*(1.-.6*smoothstep(.5,.7,g)*band),1.);}`}));
  sky.renderOrder = -1; scene.add(sky);
  strays = new T.InstancedMesh(small, new T.MeshBasicMaterial(), 120); strays.count = 0; strays.frustumCulled = false; scene.add(strays);
  belt = new T.InstancedMesh(pebble, new T.MeshBasicMaterial({color: '#8d8578'}), 160); belt.count = 0; belt.frustumCulled = false; scene.add(belt);
  post = new EffectComposer(R, new T.WebGLRenderTarget(4, 4, {type: T.HalfFloatType, samples: 4})); post.addPass(new RenderPass(scene, cam)); post.addPass(new UnrealBloomPass(new T.Vector2(256, 256), .62, .55, .82)); post.addPass(new OutputPass());
  sees = new ResizeObserver(fit); sees.observe(root); fit();
  run = loop(paint);
}
function fit() {
  const w = box.clientWidth, h = box.clientHeight; if (!w || !h || !R) return;
  size = [w, h]; R.setSize(w, h, false); post.setPixelRatio(R.getPixelRatio()); post.setSize(w, h); cam.aspect = w / h;
  if (!cam.position.lengthSq()) w < h ? cam.position.set(18, 112, 62) : cam.position.set(19, 41, 58);
  cam.setViewOffset(w, h, w > 1100 ? -w * .1 : 0, w < h ? -h * .02 : 0, w, h); cam.updateProjectionMatrix(); run?.once();
}
const orbit = (r, colour, o) => new T.LineLoop(new T.BufferGeometry().setFromPoints(Array.from({length: 180}, (_, i) => new T.Vector3(Math.cos(i / 90 * Math.PI) * r, 0, Math.sin(i / 90 * Math.PI) * r))), new T.LineBasicMaterial({color: colour, transparent: true, opacity: o}));
function make(s, i) {
  const r = orbitOf(i), look = LOOKS[Math.floor(hash(s.name, 3) * LOOKS.length)], g = new T.Group();
  const mat = new T.ShaderMaterial({vertexShader: VERT, fragmentShader: WORLD, uniforms: {a: {value: new T.Color(look[0])}, b: {value: new T.Color(look[1])}, c: {value: new T.Color(look[2])}, kind: {value: Math.floor(hash(s.name, 8) * 3)}, seed: {value: hash(s.name, 9) * 40}, awake: {value: 1}, time: {value: 0}}});
  const m = new T.Mesh(ball, mat); m.rotation.z = (hash(s.name, 5) - .5) * .9; g.add(m);
  if (hash(s.name, 12) > .66) {
    const band = new T.Mesh(new T.RingGeometry(1.45, 2.15, 72), new T.ShaderMaterial({side: T.DoubleSide, transparent: true, depthWrite: false, uniforms: {c: {value: new T.Color(look[2])}}, vertexShader: 'varying vec2 u;void main(){u=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}', fragmentShader: 'varying vec2 u;uniform vec3 c;void main(){float r=length(u);float a=.25+.45*step(.35,fract(r*7.3))*step(.2,fract(r*3.1));gl_FragColor=vec4(c*.6,a*smoothstep(1.45,1.52,r)*smoothstep(2.15,2.05,r));}'}));
    band.rotation.x = 1.25; m.add(band);
  }
  const path = orbit(r, look[0], .3); scene.add(path, g);
  const tag = node(`<button type="button" class="tag3" ${opens(s.key)}><b>${esc(s.name)}</b><small></small></button>`); labels.append(tag);
  return {g, m, mat, path, tag, r, i, angle: i * 2.39996 + 1.2, moons: new Map(), size: .5, want: .5, speed: 0};
}
function tell(d) {
  data = d;
  const order = [...d.sessions].sort((a, b) => a.started - b.started);       // an orbit stays the same as long as the session lives
  order.forEach((s, i) => {
    let w = worlds.get(s.key);
    if (w && w.i !== i) { drop(w); w = null; }
    if (!w) worlds.set(s.key, w = make(s, i));
    const most = Math.max(1, ...d.sessions.map(x => x.recent));
    w.s = s; w.want = .7 + 1.35 * Math.sqrt(s.recent / most); w.speed = s.state === 'working' ? .012 + .05 * s.recent / most : 0;
    w.mat.uniforms.awake.value = s.state === 'working' ? 1 : .12; w.path.material.opacity = s.state === 'working' ? .3 : .1;
    w.tag.className = 'tag3 ' + s.state;
    w.tag.lastChild.textContent = s.state === 'stuck' ? 'no answer' : s.state === 'waiting' ? 'waits for you' : s.flying ? `${s.flying} flying` : s.state === 'working' ? '' : s.state;
    s.flights.slice(0, 9).forEach((f, k) => {
      if (!w.moons.has(f.key)) { const o = new T.Mesh(small, new T.MeshBasicMaterial({color: f.original ? '#ff9d5c' : '#6fe0ff'})); scene.add(o); w.moons.set(f.key, {o, a: hash(f.key) * 6.283}); }
      Object.assign(w.moons.get(f.key), {k, f});
    });
    const now = new Set(s.flights.map(f => f.key)); for (const [k, v] of w.moons) if (!now.has(k)) { scene.remove(v.o); w.moons.delete(k); }
  });
  const here = new Set(d.sessions.map(s => s.key)); for (const [k, w] of worlds) if (!here.has(k)) { drop(w); worlds.delete(k); }
  // Comets: what is broken or waits for the owner, falling toward the sun.
  const slow = d.broken.filter(a => a.key.startsWith('stuck:'));
  const bad = [...d.you, ...d.broken.filter(a => slow.length < 2 || !slow.includes(a)), ...(slow.length > 1 ? [{key: 'slow', sheet: 'need', kind: 'broken', title: `${slow.length} flights run far too long`}] : [])].slice(0, 6);
  const on = new Set(bad.map(a => a.key)); for (const [k, c] of comets) if (!on.has(k)) { scene.remove(c.g); c.tag.remove(); comets.delete(k); }
  bad.forEach((a, i) => {
    if (comets.has(a.key)) return;
    const colour = a.kind === 'you' ? '#ffd23c' : '#ff4a30', len = 15, g = new T.Group();
    const tail = new T.Mesh(new T.ConeGeometry(.62, len, 20, 1, true), new T.ShaderMaterial({transparent: true, depthWrite: false, side: T.DoubleSide, blending: T.AdditiveBlending, uniforms: {c: {value: new T.Color(colour)}}, vertexShader: 'varying float y;void main(){y=uv.y;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}', fragmentShader: 'varying float y;uniform vec3 c;void main(){gl_FragColor=vec4(c,pow(1.-y,2.2)*.55);}'}));
    tail.position.y = len / 2; g.add(tail, new T.Mesh(small, new T.MeshBasicMaterial({color: colour})));
    g.children[1].scale.setScalar(.5);
    // Six places round the sky, the first free one from the comet's own: no two words on top of each other.
    const used = new Set([...comets.values()].map(c => c.at)); let at = Math.floor(hash(a.key, 2) * 6); while (used.has(at)) at = (at + 1) % 6;
    const a0 = (at + .3) / 6 * 6.283, v = new T.Vector3(Math.cos(a0) * 23, 9 + 6 * hash(a.key, 4), Math.sin(a0) * 23);
    g.position.copy(v); g.quaternion.setFromUnitVectors(new T.Vector3(0, 1, 0), v.clone().normalize()); scene.add(g);
    const tag = node(`<button type="button" class="tag3 comet ${a.kind}" ${opens(a.sheet)}><b>${esc(a.title)}</b></button>`); labels.append(tag);
    comets.set(a.key, {g, v, tag, at});
  });
  sun.material.uniforms.mood.value = d.broken.length ? .55 : 0;
  belt.count = Math.min(160, d.waiting.length);
  // Flights nobody here sent (the scheduler's, the campaign's) run between the worlds and the belt.
  const own = new Set(d.sessions.flatMap(s => s.flights.map(f => f.key))); loose = d.fly.filter(f => !own.has(f.key)).slice(0, 120); strays.count = loose.length;
  loose.forEach((f, i) => strays.setColorAt(i, new T.Color(f.original ? '#ff9d5c' : '#6fe0ff'))); if (strays.instanceColor) strays.instanceColor.needsUpdate = true;
  // The rim: one light a check, lit when it is closed.
  if (d.checks && ring?.userData.at !== d.closed + '/' + d.checks + '/' + order.length) {
    if (ring) scene.remove(ring);
    const r = orbitOf(order.length) + 5; ring = new T.InstancedMesh(new T.BoxGeometry(.16, .16, .9), new T.MeshBasicMaterial(), d.checks); ring.userData.at = d.closed + '/' + d.checks + '/' + order.length; ring.frustumCulled = false;
    const m = new T.Object3D(); let i = 0;
    for (const s of d.milestones) for (let k = 0; k < s.checks; k++, i++) { const a = i / d.checks * 6.283; m.position.set(Math.cos(a) * r, 0, Math.sin(a) * r); m.lookAt(0, 0, 0); m.updateMatrix(); ring.setMatrixAt(i, m.matrix); ring.setColorAt(i, new T.Color(k < s.closed ? '#ffd890' : '#22303a')); }
    scene.add(ring);
  }
  box.querySelector('.say').innerHTML = `<h2>${esc(gist(d))}</h2><p><button type="button" ${opens('sess')}>${d.working} of ${d.sessions.length} sessions at work</button><button type="button" ${opens('air')}>${d.fly.length} flights up, ${d.waiting.length} waiting</button><button type="button" ${opens('prog')}>${d.closed ?? '–'} of ${d.checks ?? '–'} checks closed</button>${d.battle ? `<button type="button" ${opens('battle')}>${esc(battleWord(d.battle))}</button>` : ''}</p>`;
  const key = box.querySelector('.key'); if (!key.children.length) key.innerHTML = '<li><i class="w"></i>a world is a session, larger the more it did in half an hour; grey ones rest</li><li>a spark is a flight, by its world if a session sent it: <i class="o"></i>on the original server, <i class="u"></i>on ours</li><li><i class="r"></i>a comet is trouble</li><li><i class="k"></i>the rim has a light for every check, lit when closed</li>';
  run?.once();
}
function drop(w) { scene.remove(w.g, w.path); w.tag.remove(); w.moons.forEach(m => scene.remove(m.o)); }
const V = new T.Vector3(), D = new T.Object3D();
function place(tag, v, lift) {
  V.copy(v).project(cam);
  const x = (V.x + 1) / 2 * size[0], y = (1 - V.y) / 2 * size[1] + lift, off = V.z > 1 || x < 4 || x > size[0] - 4 || y < 60 || y > size[1] - 8;
  tag.style.visibility = off ? 'hidden' : ''; tag.style.transform = `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px) translate(-50%, 0)`; tag.style.zIndex = Math.round((1 - V.z) * 1e5);
}
function paint(t, dt) {
  sun.material.uniforms.time.value = t; sun.rotation.y = t * .03; ctl.update();
  const px = size[1] / (2 * Math.tan(cam.fov * Math.PI / 360));
  for (const w of worlds.values()) {
    w.size += (w.want - w.size) * .05; w.angle += w.speed * dt;
    w.g.position.set(Math.cos(w.angle) * w.r, 0, Math.sin(w.angle) * w.r); w.m.scale.setScalar(w.size); w.m.rotation.y = t * .15; w.mat.uniforms.time.value = t;
    for (const m of w.moons.values()) { const a = m.a + t * (.9 - m.k * .05), r = w.size + .5 + m.k * .2; m.o.position.set(w.g.position.x + Math.cos(a) * r, Math.sin(a) * r * .45, w.g.position.z + Math.sin(a) * r); m.o.scale.setScalar(.1 + .06 * m.f.part); }
    place(w.tag, w.g.position, w.size * px / w.g.position.distanceTo(cam.position) + 5);
  }
  for (const c of comets.values()) { c.g.position.copy(c.v).multiplyScalar(1 - .05 * Math.sin(t * .4)); place(c.tag, c.g.position, 9); }
  const r = orbitOf(worlds.size) + 1.6;
  for (let i = 0; i < belt.count; i++) { const a = hash(i, 21) * 6.283 + t * .008; D.position.set(Math.cos(a) * (r + hash(i, 22) * 1.8), (hash(i, 23) - .5) * .7, Math.sin(a) * (r + hash(i, 22) * 1.8)); D.rotation.set(t * .3 + i, i, 0); D.scale.setScalar(.09 + .16 * hash(i, 24)); D.updateMatrix(); belt.setMatrixAt(i, D.matrix); }
  belt.instanceMatrix.needsUpdate = true;
  loose.forEach((f, i) => { const a = hash(f.key) * 6.283 + t * .045, q = r - .7 + hash(f.key, 2) * .9; D.position.set(Math.cos(a) * q, Math.sin(a * 3) * .5, Math.sin(a) * q); D.rotation.set(0, -a, 0); D.scale.set(.12, .12, .55); D.updateMatrix(); strays.setMatrixAt(i, D.matrix); });
  strays.instanceMatrix.needsUpdate = true;
  stars.rotation.y = t * .001;
  post.render();
}
Design.add('orrery', {
  mount(root) { try { start(root); } catch (e) { R = null; root.innerHTML = '<p class="quiet">This browser cannot draw in three dimensions. Please pick another design.</p>'; console.warn(e.message); } },
  update(d) { if (R) tell(d); },
  stop() { run?.stop(); sees?.disconnect(); ctl?.dispose(); if (R) { scene.traverse(o => { o.geometry?.dispose?.(); o.material?.dispose?.(); }); post.dispose(); R.dispose(); R.forceContextLoss(); } worlds.clear(); comets.clear(); R = run = ring = null; },
});
