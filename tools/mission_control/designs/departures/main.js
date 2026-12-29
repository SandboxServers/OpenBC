/* Departures: the test flights as an airport shows them. Svelte. */
import {mount, unmount} from 'svelte';
import Board from './Board.svelte';
import {hall} from './hall.svelte.js';
import {engine} from './flaps.js';
let app = null;
Design.add('departures', {
  mount(root) { engine.start(); app = mount(Board, {target: root}); },
  update(d) { hall.d = d; },
  stop() { if (app) unmount(app); app = null; hall.d = null; engine.stop(); },
});
