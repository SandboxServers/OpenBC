// The licences of what is built into static/designs, in one file beside it.
import fs from 'fs'; import os from 'os'; import path from 'path';
const used = {'svelte': 'Departures', 'elm': 'The Courier', 'three': 'Orrery', 'lit': 'Arcana', 'solid-js': 'Studio'};
// Elm keeps its packages, and their licence, in a folder of its own.
function elm() {
  const home = process.env.ELM_HOME || (process.platform === 'win32' ? path.join(process.env.APPDATA, 'elm') : path.join(os.homedir(), '.elm'));
  const core = path.join(home, fs.readdirSync(home).filter(v => v.startsWith('0.19')).sort().pop(), 'packages', 'elm', 'core');
  return path.join(core, fs.readdirSync(core).sort().pop());
}
let out = 'The designs carry parts of these libraries. Their licences:\n';
for (const [name, where] of Object.entries(used)) {
  const dir = name === 'elm' ? elm() : `node_modules/${name}`, file = fs.readdirSync(dir).find(f => /^licen[sc]e/i.test(f));
  out += `\n${'='.repeat(78)}\n${name} ${JSON.parse(fs.readFileSync(`node_modules/${name}/package.json`)).version}, in ${where}\n${'='.repeat(78)}\n\n${fs.readFileSync(`${dir}/${file}`, 'utf8').replace(/\r/g, '').trim()}\n`;
}
fs.writeFileSync(`${process.env.OUT || '../static/designs'}/LICENCES.txt`, out);
