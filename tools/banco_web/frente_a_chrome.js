// SOMA_1020: una pagina en Chrome sin ventana (lo llama frente_a_chrome.sh). U url, T ms de espera, W y H ventana, E expresion, O captura
const p = require('puppeteer-core'); (async () => { const e = process.env;
const b = await p.launch({ executablePath: e.SOMA_CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox', '--hide-scrollbars', '--lang=es-ES'].concat(e.HTTPS_PROXY ? ['--proxy-server=' + e.HTTPS_PROXY] : []), env: { ...e, TZ: 'Europe/Madrid' } });
const g = await b.newPage(); await g.setViewport({ width: +e.W, height: +e.H }); g.on('pageerror', x => console.log('ERR ' + String(x.message).slice(0, 200)));
try { await g.goto(e.U, { waitUntil: 'load', timeout: 30000 }); } catch (x) { console.log(x.message); } await new Promise(r => setTimeout(r, +e.T));
if (e.O) await g.screenshot({ path: e.O }); const v = await g.evaluate(e.E); console.log(typeof v === 'string' ? v : JSON.stringify(v)); await b.close(); })();
