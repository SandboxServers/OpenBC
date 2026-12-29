// node build.mjs [name...]: compiles the designs that are not plain scripts into static/designs
import esbuild from 'esbuild'; import svelte from 'esbuild-svelte'; import {solidPlugin} from 'esbuild-plugin-solid'; import fs from 'fs'; import {stamp} from './stamp.mjs';
const out = process.env.OUT || '../static/designs';
const all = {departures: 'departures/main.js', orrery: 'orrery/main.js', reef: 'reef/main.js', arcana: 'arcana/main.js', studio: 'studio/main.tsx'};
const want = process.argv.slice(2);
for (const [name, entry] of Object.entries(all)) {
  if (want.length ? !want.includes(name) : !fs.existsSync(entry)) continue;
  await esbuild.build({entryPoints: [entry], outfile: `${out}/${name}.js`, bundle: true, minify: true, format: 'iife', target: 'es2022', legalComments: 'eof',
    conditions: ['browser', 'production'], define: {'process.env.NODE_ENV': '"production"'}, charset: 'utf8', loader: {'.glsl': 'text', '.wasm': 'binary'},
    plugins: name === 'studio' ? [solidPlugin()] : [svelte({compilerOptions: {css: 'external', dev: false}})], logLevel: 'error'});
  stamp(name, [name, 'build.mjs'], `${out}/${name}.js`);
  console.log(name, Math.round(fs.statSync(`${out}/${name}.js`).size / 1024) + ' KB');
}
