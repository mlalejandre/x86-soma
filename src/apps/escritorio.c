/* SOMA_771_ESCRITORIO: los archivos del escritorio y ordenarlos (ver escritorio.h). */
#include "escritorio.h"
#include "esc_orden.h"
#include "fop.h"
#include "fop_soma.h"
#include "fm.h"
#include "mem.h"
#include "thread.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cp(char *d, const char *s, uint32_t max) { uint32_t i = 0; if (!max) return; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static void ap(char *d, const char *s, uint32_t max) { uint32_t l = sl(d); if (l < max) cp(d + l, s, max - l); }
static void apn(char *d, uint32_t v, uint32_t max) { char t[12]; int k = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); char u[12]; int j = 0; while (k) u[j++] = t[--k]; u[j] = 0; ap(d, u, max); }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* ---- la lista (solo desde el escritorio) ---- */
static struct esc_item *g_items;
static int g_n;
static struct fop_ops g_lo; static int g_lo_ok;      /* las operaciones para listar (las del hilo son otras) */
static uint32_t g_firma;                             /* para saber si ha cambiado */

int esc_n(void) { return g_n; }
const struct esc_item *esc_item(int i) { return i >= 0 && i < g_n ? &g_items[i] : 0; }
void esc_ruta(int i, char *out, uint32_t max) { cp(out, ESC_DIR "/", max); if (i >= 0 && i < g_n) ap(out, g_items[i].nombre, max); }

/* los nombres, ordenados: carpetas primero y luego por nombre (sin mayusculas) */
static int menor(const struct esc_item *a, const struct esc_item *b)
{
    if (a->es_dir != b->es_dir) return a->es_dir > b->es_dir;
    const char *x = a->nombre, *y = b->nombre;
    for (;; x++, y++) {
        char p = (char)(*x >= 'A' && *x <= 'Z' ? *x + 32 : *x), q = (char)(*y >= 'A' && *y <= 'Z' ? *y + 32 : *y);
        if (p != q || !p) return (unsigned char)p < (unsigned char)q;
    }
}
int esc_recarga(void)
{
    if (!g_lo_ok) { if (fop_soma_abre(&g_lo)) return 0; g_lo_ok = 1; }
    if (!g_items) { g_items = (struct esc_item *)kmalloc(ESC_MAX * sizeof *g_items); if (!g_items) return 0; }
    static char nombres[8192];
    int r = g_lo.lista(g_lo.ctx, ESC_DIR, nombres, sizeof nombres);
    int n = 0; uint32_t firma = 2166136261u;
    if (r > 0 && r <= (int)sizeof nombres) {
        for (int p = 0; p < r && n < ESC_MAX; ) {
            const char *nm = nombres + p;
            p += (int)sl(nm) + 1;
            if (!nm[0] || nm[0] == '.') continue;                      /* los ocultos no salen */
            char ruta[600]; cp(ruta, ESC_DIR "/", sizeof ruta); ap(ruta, nm, sizeof ruta);
            uint64_t t = 0; int d = 0;
            if (g_lo.info(g_lo.ctx, ruta, &t, &d)) continue;
            struct esc_item it; cp(it.nombre, nm, sizeof it.nombre); it.es_dir = (uint8_t)d; it.tam = t;
            int k = n;                                                 /* insercion ordenada */
            while (k > 0 && menor(&it, &g_items[k - 1])) { g_items[k] = g_items[k - 1]; k--; }
            g_items[k] = it; n++;
            for (const char *s = nm; *s; ++s) firma = (firma ^ (uint8_t)*s) * 16777619u;
            firma = (firma ^ (uint32_t)d ^ (uint32_t)t) * 16777619u;
        }
    }
    firma ^= (uint32_t)n;
    int cambia = firma != g_firma || n != g_n;
    g_n = n; g_firma = firma;
    return cambia;
}

/* ---- los trabajos ---- */
struct esc_job {
    volatile int estado;                 /* 0 libre, 1 trabajando, 2 acabado (lo recoge esc_resultado) */
    int tipo;                            /* 0 recibir, 1 ordenar */
    int copia;
    char *lista; uint32_t n;             /* rutas o nombres, uno por linea */
    struct fop_ops o;
    struct fop_trabajo t;
    volatile uint32_t hechos, total;
    char msg[200];
    char nombres[4096];                  /* recibidos (para preguntar) */
};
static struct esc_job *J;

int esc_ocupado(void) { return J && J->estado == 1; }

static int siempre_ambos(struct fop_trabajo *t, const char *ruta, int es_dir) { (void)t; (void)ruta; (void)es_dir; return FOP_D_AMBOS | FOP_D_TODOS; }

/* las carpetas que falten hasta `ruta` */
static void crea_carpetas(struct fop_ops *o, const char *ruta)
{
    char p[600]; cp(p, ruta, sizeof p);
    uint32_t l = sl(p);
    for (uint32_t i = 1; i <= l; ++i) {
        if (p[i] != '/' && p[i] != 0) continue;
        char c = p[i]; p[i] = 0;
        uint64_t t; int d;
        if (o->info(o->ctx, p, &t, &d) != 0) o->mkdir(o->ctx, p);
        p[i] = c;
    }
}
/* un trabajo del motor: de `fuentes` a `destino` */
static int mueve(struct fop_ops *o, int modo, const char *const *fuentes, int nf, const char *destino, char *error, uint32_t max_error)
{
    struct fop_trabajo *t = &J->t;
    uint8_t *z = (uint8_t *)t; for (uint32_t i = 0; i < sizeof *t; ++i) z[i] = 0;
    t->o = o; t->modo = modo; t->fuentes = fuentes; t->nf = nf; t->destino = destino; t->pregunta = siempre_ambos;
    t->politica = FOP_D_AMBOS;
    int r = fop_haz(t);
    if (r != FOP_BIEN && error && !error[0]) cp(error, t->error[0] ? t->error : "No se pudo", max_error);
    return r;
}

/* los nombres que hay ahora en el escritorio, uno tras otro con su '\0' */
static int lista_escritorio(struct fop_ops *o, char *out, uint32_t max)
{
    int r = o->lista(o->ctx, ESC_DIR, out, max);
    return r > 0 && r <= (int)max ? r : 0;
}
static int esta_en(const char *lista, int n, const char *nm)
{
    for (int p = 0; p < n; ) { if (igual(lista + p, nm)) return 1; p += (int)sl(lista + p) + 1; }
    return 0;
}

static void recibir(void)
{
    static char antes[8192], despues[8192];
    struct fop_ops *o = &J->o;
    crea_carpetas(o, ESC_DIR);
    int na = lista_escritorio(o, antes, sizeof antes);
    const char *fu[64]; int nf = 0;
    for (uint32_t i = 0; i < J->n && nf < 64; ) {                     /* las rutas (ya separadas por '\0') */
        if (J->lista[i]) { fu[nf++] = J->lista + i; i += sl(J->lista + i); } else i++;
    }
    J->total = (uint32_t)nf;
    char err[160]; err[0] = 0;
    int r = mueve(o, J->copia ? FOP_COPIAR : FOP_MOVER, fu, nf, ESC_DIR, err, sizeof err);
    int nd = lista_escritorio(o, despues, sizeof despues);
    uint32_t q = 0; int nuevos = 0; const char *uno = 0;
    J->nombres[0] = 0;
    for (int p = 0; p < nd; ) {
        const char *nm = despues + p; p += (int)sl(nm) + 1;
        if (!nm[0] || nm[0] == '.' || esta_en(antes, na, nm)) continue;
        if (q + sl(nm) + 2 >= sizeof J->nombres) break;
        cp(J->nombres + q, nm, sizeof J->nombres - q); q += sl(nm); J->nombres[q++] = '\n'; J->nombres[q] = 0;
        nuevos++; uno = nm;
    }
    J->msg[0] = 0;
    if (r != FOP_BIEN && !nuevos) { cp(J->msg, "No se pudo llevar al escritorio: ", sizeof J->msg); ap(J->msg, err, sizeof J->msg); }
    else if (nuevos == 1) { cp(J->msg, uno, sizeof J->msg); ap(J->msg, J->copia ? ": copiado al escritorio" : ": en el escritorio", sizeof J->msg); }
    else if (nuevos > 1) { apn(J->msg, (uint32_t)nuevos, sizeof J->msg); ap(J->msg, J->copia ? " copiados al escritorio" : " llevados al escritorio", sizeof J->msg); }
    fm_avisa_cambio("");                                          /* todas las ventanas de Archivos (el origen tambien cambia) */
}

static void ordenar(void)
{
    struct fop_ops *o = &J->o;
    static char todos[8192];
    const char *lista = J->lista; int n = (int)J->n;
    if (!lista || !n) { n = lista_escritorio(o, todos, sizeof todos); lista = todos; }
    int ok = 0, mal = 0, cuantos = 0; const char *ult_dest = 0, *uno = 0; int varios_dest = 0;
    char err[160]; err[0] = 0;
    for (int p = 0; p < n; ) {
        const char *nm = lista + p; p += (int)sl(nm) + 1;
        if (nm[0] && nm[0] != '.') cuantos++;
    }
    J->total = (uint32_t)cuantos;
    for (int p = 0; p < n; ) {
        const char *nm = lista + p; p += (int)sl(nm) + 1;
        if (!nm[0] || nm[0] == '.') continue;
        char ruta[600]; cp(ruta, ESC_DIR "/", sizeof ruta); ap(ruta, nm, sizeof ruta);
        uint64_t t = 0; int d = 0;
        if (o->info(o->ctx, ruta, &t, &d)) { J->hechos++; continue; }  /* ya no esta */
        const char *corto = 0, *dest = esc_destino(nm, d, &corto);
        if (dest[0] && !fop_soma_escribible(dest)) dest = ESC_OTROS, corto = "Descargas";   /* la carpeta de ROM puede no estar */
        crea_carpetas(o, dest);
        const char *fu[1] = { ruta };
        if (mueve(o, FOP_MOVER, fu, 1, dest, err, sizeof err) == FOP_BIEN) {
            ok++; if (ult_dest && !igual(ult_dest, corto)) varios_dest = 1; ult_dest = corto; uno = nm;
            fm_avisa_cambio(dest);
        } else mal++;
        J->hechos++;
    }
    J->msg[0] = 0;
    if (ok == 1) { cp(J->msg, uno, sizeof J->msg); ap(J->msg, " \342\206\222 ", sizeof J->msg); ap(J->msg, ult_dest, sizeof J->msg); }
    else if (ok > 1) {
        apn(J->msg, (uint32_t)ok, sizeof J->msg); ap(J->msg, " ordenados", sizeof J->msg);
        if (!varios_dest) { ap(J->msg, " en ", sizeof J->msg); ap(J->msg, ult_dest, sizeof J->msg); }
        else ap(J->msg, " en sus carpetas de Mi unidad", sizeof J->msg);
    }
    if (mal) { if (J->msg[0]) ap(J->msg, "; ", sizeof J->msg); apn(J->msg, (uint32_t)mal, sizeof J->msg); ap(J->msg, " no se pudieron mover", sizeof J->msg); }
    if (!ok && !mal) cp(J->msg, "No hay nada que ordenar en el escritorio", sizeof J->msg);
    fm_avisa_cambio("");                                          /* todas las ventanas de Archivos (el origen tambien cambia) */
}

static void hilo(void *arg)
{
    (void)arg;
    if (fop_soma_abre(&J->o)) cp(J->msg, "Memoria insuficiente", sizeof J->msg);
    else {
        if (J->tipo == 0) recibir(); else ordenar();
        fop_soma_cierra(&J->o);
    }
    if (J->lista) kfree(J->lista);
    J->lista = 0;
    J->estado = 2;
}

static int lanza(int tipo, const char *datos, uint32_t n, int copia)
{
    if (esc_ocupado()) return -1;
    if (!J) {
        J = (struct esc_job *)kmalloc(sizeof *J);
        if (!J) return -1;
        uint8_t *z = (uint8_t *)J; for (uint32_t i = 0; i < sizeof *J; ++i) z[i] = 0;
    }
    J->lista = 0; J->n = 0;
    if (datos && n) {
        J->lista = (char *)kmalloc(n + 1);
        if (!J->lista) return -1;
        for (uint32_t i = 0; i < n; ++i) J->lista[i] = datos[i] == '\n' || datos[i] == '\r' ? 0 : datos[i];
        J->lista[n] = 0; J->n = n + 1;
    }
    J->tipo = tipo; J->copia = copia; J->hechos = 0; J->total = 0; J->msg[0] = 0; J->nombres[0] = 0;
    J->estado = 1;
    if (!thread_create("escritorio", hilo, 0)) hilo(0);
    return 0;
}
int esc_recibe(const char *rutas, uint32_t n, int copia) { return rutas && n ? lanza(0, rutas, n, copia) : -1; }
int esc_ordena(const char *nombres) { return lanza(1, nombres, nombres ? sl(nombres) : 0, 0); }

int esc_resultado(char *msg, uint32_t max_msg, char *nombres, uint32_t max_nombres)
{
    if (!J || J->estado != 2) return 0;
    cp(msg, J->msg, max_msg);
    if (nombres) cp(nombres, J->tipo == 0 ? J->nombres : "", max_nombres);
    J->estado = 0;
    return 1;
}
void esc_progreso(char *out, uint32_t max)
{
    out[0] = 0;
    if (!esc_ocupado()) return;
    cp(out, J->tipo == 0 ? (J->copia ? "Copiando al escritorio" : "Llevando al escritorio") : "Ordenando el escritorio", max);
    if (J->tipo == 1 && J->total > 1) { ap(out, " (", max); apn(out, J->hechos, max); ap(out, " de ", max); apn(out, J->total, max); ap(out, ")", max); }
    else if (J->tipo == 0 && J->t.arch_tot > 1) { ap(out, " (", max); apn(out, J->t.arch_hechos, max); ap(out, " de ", max); apn(out, J->t.arch_tot, max); ap(out, ")", max); }
    ap(out, "...", max);
}

int esc_acepta_rutas(const char *rutas, uint32_t n)
{
    static const char D[] = ESC_DIR;
    const uint32_t ld = sizeof D - 1;
    for (uint32_t i = 0; i < n; ) {
        uint32_t j = i;
        while (j < n && rutas[j] != '\n') j++;
        if (j > i) {
            uint32_t l = j - i, k = 0;
            while (k < ld && k < l && rutas[i + k] == D[k]) k++;
            int dentro = k == ld && (l == ld || rutas[i + ld] == '/');
            int directo = dentro && l > ld;
            for (uint32_t q = i + ld + 1; directo && q < j; ++q) if (rutas[q] == '/') directo = 0;
            if (!dentro || (!directo && l != ld)) return 1;      /* de fuera, o de una subcarpeta del escritorio */
        }
        i = j + 1;
    }
    return 0;
}
