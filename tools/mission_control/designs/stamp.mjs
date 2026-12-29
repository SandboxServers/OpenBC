// Notes in built.json what each built file was made from, so that a test can tell when one is out of date.
// The same sums are taken in tests/test_mission_control.py: change both.
import {createHash} from 'crypto'; import fs from 'fs'; import path from 'path'; import {pathToFileURL} from 'url';
const read = f => { const b = fs.readFileSync(f); return f.endsWith('.wasm') ? b : Buffer.from(b.toString('utf8').replace(/\r/g, '')); };
const sum = b => createHash('sha256').update(b).digest('hex');
const files = d => fs.statSync(d).isDirectory() ? fs.readdirSync(d).filter(f => f !== 'elm-stuff').flatMap(f => files(`${d}/${f}`)) : [d];
export function stamp(name, sources, built) {
  if (process.env.OUT) return;          // built to another place, to try something
  const all = fs.existsSync('built.json') ? JSON.parse(fs.readFileSync('built.json', 'utf8')) : {};
  const from = [...sources.flatMap(files), 'package-lock.json'].sort();
  all[name] = {built, sum: sum(read(built)), from: sum(from.map(f => `${f} ${sum(read(f))}\n`).join('')), files: from};
  fs.writeFileSync('built.json', JSON.stringify(Object.fromEntries(Object.entries(all).sort(([a], [b]) => a < b ? -1 : 1)), null, 1) + '\n');
}
if (import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) stamp('sea', ['reef/sea.c'], 'reef/sea.wasm');
