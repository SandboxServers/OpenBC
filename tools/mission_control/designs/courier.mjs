import {execFileSync} from 'child_process'; import fs from 'fs'; import esbuild from 'esbuild'; import {stamp} from './stamp.mjs';
const out = process.env.OUT || '../static/designs';
execFileSync(process.execPath, ['../node_modules/elm/bin/elm', 'make', 'src/Courier.elm', '--optimize', '--output=../courier.tmp.js'], {cwd: 'courier', stdio: ['ignore', 'ignore', 'inherit']});
const js = `/* The Courier. Made from designs/courier with Elm (BSD-3-Clause, Evan Czaplicki). */\nvar courierPress = {};\n(function(){${fs.readFileSync('courier.tmp.js', 'utf8')}}).call(courierPress);\n${fs.readFileSync('courier/tail.js', 'utf8')}`;
const r = await esbuild.transform(js, {minify: true, legalComments: 'none', target: 'es2022'});
fs.writeFileSync(`${out}/courier.js`, '/* Elm, BSD-3-Clause, Evan Czaplicki */\n' + r.code); fs.unlinkSync('courier.tmp.js'); stamp('courier', ['courier', 'courier.mjs'], `${out}/courier.js`); console.log('courier', Math.round(r.code.length / 1024) + ' KB');
