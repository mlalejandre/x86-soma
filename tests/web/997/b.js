import { deA, fija, tarde } from './a.js';
export let deB = 'B';
export const alEntrar = deA();
export let error = ''; try { fija; } catch (e) { error = e.name; }
export const sinValor = tarde === undefined;
export function usaA() { return deA() + '!'; }
export function lee() { return fija + ' ' + tarde; }
