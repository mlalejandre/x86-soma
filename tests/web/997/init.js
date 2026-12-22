/* como los trozos que hace Rolldown (Vite 8): la variable exportada se llena mas tarde */
var une, cuenta = 0, hecho = false;
export function arranca() { if (hecho) return; hecho = true; une = function () { return une = Object.assign, une.apply(this, arguments); }; }
export function suma() { cuenta++; return cuenta; }
export { une as u, cuenta };
export let viva = 'antes'; export function cambia(v) { viva = v; }
export default viva;
