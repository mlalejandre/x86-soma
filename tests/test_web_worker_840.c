/* SOMA_840_WEB_WORKERS: pruebas en el anfitrion de los Web Workers y del clonado estructurado. Con ASan/UBSan.
 *
 * Una pagina crea workers (desde una URL, un Blob y un data:), les manda mensajes y espera las respuestas bombeando como el
 * navegador (wjs_pump). Se prueba: el ambito del worker (self, sin window ni document, importScripts), el clonado (ciclos, Map,
 * Set, Date, RegExp, BigInt, -0, NaN, buffers y vistas, transferencia que separa el origen, errores, DataCloneError), errores sin
 * atrapar del worker que llegan como evento error, terminate y close, un worker dentro de otro, temporizadores y promesas dentro
 * del worker, el limite de workers, structuredClone y MessageChannel, y un modulo de WebAssembly mandado a un worker. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js.h"

void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_now = 10000;
uint64_t web_now_ms(void) { return g_now; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
extern int g_ju16_off, g_jbin_off;
static int g_ver;
static void jlog(void *ud, int level, const char *msg) { (void)ud; if (g_ver) printf("  log%d: %s\n", level, msg); }
static void dirty(void *ud, int v) { (void)ud; (void)v; }

static const struct { const char *url, *src; } RED[] = {
    { "https://example.org/w1.js", "self.onmessage=function(e){ self.postMessage({eco:e.data, ambito:[typeof window, typeof document, typeof self, self===globalThis, typeof importScripts, typeof postMessage, self instanceof WorkerGlobalScope, location.href, name].join()}); };" },
    { "https://example.org/lib.js", "var LIB_DOBLE=function(x){return 2*x};" },
    { "https://example.org/imp.js", "importScripts('lib.js'); onmessage=function(e){ postMessage(LIB_DOBLE(e.data)); };" },
    { "https://example.org/err.js", "onmessage=function(){ throw new Error('fallo a proposito'); }; postMessage('listo');" },
    { "https://example.org/nido.js", "var w=new Worker('w1.js'); w.onmessage=function(e){ postMessage('nieto:'+e.data.eco); }; onmessage=function(e){ w.postMessage(e.data+1); };" },
    { "https://example.org/tiempos.js", "var n=0; var t=setInterval(function(){ n++; if(n==3){ clearInterval(t); Promise.resolve(n).then(function(v){ postMessage('ticks:'+v); }); } }, 10);" },
    { "https://example.org/cierra.js", "onmessage=function(e){ postMessage('antes'); close(); postMessage('despues'); };" },
    { "https://example.org/calcula.js", "onmessage=function(e){ var s=0; for(var i=0;i<e.data;i++) s+=i%7; postMessage(s); };" },
};
static int fetch(void *ud, const char *method, const char *url, const char *body, uint32_t blen, const char *req_ctype, int with_cred, int *status, char **out, uint32_t *outlen, char *ctype, uint32_t ctmax)
{
    (void)ud; (void)method; (void)body; (void)blen; (void)req_ctype; (void)with_cred;
    for (unsigned i = 0; i < sizeof RED / sizeof RED[0]; i++) if (!strcmp(url, RED[i].url)) {
        size_t n = strlen(RED[i].src); *out = (char *)malloc(n + 1); memcpy(*out, RED[i].src, n + 1); *outlen = (uint32_t)n; *status = 200;
        if (ctmax) snprintf(ctype, ctmax, "text/javascript"); return 0;
    }
    *status = 404; *out = 0; *outlen = 0; return 0;
}

struct tc { const char *src, *exp; };
static const struct tc CASOS[] = {
    /* ambito y eco con clonado */
    { "var w=new Worker('w1.js'); w.onmessage=function(e){ R=e.data.ambito+'|'+JSON.stringify(e.data.eco); }; w.postMessage({a:1,b:[2,3]});",
      "undefined,undefined,object,true,function,function,true,https://example.org/w1.js,|{\"a\":1,\"b\":[2,3]}" },
    /* clonado: ciclos, Map, Set, Date, RegExp, BigInt, -0, NaN, undefined, huecos */
    { "var w=new Worker('w1.js'); w.onmessage=function(e){ var d=e.data.eco; R=[d.yo===d, d.m.get('k').z, d.s.has(3), d.f.getTime(), d.r.source+d.r.flags, d.g===12345678901234567890n, Object.is(d.c,-0), d.n!==d.n, 'u' in d && d.u===undefined, 1 in d.h, d.h.length].join(); };"
      "var o={m:new Map([['k',{z:9}]]), s:new Set([3]), f:new Date(77), r:/x+/g, g:12345678901234567890n, c:-0, n:NaN, u:undefined, h:[1,,3]}; o.yo=o; w.postMessage(o);",
      "true,9,true,77,x+g,true,true,true,true,false,3" },
    /* buffers: vistas que comparten buffer siguen compartiendo; transferir separa el origen */
    { "var w=new Worker('w1.js'); var ab=new ArrayBuffer(8); var a=new Uint8Array(ab), b=new Uint16Array(ab,2,2); a[2]=7; "
      "w.onmessage=function(e){ var d=e.data.eco; d.a[3]=1; R=[d.a.buffer===d.b.buffer, d.b[0], d.a.length, d.b.byteOffset, ab.byteLength, ab.detached].join(); };"
      "w.postMessage({a:a,b:b},[ab]);", "true,263,8,2,0,true" },
    /* importScripts */
    { "var w=new Worker('imp.js'); w.onmessage=function(e){ R='doble:'+e.data; }; w.postMessage(21);", "doble:42" },
    /* un error sin atrapar del worker llega como evento error */
    { "var w=new Worker('err.js'); var v=[]; w.onmessage=function(e){ v.push(e.data); w.postMessage(1); }; w.onerror=function(e){ v.push('error:'+(e.message.indexOf('fallo a proposito')>=0)); R=v.join(); };", "listo,error:true" },
    /* desde un Blob y desde data: */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){postMessage(e.data.toUpperCase())}'],{type:'text/javascript'})); var w=new Worker(u); w.onmessage=function(e){ R='blob:'+e.data; }; w.postMessage('hola');", "blob:HOLA" },
    { "var w=new Worker('data:text/javascript,postMessage(6*7)'); w.onmessage=function(e){ R='data:'+e.data; };", "data:42" },
    /* un worker dentro de otro */
    { "var w=new Worker('nido.js'); w.onmessage=function(e){ R=e.data; }; w.postMessage(4);", "nieto:5" },
    /* temporizadores y promesas dentro */
    { "var w=new Worker('tiempos.js'); w.onmessage=function(e){ R=e.data; };", "ticks:3" },
    /* close(): acaba la tarea (lo mandado en ella llega, como en Chromium y Firefox) y no atiende mas mensajes; terminate(): nada mas llega */
    { "var w=new Worker('cierra.js'); var v=[]; w.onmessage=function(e){ v.push(e.data); }; w.postMessage(0); setTimeout(function(){ w.postMessage(1); }, 50); setTimeout(function(){ R=v.join(); }, 300);", "antes,despues" },
    { "var w=new Worker('w1.js'); var v=0; w.onmessage=function(){ v++; }; w.terminate(); w.postMessage(1); setTimeout(function(){ R='tras terminate:'+v; }, 300);", "tras terminate:0" },
    /* addEventListener en los dos lados y varios mensajes en orden */
    { "var u=URL.createObjectURL(new Blob(['addEventListener(\"message\",function(e){postMessage(e.data*e.data)})'])); var w=new Worker(u); var v=[]; w.addEventListener('message',function(e){ v.push(e.data); if(v.length==4) R=v.join(); }); for(var i=1;i<=4;i++) w.postMessage(i);", "1,4,9,16" },
    /* calculo largo en el worker */
    { "var w=new Worker('calcula.js'); w.onmessage=function(e){ R='suma:'+e.data; }; w.postMessage(200000);", "suma:599994" },
    /* DataCloneError y el limite de workers */
    { "var w=new Worker('w1.js'); var r=[]; try{ w.postMessage(function(){}); }catch(e){ r.push(e.name); } try{ w.postMessage({n:document.body}); }catch(e){ r.push(e.name); } "
      "var n=0; try{ for(var i=0;i<20;i++){ new Worker('w1.js'); n++; } }catch(e){ r.push(e.name+':'+n); } R=r.join();", "DataCloneError,DataCloneError,RangeError:7" },
    /* structuredClone con transferencia y MessageChannel */
    { "var ab=new Uint8Array([1,2,3]).buffer; var c=structuredClone({x:ab},{transfer:[ab]}); var mc=new MessageChannel(); mc.port2.onmessage=function(e){ R=[new Uint8Array(c.x).join('-'), ab.byteLength, e.data.m.get(1)].join(); }; mc.port1.postMessage({m:new Map([[1,'uno']])});", "1-2-3,0,uno" },
    /* un modulo de WebAssembly a un worker */
    { "var B=new Uint8Array([0,97,115,109,1,0,0,0,1,7,1,96,2,127,127,1,127,3,2,1,0,7,7,1,3,109,117,108,0,0,10,9,1,7,0,32,0,32,1,108,11]);"
      "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var i=new WebAssembly.Instance(e.data);postMessage(i.exports.mul(6,7))}'])); var w=new Worker(u); w.onmessage=function(e){ R='wasm:'+e.data; }; w.postMessage(new WebAssembly.Module(B));", "wasm:42" },
    /* arreglo de paso: new WebAssembly.Module(arrayBuffer) y WebAssembly.validate(arrayBuffer) fallaban desde el 833 */
    { "var B=new Uint8Array([0,97,115,109,1,0,0,0,1,7,1,96,2,127,127,1,127,3,2,1,0,7,7,1,3,109,117,108,0,0,10,9,1,7,0,32,0,32,1,108,11]);"
      "WebAssembly.instantiate(B.buffer.slice(0)).then(function(x){ R=[WebAssembly.validate(B.buffer), new WebAssembly.Instance(new WebAssembly.Module(B.buffer)).exports.mul(3,4), x.instance.exports.mul(5,5)].join(); });", "true,12,25" },
    /* Worker sin new, URL que no existe */
    { "var r=[]; try{ Worker('w1.js'); }catch(e){ r.push(e.name); } var w=new Worker('no_existe.js'); w.onerror=function(e){ r.push('error'); R=r.join(); };", "TypeError,error" },
    /* SOMA_851_PUERTOS: MessagePort en la lista de transferencia (YouTube: "Solo se pueden transferir ArrayBuffer" y la pagina caia) */
    { "var c=new MessageChannel(); var o=structuredClone({p:c.port1,n:1},{transfer:[c.port1]}); var r=[typeof o.p.postMessage, o.n];"
      "try{ structuredClone({q:new MessageChannel().port1}); r.push('sin error'); }catch(e){ r.push(e.name); } R=r.join();", "function,1,DataCloneError" },
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){ postMessage(typeof e.data.p.postMessage+\\',\\'+e.data.x); }'])); var w=new Worker(u); var c=new MessageChannel();"
      "w.onmessage=function(e){ R='puerto:'+e.data; }; w.postMessage({p:c.port2,x:5},[c.port2]);", "puerto:function,5" },
    { "var c=new MessageChannel(); addEventListener('message',function(e){ R=e.data+':'+e.ports.length+':'+(e.ports[0]===c.port1); }); postMessage('hola','*',[c.port1]);", "hola:1:true" },
    /* SOMA_858_CHATGPT: el puerto va solo en la lista de transferencia (no en los datos): al worker le llega en event.ports */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){ var p=e.ports[0]; p.addEventListener(\\'message\\',function(){}); p.start(); postMessage(e.ports.length+\\',\\'+typeof p.postMessage+\\',\\'+e.data); }'])); var w=new Worker(u); var c=new MessageChannel();"
      "w.onmessage=function(e){ R='w:'+e.data; }; w.postMessage('conecta',[c.port2]);", "w:1,function,conecta" },
};
int main(void)
{
    g_ju16_off = 0; g_jbin_off = 0; g_ver = getenv("VER") != 0;
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.fetch = fetch; h.url = "https://example.org/pagina.html";
    int fail = 0, n = (int)(sizeof CASOS / sizeof CASOS[0]);
    for (int i = 0; i < n; i++) {
        struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
        struct wjs *j = wjs_new(d, &h); char out[2048] = "";
        int rc = wjs_eval_str(j, "var R='(sin respuesta)';", out, sizeof out);
        if (rc == 0) rc = wjs_eval_str(j, CASOS[i].src, out, sizeof out);
        for (int k = 0; k < 400 && rc == 0; k++) {
            int ran = 0; g_now += 5; (void)wjs_pump(j, g_now, &ran);
            if (wjs_eval_str(j, "R", out, sizeof out) == 0 && strcmp(out, "(sin respuesta)") && strcmp(out, CASOS[i].exp) == 0) break;
        }
        rc = rc ? rc : wjs_eval_str(j, "String(R)", out, sizeof out);
        if (rc != 0 || strcmp(out, CASOS[i].exp)) { fail++; printf("FAIL #%d: %.200s\n   esperado [%s] obtenido [%.400s] rc=%d\n", i, CASOS[i].src, CASOS[i].exp, out, rc); }
        wjs_free(j); wd_free(d);
    }
    if (fail) { printf("test_web_worker_840: %d de %d fallos\n", fail, n); return 1; }
    printf("test_web_worker_840: %d casos bien\n", n);
    return 0;
}
