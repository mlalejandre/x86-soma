/* SOMA_843: banco de velocidad del motor JavaScript del navegador, en el anfitrion (-O2, sin sanitizadores).
 * Mide por separado: cargar bibliotecas reales (analizar + ejecutar: React, Vue, jQuery, lodash, Chart.js, marked...) y tareas
 * tipicas (bucles, objetos, cadenas, arrays, JSON, regex, llamadas, cierres, DOM con React y jQuery). Imprime ms por tarea y el
 * total; con --guarda/--compara se ve el antes y el despues. Las bibliotecas salen de tools/banco_web/prepara.sh.
 *   make banco-js   (o: build/banco/banco_js_843 [--rep N] [--solo nombre])
 * Cada tarea comprueba su resultado: un cambio que la acelere pero la rompa sale como ERROR, no como mejora. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "web_js.h"
#include "web_css.h"
#include "web_ua.h"

void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t ahora_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
uint64_t web_now_ms(void) { return ahora_us() / 1000u; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
extern int g_ju16_off, g_jbin_off;
static int g_ver;
static void jlog(void *ud, int level, const char *msg) { (void)ud; if (g_ver || level >= 2) fprintf(stderr, "  [js%d] %s\n", level, msg); }
static void dirty(void *ud, int v) { (void)ud; (void)v; }

static char *lee(const char *ruta, uint32_t *n)
{
    FILE *f = fopen(ruta, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = (char *)malloc((size_t)l + 1); if (fread(b, 1, (size_t)l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f); b[l] = 0; *n = (uint32_t)l; return b;
}
static const char *DIR_LIB = "tools/banco_web/www/lib/";

/* una tarea: bibliotecas que carga antes (sin medir), el codigo medido y lo que tiene que dar */
struct tarea { const char *nombre, *libs, *src, *esperado; };
static const struct tarea T[] = {
    { "bucle_global", "", "var s=0;for(var i=0;i<3000000;i++){s=(s+i*7)|0;}s", "699351136" },
    { "bucle_int", "", "(function(){var s=0;for(var i=0;i<3000000;i++){s=(s+i*7)|0;}return s})()", "699351136" },
    { "bucle_float", "", "(function(){var s=0;for(var i=1;i<400000;i++){s+=1/i+Math.sqrt(i)*0.5;}return Math.round(s)})()", "84327260" },
    { "objetos", "", "(function(){function P(x,y){this.x=x;this.y=y}P.prototype.len=function(){return this.x*this.x+this.y*this.y};var t=0;for(var i=0;i<200000;i++){var p=new P(i,i+1);t+=p.len()%7}return t})()", "800000" },
    { "props_dinamicas", "", "var o={};for(var i=0;i<20000;i++)o['k'+i]=i;var s=0;for(var k in o)s+=o[k];s", "199990000" },
    { "cadenas", "", "var a=[];for(var i=0;i<30000;i++)a.push('item'+i);var s=a.join(',');var p=s.split(',');var n=0;for(var i=0;i<p.length;i++)if(p[i].indexOf('99')>=0)n++;n+':'+s.length", "840:288889" },
    { "concat", "", "(function(){var s='';for(var i=0;i<50000;i++)s+=String.fromCharCode(97+i%26);return s.length+s.slice(-3)})()", "50000zab" },
    { "arrays", "", "var a=[];for(var i=0;i<100000;i++)a.push((i*7919)%100003);a.sort(function(x,y){return x-y});var b=a.map(function(x){return x*2}).filter(function(x){return x%3==0});b.length+':'+a[500]", "33334:500" },
    { "json", "", "var o=[];for(var i=0;i<5000;i++)o.push({id:i,n:'nombre '+i,t:[i,i+1,i+2],ok:i%2==0});var s=JSON.stringify(o);var p=JSON.parse(s);p.length+':'+s.length+':'+p[4999].n", "5000:301960:nombre 4999" },
    { "regex", "", "var t='';for(var i=0;i<2000;i++)t+='usuario'+i+'@correo'+(i%13)+'.es; ';var m=t.match(/[a-z0-9]+@[a-z0-9]+\\.es/g);var r=t.replace(/correo(\\d+)/g,'c$1');m.length+':'+r.length", "2000:37350" },
    { "recursion", "", "function fib(n){return n<2?n:fib(n-1)+fib(n-2)}fib(24)", "46368" },
    { "cierres", "", "function mk(k){return function(x){return x+k}}var fs=[];for(var i=0;i<1000;i++)fs.push(mk(i));var s=0;for(var j=0;j<200;j++)for(var i=0;i<1000;i++)s=fs[i](s*3)%100003;s", "17458" },
    { "clases_es6", "", "class A{constructor(v){this.v=v}get d(){return this.v*2}m(){return this.d+1}}class B extends A{m(){return super.m()+1}}let s=0;for(let i=0;i<100000;i++){s+=new B(i).m()}s", "10000100000" },
    { "map_set", "", "var m=new Map(),st=new Set();for(var i=0;i<50000;i++){m.set('k'+i,i);st.add(i%1000)}var s=0;m.forEach(function(v){s+=v});s+':'+st.size", "1249975000:1000" },
    { "lodash", "lodash.js", "var d=_.range(20000).map(function(i){return {g:i%17,v:i}});var g=_.groupBy(d,'g');var s=_.sumBy(_.values(g)[3],'v');_.keys(g).length+':'+s+':'+_.chunk(_.range(100),7).length", "17:11768823:15" },
    { "marked", "marked.js", "var md='';for(var i=0;i<300;i++)md+='# Titulo '+i+'\\n\\nTexto con **negrita** y [enlace](http://x/'+i+') y `codigo`.\\n\\n- uno\\n- dos\\n\\n';var h=marked.parse(md);h.length", "47180" },
    { "dom_crear", "", "var ul=document.createElement('ul');document.body.appendChild(ul);for(var i=0;i<3000;i++){var li=document.createElement('li');li.className='e'+(i%5);li.textContent='elemento '+i;ul.appendChild(li)}document.querySelectorAll('li.e3').length+':'+ul.children.length", "600:3000" },
    { "dom_innerHTML", "", "var h='';for(var i=0;i<2000;i++)h+='<div class=\"c\"><span>'+i+'</span><a href=\"#'+i+'\">enlace</a></div>';document.body.innerHTML=h;document.getElementsByTagName('a').length+':'+document.querySelector('div:nth-child(500) span').textContent", "2000:499" },
    { "jquery", "jquery.js", "for(var i=0;i<500;i++)$('body').append('<p class=\"q\">p'+i+'</p>');$('p.q').addClass('r').filter(':odd').remove();$('p.r').length", "250" },
    { "react", "react.js,react-dom.js", "var h=React.createElement;var ok;function L(p){return h('ul',null,p.it.map(function(x){return h('li',{key:x},'fila '+x)}))}var d=document.createElement('div');document.body.appendChild(d);var r=ReactDOM.createRoot(d);var it=[];for(var i=0;i<1000;i++)it.push(i);ReactDOM.flushSync(function(){r.render(h(L,{it:it}))});it.reverse();ReactDOM.flushSync(function(){r.render(h(L,{it:it}))});d.querySelectorAll('li').length+':'+d.querySelector('li').textContent", "1000:fila 999" },
    { "vue", "vue.js", "var d=document.createElement('div');d.id='app';document.body.appendChild(d);var app=Vue.createApp({data:function(){var a=[];for(var i=0;i<800;i++)a.push({id:i,t:'tarea '+i});return {a:a}},template:'<ul><li v-for=\"x in a\" :key=\"x.id\" :class=\"{par:x.id%2==0}\">{{x.t}}</li></ul>'});app.mount('#app');d.querySelectorAll('li.par').length", "400" },
};
static const char *LIBS_CARGA[] = { "react.js", "vue.js", "jquery.js", "lodash.js", "chart.js", "marked.js", "bootstrap.js", "alpine.js", 0 };

static int carga_lib(struct wjs *j, const char *nombre, uint64_t *us)
{
    char ruta[256]; snprintf(ruta, sizeof ruta, "%s%s", DIR_LIB, nombre);
    uint32_t n; char *src = lee(ruta, &n); if (!src) { fprintf(stderr, "falta %s (sh tools/banco_web/prepara.sh)\n", ruta); return -1; }
    uint64_t t0 = ahora_us(); int rc = wjs_eval(j, src, n, nombre); if (us) *us = ahora_us() - t0;
    free(src); return rc;
}
static struct wjs *pagina(struct wdoc **dp)
{
    static struct wjs_host h; h.log = jlog; h.dirty = dirty; h.url = "https://example.org/";
    const char *html = "<!doctype html><html><head></head><body></body></html>";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html)); *dp = d;
    struct wcss *c = wc_new(d); wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); d->sheets = c;   /* como web_page */
    return wjs_new(d, &h);
}
int main(int argc, char **argv)
{
    g_ju16_off = 0; g_jbin_off = 0;
    int rep = 3; const char *solo = 0, *guarda = 0, *compara = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rep") && i + 1 < argc) rep = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--solo") && i + 1 < argc) solo = argv[++i];
        else if (!strcmp(argv[i], "--guarda") && i + 1 < argc) guarda = argv[++i];
        else if (!strcmp(argv[i], "--compara") && i + 1 < argc) compara = argv[++i];
        else if (!strcmp(argv[i], "-v")) g_ver = 1;
    }
    char nombres[64][32]; double ms[64]; int nn = 0, errores = 0;
    /* cargar bibliotecas: analizar + ejecutar cada una en una pagina nueva */
    for (int k = 0; LIBS_CARGA[k]; k++) {
        char nm[48]; snprintf(nm, sizeof nm, "carga_%s", LIBS_CARGA[k]); char *pt = strrchr(nm, '.'); if (pt) *pt = 0;
        if (solo && !strstr(nm, solo)) continue;
        uint64_t mejor = ~0ull;
        for (int r = 0; r < rep; r++) {
            struct wdoc *d; struct wjs *j = pagina(&d); uint64_t us = 0;
            if (carga_lib(j, LIBS_CARGA[k], &us) != 0) { errores++; printf("%-22s ERROR al cargar\n", nm); wjs_free(j); wd_free(d); break; }
            if (us < mejor) mejor = us;
            wjs_free(j); wd_free(d);
        }
        snprintf(nombres[nn], 32, "%s", nm); ms[nn++] = mejor / 1000.0;
    }
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) {
        if (solo && !strstr(T[k].nombre, solo)) continue;
        uint64_t mejor = ~0ull; int mal = 0;
        for (int r = 0; r < rep && !mal; r++) {
            struct wdoc *d; struct wjs *j = pagina(&d);
            char libs[200]; snprintf(libs, sizeof libs, "%s", T[k].libs);
            for (char *l = strtok(libs, ","); l; l = strtok(0, ",")) if (carga_lib(j, l, 0) != 0) mal = 1;
            static char out[4096]; out[0] = 0;
            uint64_t t0 = ahora_us(); int rc = wjs_eval_str(j, T[k].src, out, sizeof out); uint64_t us = ahora_us() - t0;
            if (rc != 0 || strcmp(out, T[k].esperado)) { printf("%-22s ERROR: esperado [%s] obtenido [%.200s]\n", T[k].nombre, T[k].esperado, out); mal = 1; }
            if (us < mejor) mejor = us;
            wjs_free(j); wd_free(d);
        }
        if (mal) { errores++; continue; }
        snprintf(nombres[nn], 32, "%s", T[k].nombre); ms[nn++] = mejor / 1000.0;
    }
    /* comparar con una medida guardada */
    double antes[64]; int hay[64]; memset(hay, 0, sizeof hay);
    if (compara) { FILE *f = fopen(compara, "r"); char nm[64]; double v; if (f) { while (fscanf(f, "%63s %lf", nm, &v) == 2) for (int i = 0; i < nn; i++) if (!strcmp(nm, nombres[i])) { antes[i] = v; hay[i] = 1; } fclose(f); } }
    double tot = 0, tot_antes = 0; int todos = 1;
    for (int i = 0; i < nn; i++) {
        tot += ms[i];
        if (hay[i]) { tot_antes += antes[i]; printf("%-22s %9.1f ms   antes %9.1f   x%.2f\n", nombres[i], ms[i], antes[i], antes[i] / (ms[i] > 0.01 ? ms[i] : 0.01)); }
        else { todos = 0; printf("%-22s %9.1f ms\n", nombres[i], ms[i]); }
    }
    if (compara && todos) printf("TOTAL                  %9.1f ms   antes %9.1f   x%.2f\n", tot, tot_antes, tot_antes / tot);
    else printf("TOTAL                  %9.1f ms\n", tot);
    if (guarda) { FILE *f = fopen(guarda, "w"); if (f) { for (int i = 0; i < nn; i++) fprintf(f, "%s %.3f\n", nombres[i], ms[i]); fclose(f); } }
    if (errores) { printf("banco_js_843: %d tareas con ERROR\n", errores); return 1; }
    return 0;
}
