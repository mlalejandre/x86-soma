import { deB, usaA } from './b.js';
export function deA() { return 'A' + deB; }          /* en redondo: b la usa mientras se ejecuta */
export const fija = 7;
export const visto = usaA();
export var tarde = 'lista';
