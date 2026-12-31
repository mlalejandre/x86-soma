/* SOMA_1333_DESGASTE (incluido en motor.c): BANCO_DESGASTE=pasos[,semilla]: uso al azar y seguido de las mismas pestanas, como una persona con prisa: ir a otra web a medio cargar,
 * atras, adelante, recargar, clics, rueda, teclas, cambiar el tamano, abrir pestanas por detras, cambiar a ellas, cerrarlas y cortar scripts. BANCO_SITIOS=archivo: renglones
 * "direccion carpeta" (la carpeta, grabada con BANCO_GRABA; sin ella, de la red). Dice cada accion (para repetirla: la semilla) y la memoria cada veinte pasos; con ASan se ve
 * lo que se usa ya soltado. tools/banco_web/desgaste.py lo lanza y mira si la memoria crece. */
#include <malloc.h>
struct dg_sitio { char u[900], c[600]; };
static struct dg_sitio *dg_s; static int dg_ns;
static long dg_mem(void) { struct mallinfo2 m = mallinfo2(); return (long)((m.uordblks + m.hblkhd) >> 20); }
static long dg_rss(void) { long a = 0, b = 0; FILE *f = fopen("/proc/self/statm", "r"); if (f) { if (fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; fclose(f); } return b >> 8; }
static void dg_ir(struct wpage *p, int i, int fondo, uint32_t id)
{
    if (dg_s[i].c[0]) setenv("BANCO_REPITE", dg_s[i].c, 1); else unsetenv("BANCO_REPITE");
    if (fondo) (void)wp_abre_fondo(p, id, dg_s[i].u, 0); else { p->stop = 0; wp_navigate(p, dg_s[i].u, WPN_NORMAL); }
}
static void desgaste(int w, int h)
{
    const char *e = getenv("BANCO_DESGASTE"), *c = strchr(e, ','), *f = getenv("BANCO_SITIOS"); int pasos = atoi(e); unsigned sem = c ? (unsigned)atoi(c + 1) : (unsigned)time(0);
    FILE *a = f ? fopen(f, "r") : 0; char l[1600]; if (!a) { fprintf(stderr, "desgaste: falta BANCO_SITIOS\n"); return; }
    dg_s = calloc(400, sizeof *dg_s); while (dg_ns < 400 && fgets(l, sizeof l, a)) { if (sscanf(l, "%899s %599s", dg_s[dg_ns].u, dg_s[dg_ns].c) >= 1 && dg_s[dg_ns].u[0] != '#') dg_ns++; } fclose(a);
    if (!dg_ns) return;
    printf("DESGASTE %d pasos, semilla %u, %d sitios\n", pasos, sem, dg_ns); srand(sem);
    if (c && strstr(c, ",orden")) {                                      /* ...,orden: solo ir a cada sitio, uno detras de otro; ...,orden,vuelve: con el primero abierto en otra pestana, que al final se mira */
        const int vuelve = strstr(c, ",vuelve") != 0; if (vuelve) { P->id = 1; dg_ir(P, 0, 1, 90); corre(1200); }
        for (int i = 0; i < pasos; i++) { printf("%4d ir %s\n", i, dg_s[i % dg_ns].u); fflush(stdout); dg_ir(P, i % dg_ns, 0, 0); corre(1500); consola(); }
        if (vuelve) { int viva = 0; char o[200]; o[0] = 0; struct wpage *n = wp_pag_ve(90, P->vw, P->vh, &viva); if (n) { P = n; wp_firma_olvida(); corre(1500); wp_eval_js(P, "typeof mide=='function'?mide():'sin mide'", o, sizeof o); } printf("VUELVE %s\n", n ? o : "no esta"); }
        printf("DESGASTE FIN: %ld MB pedidos y %ld en uso\n", dg_mem(), dg_rss()); return;
    }
    uint32_t ids[8]; int nid = 1; uint32_t sig = 2; P->id = 1; ids[0] = 1; static const char *const TX[] = { "hola", "a", "{Tab}", "{Enter}", "{Back}", "{Down}", "{Up}", "{S+Tab}", "zapatillas rojas", "{End}", "{Home}", "{C+a}" };
    for (int i = 0; i < pasos; i++) {
        const int r = rand() % 100, x = rand() % w, y = rand() % h, s = rand() % dg_ns; char q[200]; q[0] = 0;
        const int z = rand() % 100;                                       /* SOMA_1339: ampliar y reducir con los dedos (a trozos, como llega), el zoom de Ctrl +, y scripts que miden y desplazan */
        if (z < 9) { static uint32_t serie = 1; const int fin = rand() % 3 ? 100 + rand() % 401 : 100, de = wp_pinza_pc, n = 1 + rand() % 6; printf("%4d pinza de %d a %d en %d,%d (%d trozos)\n", i, de, fin, x, y, n); fflush(stdout);
            if (P->lay) wp_ancla(P, x % P->vw, y % P->vh, ++serie);
            for (int k = 1; k <= n; k++) { wp_zoom(P, 0, de + (fin - de) * k / n, 4, x % P->vw + k * 7, y % P->vh); if (rand() % 3) corre((uint64_t)(rand() % 40)); int ax, ay; (void)wp_ancla_donde(P, &ax, &ay); } }
        else if (z < 12) { static const int ZB[] = { 100, 100, 50, 80, 110, 150, 200, 300 }; const int b = ZB[rand() % 8]; printf("%4d zoom de la pagina %d\n", i, b); fflush(stdout); wp_zoom(P, b, 0, 0, 0, 0); }
        else if (z < 17) { static const char *const JM[] = { "var e=document.querySelectorAll('*'),n=0;for(var i=0;i<e.length&&i<400;i++){var r=e[i].getBoundingClientRect(),c=getComputedStyle(e[i]);n+=r.width+e[i].offsetTop+parseFloat(c.width||0)+c.transform.length+e[i].scrollHeight}n", "scrollTo(0,1e9);scrollY", "scrollTo(0,scrollY/2);scrollY",
                "var e=document.querySelectorAll('a,button,img');if(e.length)e[Math.floor(e.length/2)].scrollIntoView({block:'center'});scrollY", "var o='';for(var i=0;i<30;i++){var e=document.elementFromPoint(i*40,i*25);o+=e?e.tagName:'-'}o", "[].forEach.call(document.querySelectorAll('div,ul'),function(e){if(e.scrollHeight>e.clientHeight+5)e.scrollTop+=40});0", "var v=visualViewport;[v.scale,v.pageTop,v.offsetTop].join()" };
            const char *j = JM[rand() % (int)(sizeof JM / sizeof JM[0])]; char o[64]; printf("%4d mide: %.60s\n", i, j); fflush(stdout); wp_eval_js(P, j, o, sizeof o); }
        if (r < 16) { snprintf(q, sizeof q, "ir %s", dg_s[s].u); printf("%4d %s\n", i, q); fflush(stdout); dg_ir(P, s, 0, 0); }
        else if (r < 23) { const int d = rand() % 3 ? -1 : 1; printf("%4d historial %d\n", i, d); fflush(stdout); P->stop = 0; wp_history_go(P, d); }
        else if (r < 26) { printf("%4d recarga\n", i); fflush(stdout); P->stop = 0; if (P->url[0]) { char u[4096]; snprintf(u, sizeof u, "%s", P->url); wp_navigate(P, u, WPN_RELOAD); } }
        else if (r < 46) { printf("%4d clic %d,%d\n", i, x, y); fflush(stdout); if (P->lay) { (void)wp_raton(P, 0, x, y, 0, 0, 0); wp_mouse_click(P, x, y, 1, 0, rand() % 9 == 0); } }
        else if (r < 52) { printf("%4d raton %d,%d\n", i, x, y); fflush(stdout); if (P->lay) for (int k = 0; k < 6; k++) (void)wp_raton(P, 0, (x + k * 37) % w, (y + k * 23) % h, 0, 0, 0); }
        else if (r < 60) { int m = wp_doc_height(P) - P->vh; if (m < 0) m = 0; const int sy = rand() % 4 ? (m ? rand() % (m + 1) : 0) : 0; printf("%4d baja a %d de %d\n", i, sy, m); fflush(stdout); P->sy = sy; if (P->lay && rand() % 2) (void)wp_rueda(P, x, y, 0, rand() % 600 - 300, 0); }
        else if (r < 67) { const char *t = TX[rand() % (int)(sizeof TX / sizeof TX[0])]; printf("%4d teclas %s\n", i, t); fflush(stdout); if (P->lay) teclas(t); }
        else if (r < 71) { const int nw = 500 + rand() % (w - 499), nh = 400 + rand() % (h - 399); printf("%4d tamano %dx%d\n", i, nw, nh); fflush(stdout); wp_set_viewport(P, nw, nh); }
        else if (r < 79) { if (nid < 8) { printf("%4d pestana %u por detras: %s\n", i, sig, dg_s[s].u); fflush(stdout); dg_ir(P, s, 1, sig); if (wp_pag_id(sig)) ids[nid++] = sig; sig++; } }
        else if (r < 88) { const uint32_t id = ids[rand() % nid]; int viva = 0; printf("%4d ver la pestana %u\n", i, id); fflush(stdout); if (id != P->id) { P->dd_sel = 0; if (rand() % 2) { js_corta = 1; P->stop = 1; } struct wpage *n = wp_pag_ve(id, P->vw, P->vh, &viva); if (n) { P = n; wp_firma_olvida(); if (!viva && !P->doc) dg_ir(P, s, 0, 0); } } }
        else if (r < 93) { if (nid > 1) { const int k = rand() % nid; struct wpage *n = wp_pag_id(ids[k]); printf("%4d cierra la pestana %u%s\n", i, ids[k], n == P ? " (la que se ve)" : ""); fflush(stdout);
            if (n == P) { int viva = 0, o = (k + 1) % nid; struct wpage *m = wp_pag_ve(ids[o], P->vw, P->vh, &viva); if (!m || m == P) continue; P = m; wp_firma_olvida(); }
            if (n) wp_free(n); ids[k] = ids[--nid]; } }
        else if (r < 97) { printf("%4d corta\n", i); fflush(stdout); js_corta = 1; P->stop = 1; }
        else { static const char *const JS[] = { "document.body&&(document.body.innerHTML='<p>vacia</p>')", "location.reload()", "history.back()", "window.open(location.href)", "document.documentElement.remove()", "for(var i=0;i<2e7;i++);", "document.querySelectorAll('*').forEach(function(e){e.style.display=e.style.display?'':'none'})", "window.close()" };
            const char *j = JS[rand() % (int)(sizeof JS / sizeof JS[0])]; char o[64]; printf("%4d js %s\n", i, j); fflush(stdout); wp_eval_js(P, j, o, sizeof o); }
        static const int ESPERA[] = { 0, 0, 15, 40, 120, 300, 700, 1500 }; corre((uint64_t)ESPERA[rand() % 8]);
        { struct wpage *v[24]; int n = wp_pags(v, 24), esta = 0; for (int k = 0; k < n; k++) esta |= v[k] == P; if (!esta) { printf("DESGASTE MAL: la pestana que se ve no esta en la lista (paso %d)\n", i); return; }
          for (int k = 0; k < nid; k++) if (!wp_pag_id(ids[k])) { ids[k--] = ids[--nid]; }                      /* la cerro la pagina (window.close) o se desalojo */
          if (!nid) { ids[nid++] = P->id; } }
        if (i % 20 == 19) { struct wpage *v[24]; printf("MEM %4d: %ld MB pedidos, %ld en uso, %d pestanas\n", i + 1, dg_mem(), dg_rss(), wp_pags(v, 24)); fflush(stdout); }
    }
    /* todo cerrado menos una en blanco: lo que quede es lo que no se devuelve */
    { struct wpage *v[24]; int n = wp_pags(v, 24); for (int k = 0; k < n; k++) if (v[k] != P) wp_free(v[k]); P->stop = 0; wp_navigate(P, "about:blank", WPN_NORMAL); corre(300); malloc_trim(0); printf("DESGASTE FIN: %ld MB pedidos y %ld en uso con todo cerrado\n", dg_mem(), dg_rss()); qd_vuelca(); }
}
