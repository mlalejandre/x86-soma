/* SOMA_841_HILOS: pruebas en el anfitrion de SharedArrayBuffer, Atomics y la memoria compartida y las atomicas de WebAssembly.
 * Con ASan/UBSan.
 *
 * A: las 67 ordenes atomicas de wasm (0xFE) con 64 entradas cada una contra lo que dio V8 (tests/gen_wasm_841.py): resultados,
 *    memoria y trampas (desalineado, fuera de la memoria).
 * B: con workers: un SharedArrayBuffer que la pagina y el worker ven a la vez, Atomics.wait en el worker despertado por notify de
 *    la pagina (y por plazo vencido), waitAsync en la pagina, la espera activa de la pagina (como Emscripten en el hilo principal)
 *    mientras un worker trabaja, una WebAssembly.Memory compartida mandada a un worker que suma con i32.atomic.rmw.add, y lo que no
 *    se puede: Atomics.wait en la pagina, wait de wasm en la pagina, notify sin nadie, arrays no enteros. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js.h"

void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_now = 10000; static uint32_t g_tic;
uint64_t web_now_ms(void) { if (!(++g_tic & 15)) g_now++; return g_now; }   /* el reloj avanza solo: las esperas tienen plazo */
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
extern int g_ju16_off, g_jbin_off;
static int g_ver;
static void jlog(void *ud, int level, const char *msg) { (void)ud; if (g_ver) printf("  log%d: %s\n", level, msg); }
static void dirty(void *ud, int v) { (void)ud; (void)v; }

#include "web_wasm_841_casos.h"

/* un modulo con memoria compartida importada que suma n veces 1 en m[0] con i32.atomic.rmw.add y hace notify: (func (param i32)) */
#define SUMA "new Uint8Array(["\
    "0,97,115,109,1,0,0,0,1,5,1,96,1,127,0,2,11,1,3,101,110,118,1,109,2,3,1,1,3,2,1,0,7,8,1,4,115,117,109,97,0,0,10,42,1,40,0,2,64,3,64,32,0,69,13,1,65,0,6"\
    "5,1,254,30,2,0,26,32,0,65,1,107,33,0,12,0,11,11,65,0,65,1,254,0,2,0,26,11" "])"
struct tc { const char *src, *exp; };
static const struct tc HILOS[] = {
    /* la pagina y el worker ven la misma memoria; el worker espera con Atomics.wait y la pagina lo despierta */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var a=new Int32Array(e.data);a[1]=7;postMessage(\"listo\");var r=Atomics.wait(a,0,0);postMessage(r+\":\"+a[0]+\":\"+a[2])}']));"
      "var w=new Worker(u), sab=new SharedArrayBuffer(16), a=new Int32Array(sab), v=[]; w.onmessage=function(e){ v.push(e.data); if(e.data=='listo'){ v.push('a1='+a[1]); a[2]=33; Atomics.store(a,0,5); v.push('n='+Atomics.notify(a,0)); } else R=v.join(); }; w.postMessage(sab);",
      "listo,a1=7,n=1,ok:5:33" },
    /* plazo vencido y valor distinto */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var a=new Int32Array(e.data);postMessage(Atomics.wait(a,0,0,30)+\",\"+Atomics.wait(a,0,1,30))}']));"
      "var w=new Worker(u); w.onmessage=function(e){ R=e.data; }; w.postMessage(new SharedArrayBuffer(8));", "timed-out,not-equal" },
    /* waitAsync en la pagina, despertado desde el worker */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var a=new Int32Array(e.data);setTimeout(function(){Atomics.store(a,0,1);Atomics.notify(a,0,1)},20)}']));"
      "var w=new Worker(u), sab=new SharedArrayBuffer(8), a=new Int32Array(sab); var r=Atomics.waitAsync(a,0,0); w.postMessage(sab); r.value.then(function(v){ R=r.async+':'+v+':'+a[0]; });", "true:ok:1" },
    /* waitAsync con plazo */
    { "var a=new Int32Array(new SharedArrayBuffer(8)); var r=Atomics.waitAsync(a,0,0,40); r.value.then(function(v){ R=v; });", "timed-out" },
    /* espera activa en la pagina mientras el worker trabaja (como el hilo principal de Emscripten) */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var a=new Int32Array(e.data);var s=0;for(var i=0;i<1000;i++)s+=i;Atomics.store(a,1,s);Atomics.store(a,0,1)}']));"
      "var w=new Worker(u), sab=new SharedArrayBuffer(8), a=new Int32Array(sab); w.postMessage(sab); setTimeout(function(){ var n=0; while(Atomics.load(a,0)==0 && n<5000000) n++; R='espera:'+Atomics.load(a,0)+':'+a[1]; },10);", "espera:1:499500" },
    /* espera activa en la misma tarea que crea el worker y le manda el mensaje (sin volver al bucle de eventos) */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){var a=new Int32Array(e.data);Atomics.store(a,1,42);Atomics.store(a,0,1);Atomics.notify(a,0)}']));"
      "var w=new Worker(u), sab=new SharedArrayBuffer(8), a=new Int32Array(sab); w.postMessage(sab); var n=0; while(Atomics.load(a,0)==0 && n<20000000) n++; R='misma tarea:'+Atomics.load(a,0)+':'+a[1];", "misma tarea:1:42" },
    /* memoria compartida de wasm mandada a dos workers que suman con atomicas a la vez */
    { "var SUMA=" SUMA ";"
      "var src='onmessage=function(e){var i=new WebAssembly.Instance(e.data.mod,{env:{m:e.data.mem}});i.exports.suma(e.data.n);postMessage(1)}';"
      "var u=URL.createObjectURL(new Blob([src])), mem=new WebAssembly.Memory({initial:1,maximum:1,shared:true}), mod=new WebAssembly.Module(SUMA), hechos=0;"
      "for(var k=0;k<2;k++){ var w=new Worker(u); w.onmessage=function(){ if(++hechos==2) R='suma:'+new Int32Array(mem.buffer)[0]+':'+(mem.buffer instanceof SharedArrayBuffer); }; w.postMessage({mod:mod,mem:mem,n:500}); }", "suma:1000:true" },
    /* una memoria compartida que crece en un worker se ve mas grande en la pagina */
    { "var u=URL.createObjectURL(new Blob(['onmessage=function(e){e.data.grow(2);postMessage(e.data.buffer.byteLength)}']));"
      "var mem=new WebAssembly.Memory({initial:1,maximum:4,shared:true}); var w=new Worker(u); w.onmessage=function(e){ R=e.data+','+mem.buffer.byteLength; }; w.postMessage(mem);", "196608,196608" },
    /* lo que no se puede */
    { "var r=[]; var a=new Int32Array(new SharedArrayBuffer(8)); try{ Atomics.wait(a,0,0,10) }catch(e){ r.push(e.name) } try{ Atomics.add(new Float64Array(2),0,1) }catch(e){ r.push(e.name) }"
      "try{ Atomics.wait(new Int32Array(4),0,0,0) }catch(e){ r.push(e.name) } r.push(Atomics.notify(a,0,1)); r.push(Atomics.notify(new Int32Array(2),0)); try{ Atomics.load(a,5) }catch(e){ r.push(e.name) }"
      "try{ new WebAssembly.Memory({initial:1,shared:true}) }catch(e){ r.push(e.name) } try{ structuredClone(new WebAssembly.Memory({initial:1})) }catch(e){ r.push(e.name) } R=r.join();",
      "TypeError,TypeError,TypeError,0,0,RangeError,TypeError,DataCloneError" },
    /* wait de wasm en un worker: valor distinto (1), plazo vencido (2), y despertado por notify de la pagina (0) */
    { "var W8=new Uint8Array([0,97,115,109,1,0,0,0,1,13,2,96,2,127,126,1,127,96,2,126,126,1,127,2,11,1,3,101,110,118,1,109,2,3,1,1,3,3,2,0,1,7,11,2,1,119,0,0,3,119,54,52,0,1,10,27,2,12,0,65,0,32,0,32,1,254,1,2,0,11,12,0,65,8,32,0,32,1,254,2,3,0,11]);"
      "var src='onmessage=function(e){var x=new WebAssembly.Instance(e.data.mod,{env:{m:e.data.mem}}).exports;var r=[x.w(1,0n),x.w(0,1000000n),x.w64(5n,0n),x.w64(0n,20000000n)].join();Atomics.store(new Int32Array(e.data.mem.buffer),1,1);postMessage(r+\\'|\\'+x.w(0,-1n))}';"
      "var mem=new WebAssembly.Memory({initial:1,maximum:1,shared:true}); var w=new Worker(URL.createObjectURL(new Blob([src]))); w.onmessage=function(e){ R=e.data; };"
      "w.postMessage({mod:new WebAssembly.Module(W8),mem:mem}); var a=new Int32Array(mem.buffer); var t=setInterval(function(){ if(Atomics.load(a,1)==1 && Atomics.notify(a,0,1)) clearInterval(t); },5);", "1,2,1,2|0" },
    /* wait de wasm en la pagina: trampa */
    { "var B=new Uint8Array([0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,2,11,1,3,101,110,118,1,109,2,3,1,1,3,2,1,0,7,5,1,1,119,0,0,10,14,1,12,0,65,0,65,0,66,127,254,1,2,0,11]);"
      "var mem=new WebAssembly.Memory({initial:1,maximum:1,shared:true}); try{ new WebAssembly.Instance(new WebAssembly.Module(B),{env:{m:mem}}).exports.w(); R='sin trampa' }catch(e){ R=e.name }", "RuntimeError" },
};
static int run_hilos(void)
{
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org/pagina.html";
    int fail = 0, n = (int)(sizeof HILOS / sizeof HILOS[0]);
    for (int i = 0; i < n; i++) {
        struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
        struct wjs *j = wjs_new(d, &h); char out[2048] = "";
        int rc = wjs_eval_str(j, "var R='(sin respuesta)';", out, sizeof out);
        if (rc == 0) rc = wjs_eval_str(j, HILOS[i].src, out, sizeof out);
        for (int k = 0; k < 600 && rc == 0; k++) {
            int ran = 0; g_now += 5; (void)wjs_pump(j, g_now, &ran);
            if (wjs_eval_str(j, "R", out, sizeof out) == 0 && strcmp(out, HILOS[i].exp) == 0) break;
        }
        rc = rc ? rc : wjs_eval_str(j, "String(R)", out, sizeof out);
        if (rc != 0 || strcmp(out, HILOS[i].exp)) { fail++; printf("FAIL hilos #%d: %.160s\n   esperado [%s] obtenido [%.400s] rc=%d\n", i, HILOS[i].src, HILOS[i].exp, out, rc); }
        wjs_free(j); wd_free(d);
    }
    return fail;
}
int main(void)
{
    g_ju16_off = 0; g_jbin_off = 0; g_ver = getenv("VER") != 0;
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wjs *j = wjs_new(d, &h);
    static char out[4096];
    int fail = 0, rc = wjs_eval_str(j, PRE, out, sizeof out);
    if (rc == 0) rc = wjs_eval_str(j, JS, out, sizeof out);
    if (rc != 0) { printf("FAIL: el JS de la prueba no corre: rc=%d [%.500s]\n", rc, out); return 1; }
    int n = (int)(sizeof ESPERADO / sizeof ESPERADO[0]);
    for (int i = 0; i < n; i++) {
        char q[120]; snprintf(q, sizeof q, "String(RES['%s'])", ESPERADO[i][0]);
        rc = wjs_eval_str(j, q, out, sizeof out);
        if (rc != 0 || strcmp(out, ESPERADO[i][1])) { fail++; printf("FAIL %s: esperado [%s] obtenido [%.300s] rc=%d\n", ESPERADO[i][0], ESPERADO[i][1], out, rc); }
    }
    wjs_free(j); wd_free(d);
    int nh = (int)(sizeof HILOS / sizeof HILOS[0]);
    fail += run_hilos();
    if (fail) { printf("test_web_hilos_841: %d fallos\n", fail); return 1; }
    printf("test_web_hilos_841: %d ordenes atomicas de wasm iguales que V8 + %d casos con workers bien\n", n, nh);
    return 0;
}
