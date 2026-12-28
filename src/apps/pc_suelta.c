/* SOMA_1218_PC_ASPECTO: ver pc_suelta.h. El trabajo lo hace el motor de copias de SOMA (fop.h): carpetas enteras, por trozos y sin dejar nada a medias; si ya
 * hay algo con ese nombre, se quedan los dos. */
#include "pc_suelta.h"
#include "pc_comparte.h"
#include "fop.h"
#include "fop_soma.h"
#include "unidades.h"
#include "arc.h"
#include "pc_unidad.h"
#include "mem.h"
#include "thread.h"

#define MAX_F 256
struct trabajo { const char *madre, *carpeta, *uno, *varios; struct fop_ops o; struct fop_trabajo t; const char *f[MAX_F]; void (*fin)(const char *, int); char msg[200]; char r[]; };
static volatile int g_en;
static int ambos(struct fop_trabajo *t, const char *ruta, int es_dir) { (void)t; (void)ruta; (void)es_dir; return FOP_D_AMBOS | FOP_D_TODOS; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (d[n]) n++; while (*s && n + 1 < cap) d[n++] = *s++; d[n] = 0; }
static void num(char *d, uint32_t v, uint32_t cap) { char b[12]; int i = 11; b[i] = 0; do b[--i] = (char)('0' + v % 10); while (v /= 10); cat(d, b + i, cap); }
static void hilo(void *a)
{
    struct trabajo *j = (struct trabajo *)a; int mal = 0;
    (void)unid_mkdir(j->madre, 0); (void)unid_mkdir(j->carpeta, 0);
    if (fop_soma_abre(&j->o)) { mal = 1; cat(j->msg, "No hay memoria para copiar.", sizeof j->msg); }
    else {
        j->t.o = &j->o; j->t.modo = FOP_COPIAR; j->t.fuentes = j->f; j->t.destino = j->carpeta; j->t.pregunta = ambos; int r = fop_haz(&j->t);
        if (r) { mal = 1; cat(j->msg, j->t.error[0] ? j->t.error : "No se pudo copiar.", sizeof j->msg); }
        else { num(j->msg, j->t.arch_hechos, sizeof j->msg); cat(j->msg, j->t.arch_hechos == 1 ? j->uno : j->varios, sizeof j->msg); }
        fop_soma_cierra(&j->o);
    }
    j->fin(j->msg, mal); kfree(j); __atomic_store_n(&g_en, 0, __ATOMIC_RELEASE);
}
int pcx_recibe(const char *rutas, uint32_t n, void (*fin)(const char *, int)) { return pcx_recibe_en(rutas, n, "/usuario/SOMA PC", PCS_CARPETA, " archivo copiado. DOS lo ve en S:", " archivos copiados. DOS los ve en S:", fin); }
static int empieza(const char *rutas, uint32_t n, void (*fin)(const char *, int), void (*h)(void *), const char *madre, const char *carpeta, const char *uno, const char *varios)
{
    if (!rutas || !n || __atomic_exchange_n(&g_en, 1, __ATOMIC_ACQ_REL)) return -1;
    struct trabajo *j = (struct trabajo *)kmalloc(sizeof *j + n + 1); if (!j) { g_en = 0; return -1; }
    memset(j, 0, sizeof *j); memcpy(j->r, rutas, n); j->r[n] = 0; j->fin = fin; j->madre = madre; j->carpeta = carpeta; j->uno = uno; j->varios = varios;
    for (uint32_t i = 0; i < n && j->t.nf < MAX_F; ) { j->f[j->t.nf++] = j->r + i; while (i < n && j->r[i] != '\n') i++; if (i < n) j->r[i++] = 0; }
    while (j->t.nf && !*j->f[j->t.nf - 1]) j->t.nf--;
    if (!j->t.nf || !thread_create("somapc-copia", h, j)) { kfree(j); g_en = 0; return -1; }
    return 0;
}
int pcx_recibe_en(const char *rutas, uint32_t n, const char *madre, const char *carpeta, const char *uno, const char *varios, void (*fin)(const char *, int)) { return empieza(rutas, n, fin, hilo, madre, carpeta, uno, varios); }
/* ---------------------------------------------------------------- SOMA_1281_INSTALAR: juegos */
#define JUEGOS PCU_RUTA "/JUEGOS"
static const char *base(const char *r) { const char *b = r; for (; *r; r++) if (*r == '/') b = r + 1; return b; }
static int acaba(const char *r, const char *e) { uint32_t n = 0, k = 0; while (r[n]) n++; while (e[k]) k++; if (k > n) return 0; for (uint32_t i = 0; i < k; i++) if ((r[n - k + i] | 32) != e[i]) return 0; return 1; }
/* JUEGOS/nombre, sin la extension si la lleva, y libre */
static void sitio(char *o, uint32_t cap, const char *nombre, uint32_t nn, int ext)
{
    char t[ARC_RUTA]; t[0] = 0; cat(t, JUEGOS "/", sizeof t); uint32_t p = 0; while (t[p]) p++;
    if (ext) for (uint32_t i = nn; i-- > 1; ) if (nombre[i] == '.') { nn = i; break; }
    for (uint32_t i = 0; i < nn && i < 60 && p + 1 < sizeof t; i++) t[p++] = nombre[i];
    t[p] = 0; arc_libre(t, o, cap);
}
/* si todo lo de dentro esta en una sola carpeta, cual es (con su barra): esa no se repite */
static uint32_t una_carpeta(const struct arc_lista *l)
{
    if (!l->n) return 0;
    const char *a = l->nombres + l->e[0].nombre; uint32_t k = 0; while (a[k] && a[k] != '/') k++;
    if (!a[k] || !k) return 0;
    k++; for (uint32_t i = 1; i < l->n; i++) { const char *b = l->nombres + l->e[i].nombre; for (uint32_t j = 0; j < k; j++) if (a[j] != b[j]) return 0; }
    return k;
}
static int uno_mas(struct trabajo *j, const char *r)
{
    uint64_t t = 0; int dir = 0; const char *b = base(r); uint32_t nb = 0; while (b[nb]) nb++;
    static char dest[ARC_RUTA], quita[ARC_RUTA]; (void)arc_existe(r, &dir);
    if (!dir && arc_es_comprimido(b)) {
        static struct arc_abierto a; static struct arc_prog p; memset(&a, 0, sizeof a); memset(&p, 0, sizeof p); j->msg[0] = 0;
        if (arc_abre(r, &a, &p, j->msg, sizeof j->msg)) { if (!j->msg[0]) cat(j->msg, "Ese archivo comprimido no se puede abrir.", sizeof j->msg); return -1; }
        uint32_t k = una_carpeta(&a.l); quita[0] = 0; if (k && k < sizeof quita) { memcpy(quita, a.l.nombres + a.l.e[0].nombre, k); quita[k - 1] = 0; }
        if (quita[0]) sitio(dest, sizeof dest, quita, k - 1, 0); else sitio(dest, sizeof dest, b, nb, 1);
        int e = a.l.cifradas ? -1 : arc_extrae(&a, 0, quita[0] ? quita : 0, dest, 0, ARC_X_SOBRESCRIBE, &p, j->msg, sizeof j->msg);
        if (a.l.cifradas) cat(j->msg, "Ese comprimido lleva contrase\303\261a: \303\241brelo con el Compresor.", sizeof j->msg); else if (e && !j->msg[0]) cat(j->msg, p.aviso[0] ? p.aviso : "No se pudo descomprimir.", sizeof j->msg);
        arc_cierra(&a); return e ? -1 : 0;
    }
    if (!dir && !acaba(b, ".exe") && !acaba(b, ".com") && !acaba(b, ".bat")) { cat(j->msg, "Eso no es un juego: suelta su carpeta, su .zip o su .exe.", sizeof j->msg); return -1; }
    (void)t; const char *de[1] = { r }; const char *a = JUEGOS;
    if (!dir) { sitio(dest, sizeof dest, b, nb, 1); (void)unid_mkdir(dest, 0); a = dest; }
    memset(&j->t, 0, sizeof j->t); j->t.o = &j->o; j->t.modo = FOP_COPIAR; j->t.fuentes = de; j->t.nf = 1; j->t.destino = a; j->t.pregunta = ambos;
    if (fop_haz(&j->t)) { cat(j->msg, j->t.error[0] ? j->t.error : "No se pudo copiar.", sizeof j->msg); return -1; }
    return 0;
}
static void hilo_juego(void *x)
{
    struct trabajo *j = (struct trabajo *)x; int mal = 0; uint32_t n = 0, nf = j->t.nf;
    (void)unid_mkdir(JUEGOS, 0);
    if (fop_soma_abre(&j->o)) { mal = 1; cat(j->msg, "No hay memoria para copiar.", sizeof j->msg); }
    else { for (uint32_t i = 0; i < nf && !mal; i++) { if (uno_mas(j, j->f[i])) mal = 1; else n++; } fop_soma_cierra(&j->o); }
    if (!mal) { j->msg[0] = 0; if (n > 1) { num(j->msg, n, sizeof j->msg); cat(j->msg, " juegos a\303\261adidos.", sizeof j->msg); } else cat(j->msg, "Juego a\303\261adido.", sizeof j->msg); }
    j->fin(j->msg, mal); kfree(j); __atomic_store_n(&g_en, 0, __ATOMIC_RELEASE);
}
int pcx_juego(const char *rutas, uint32_t n, void (*fin)(const char *, int)) { return empieza(rutas, n, fin, hilo_juego, 0, 0, 0, 0); }
/* SOMA_1294_QUITAR_JUEGOS */
static void hilo_borra(void *x)
{
    struct trabajo *j = (struct trabajo *)x; char r[80]; const char *c = j->f[0]; int mal = !c[0] || c[0] == '.'; r[0] = 0; for (uint32_t i = 0; c[i]; i++) if (c[i] == '/' || c[i] == '\\' || i > 12) mal = 1;
    if (!mal) { cat(r, JUEGOS "/", sizeof r); cat(r, c, sizeof r); mal = unid_borrar_rec(r, 0) != 0; }
    cat(j->msg, mal ? "No se pudo borrar entero: mira su carpeta en Archivos, en SOMA PC (C:)." : "Juego borrado de C:.", sizeof j->msg); j->fin(j->msg, mal); kfree(j); __atomic_store_n(&g_en, 0, __ATOMIC_RELEASE);
}
int pcx_borra(const char *corto, void (*fin)(const char *, int)) { uint32_t n = 0; while (corto[n]) n++; return empieza(corto, n, fin, hilo_borra, 0, 0, 0, 0); }
