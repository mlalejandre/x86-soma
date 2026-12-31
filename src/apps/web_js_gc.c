/* SOMA 189: recolector de basura del interprete de JavaScript.
 *
 * Hasta ahora el monton JS era una arena que solo crecia: cada objeto, cadena o ambito temporal se quedaba hasta cerrar la
 * pagina. La portada de Google gastaba 260 MiB y YouTube pasaba de 3 GiB antes de pintar nada.
 *
 * Diseno: marcado y barrido conservador, sin mover objetos.
 *  - Los bloques pequenos (hasta 2048 bytes) salen de trozos de 64 KiB dedicados a un tamano; cada trozo lleva un mapa de bits de
 *    marcas. Los grandes se piden uno a uno al nucleo. No hay cabecera por bloque.
 *  - El marcado es conservador: cualquier palabra de 8 bytes de una raiz o de un bloque vivo que apunte dentro de un bloque (al
 *    principio o al interior) lo mantiene vivo. El interprete guarda punteros JS en variables locales de C por todas partes, asi
 *    que no hace falta registrar raices a mano: se recorren la pila de C en curso, las pilas de las corrutinas suspendidas, la
 *    pila de ambitos y la estructura del interprete. Los bloques "atomicos" (texto de cadenas) no se recorren.
 *  - El barrido reconstruye las listas de libres y devuelve al nucleo los trozos vacios.
 * Lo unico que guarda punteros JS fuera de este monton es wnode->js (el envoltorio de cada nodo del DOM): web_js_dom.c los
 * apunta en una lista que vive aqui dentro, de modo que un envoltorio dura lo que la pagina.
 * Se desactiva con soma.jsgc=off (el monton vuelve a crecer sin liberar). */
#include "web_js_i.h"

#define GC_CHUNK   (64u << 10)
#define GC_HDR     64u                        /* cabecera del trozo, alineada a 64 */
#define GC_NCLS    28
#define GC_SITIOS  3                          /* SOMA_1326: 0 lo normal, 1 textos (no se recorren), 2 el analisis de los programas: vive poco, y en trozos aparte se devuelven enteros */
#define GC_MAXSMALL 2048u
#define GC_COLA 16                            /* potencia de 2 */
#define GC_KEEP_EMPTY 32                      /* trozos vacios que se conservan tras un barrido */

/* SOMA_1343_A_LA_VEZ: las marcas de un trozo, aparte de el: marcar no puede ensuciar las paginas de lo que se marca (se mira cuales ha escrito la pagina mientras tanto) */
struct gmar { uint64_t m[64]; uint32_t n; struct gmar *sig; };
#define GC_LOSA 32
#if defined(WEB_HOST_TEST) && defined(__SANITIZE_ADDRESS__)
#define GC_QUAR 1                             /* pruebas con ASan: HL_GC_QUAR=1 no reutiliza lo liberado (cuarentena) para cazar el primer acceso */
#undef GC_HDR
#define GC_HDR 576u
struct gchunk { uint32_t bsize, nblocks, inv; uint8_t atomic, cls; uint16_t tope; uint8_t sitio, ep; struct gmar *M; uint64_t dead[64]; };
#else
/* SOMA_1311_MEMORIA: nblocks: los bloques que ya se han dado alguna vez; tope: los que caben. Los de detras de nblocks no se han tocado */
struct gchunk { uint32_t bsize, nblocks, inv; uint8_t atomic, cls; uint16_t tope; uint8_t sitio, ep; struct gmar *M; };      /* ep: SOMA_1343: de que barrido es */
#endif
struct glarge { uint32_t size; uint8_t mark, atomic; uint16_t pad; uint64_t pad2; };   /* 16 bytes: los datos quedan alineados */
struct gment { char *p; uint32_t n; };
struct jgc {
    struct gchunk **chunks; uint32_t nchunks, capchunks;
    struct glarge **large; uint32_t nlarge, caplarge; int large_sorted;
    void *freel[GC_SITIOS][GC_NCLS]; struct gchunk *avanza[GC_SITIOS][GC_NCLS];     /* SOMA_1311: el trozo nuevo que se va repartiendo de principio a fin, sin enlazar antes sus bloques */
    uint64_t committed, large_bytes, free_bytes;
    uint64_t alloc_since, threshold, live_last;
    uintptr_t lo, hi;
    struct gment *ms; uint32_t msp, mcap; int overflow;
    int running, disabled, quar, quieto; uint32_t stress, stress_n, collections;
    uint32_t ms_tot, ms_peor, mide[4];     /* SOMA_1311: lo que han durado las recogidas: en total, la peor, y cuantas de menos de 5 ms, de 16, de 50 y de mas */
    struct gpar *par;                      /* SOMA_1031_NUCLEOS: durante una recogida repartida */
    struct gpar *cc; int ronda, cc_no; uint8_t *suc; size_t csuc;      /* SOMA_1343_A_LA_VEZ: los ayudantes que marcan mientras la pagina sigue, cuantas rondas van, y las paginas escritas desde la anterior */
    struct gmar *mlib, *losas;             /* SOMA_1343 */
    int barre, alavez, vez; uint32_t bi; uint8_t ep;    /* SOMA_1343: queda por barrer, desde el trozo bi */
    struct gchunk **mapa; uintptr_t mapa0; uint32_t mapan;       /* SOMA_1004: durante una recogida: por cada 64 KiB de memoria, el trozo que empieza ahi */

};

static const uint16_t GC_BIG[12] = { 320, 384, 448, 512, 640, 768, 896, 1024, 1280, 1536, 1792, 2048 };
static inline int gc_cls(uint32_t n) { if (n <= 16) return 0; if (n <= 256) return (int)((n + 15) / 16) - 1; for (int i = 0; i < 11; i++) if (n <= GC_BIG[i]) return 16 + i; return 27; }
static inline uint32_t gc_cls_size(int c) { return c < 16 ? (uint32_t)(c + 1) * 16u : GC_BIG[c - 16]; }
/* SOMA_1028_AMBITOS: el enlace de la lista de libres, del reves (~): el marcado es conservador y, si un puntero viejo de la pila senala un bloque
 * libre, asi no sigue de uno en otro y da por viva la lista entera */
static inline void lib_pon(void *b, void *sig) { *(uintptr_t *)b = ~(uintptr_t)sig; }
static inline void *lib_sig(const void *b) { return (void *)~*(const uintptr_t *)b; }
static inline char *gc_data(struct gchunk *c) { return (char *)(((uintptr_t)c + GC_HDR + 63) & ~(uintptr_t)63); }     /* SOMA_1007: a 64 octetos: un nodo del programa, en una sola linea de cache */

/* SOMA_750_GITHUB: clang no define __SANITIZE_ADDRESS__ (lo dice __has_feature): sin esto, con clang el recorrido conservador de las
 * pilas se compilaba con ASan y ASan lo paraba como desbordamiento */
#if defined(__has_feature)
#if __has_feature(address_sanitizer) && !defined(__SANITIZE_ADDRESS__)
#define __SANITIZE_ADDRESS__ 1
#endif
#endif
#if defined(WEB_HOST_TEST) && defined(__SANITIZE_ADDRESS__)
void __asan_poison_memory_region(void const volatile *addr, size_t size);
void __asan_unpoison_memory_region(void const volatile *addr, size_t size);
int __asan_address_is_poisoned(void const volatile *addr);
void *__asan_get_current_fake_stack(void);
#define GC_POISON(p, n) __asan_poison_memory_region((p), (n))
#define GC_UNPOISON(p, n) __asan_unpoison_memory_region((p), (n))
#define GC_NOSAN __attribute__((no_sanitize_address))
#else
#define GC_POISON(p, n) ((void)0)
#define GC_UNPOISON(p, n) ((void)0)
#define GC_NOSAN
#endif

static int gc_enabled_cfg(void)
{
#if defined(WEB_HOST_TEST)
    extern char *getenv(const char *); extern char *strstr(const char *, const char *); /* SOMA_299_CI */ const char *o = getenv("SOMA_OFF"); return !(o && strstr(o, "jsgc"));
#elif defined(__x86_64__)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("jsgc") ? 0 : 1;
    return v;
#else
    return 1;
#endif
}
uint32_t js_tareas;      /* SOMA_1340: cuantas tareas de JavaScript han empezado */
uint32_t js_med[8];      /* SOMA_1326_MEMORIA_JS: tareas de JavaScript de mas de 16 ms, la mas larga; paradas para recoger, ms en total, la peor y cuantas de 16 ms o mas; SOMA_1343: recogidas hechas a la vez que la pagina, y lo que les falto por marcar (solo con SOMA_GC_PRUEBA): de todas las paginas, hasta que se pregunta */
/* SOMA_1343: en el banco, los trozos y los bloques grandes salen de una zona aparte, donde Linux dice que paginas se han escrito */
#if defined(WEB_HOST_TEST) && defined(SOMA_HILOS)
void *gcm_pide(size_t n); void gcm_suelta(void *p);
#else
#define gcm_pide kmalloc
#define gcm_suelta kfree
#endif
/* unos de una palabra (sin libreria no hay __popcountdi2) */
static inline uint32_t gc_unos(uint64_t x) { x -= x >> 1 & 0x5555555555555555ull; x = (x & 0x3333333333333333ull) + (x >> 2 & 0x3333333333333333ull); return (uint32_t)(((x + (x >> 4)) & 0x0F0F0F0F0F0F0F0Full) * 0x0101010101010101ull >> 56); }
static struct jgc *gc_get(struct jrt *rt)
{
    if (rt->gc) return (struct jgc *)rt->gc;
    struct jgc *g = (struct jgc *)kmalloc(sizeof *g); if (!g) return 0;
    memset(g, 0, sizeof *g); g->threshold = 8u << 20; g->disabled = !gc_enabled_cfg(); g->lo = ~(uintptr_t)0;
#if defined(WEB_HOST_TEST)
    { extern char *getenv(const char *); const char *s = getenv("HL_GC_STRESS"); if (s) g->stress = (uint32_t)wu_atoi(s); g->alavez = getenv("HL_GC_ALAVEZ") != 0; g->quar = getenv("HL_GC_QUAR") != 0; }
#elif defined(SOMA_GC_PRUEBA)
    g->alavez = 1; g->stress = 40000;
#endif
    rt->gc = g; return g;
}
uint32_t js_heap_total(struct jrt *rt)
{
    struct jgc *g = (struct jgc *)rt->gc; uint64_t t = rt->ar.total; if (g) t += g->committed + g->large_bytes;
    return t > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)t;
}

/* SOMA_1123: lo que esta en uso ahora mismo, sin contar los huecos que ha dejado la ultima recogida dentro de sus trozos */
uint32_t js_heap_uso(struct jrt *rt)
{
    struct jgc *g = (struct jgc *)rt->gc; uint64_t t = rt->ar.total; if (g) t += g->committed - g->free_bytes + g->large_bytes;
    return t > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)t;
}

/* ------------------------------ busqueda de bloque ------------------------------ */
static inline struct gchunk *busca_mapa(struct gchunk **mapa, uintptr_t mapa0, uint32_t mapan, uintptr_t w);
static struct gchunk *find_chunk(struct jgc *g, uintptr_t w)
{
    if (g->mapa) {                                            /* SOMA_1004: sin buscar: empieza en estos 64 KiB o en los anteriores */
        return busca_mapa(g->mapa, g->mapa0, g->mapan, w);
    }
    uint32_t lo = 0, hi = g->nchunks;
    while (lo < hi) { uint32_t m = (lo + hi) >> 1; uintptr_t b = (uintptr_t)g->chunks[m]; if (w < b) hi = m; else if (w >= b + GC_CHUNK) lo = m + 1; else return g->chunks[m]; }
    return 0;
}
static struct glarge *busca_large(struct glarge **l, uint32_t n, uintptr_t w, int edge)
{
    uint32_t lo = 0, hi = n;
    while (lo < hi) {
        uint32_t m = (lo + hi) >> 1; uintptr_t b = (uintptr_t)(l[m] + 1), e = b + l[m]->size;
        if (w < b) hi = m; else if (w > e || (w == e && !edge)) lo = m + 1; else return l[m];
    }
    return 0;
}
static inline struct glarge *find_large(struct jgc *g, uintptr_t w, int edge) { return busca_large(g->large, g->nlarge, w, edge); }
static inline struct gchunk *busca_mapa(struct gchunk **mapa, uintptr_t mapa0, uint32_t mapan, uintptr_t w)
{
    uintptr_t k = (w >> 16) - mapa0; if (k >= mapan) return 0;
    struct gchunk *c = mapa[k]; if (c && (uintptr_t)c <= w) return c;
    c = k ? mapa[k - 1] : 0; return c && w - (uintptr_t)c < GC_CHUNK ? c : 0;
}
static void sort_large(struct jgc *g)
{
    if (g->large_sorted) return;
    struct glarge **a = g->large; uint32_t n = g->nlarge;      /* ordenacion Shell: casi ordenado en la practica */
    for (uint32_t gap = n / 2; gap > 0; gap /= 2)
        for (uint32_t i = gap; i < n; i++) { struct glarge *t = a[i]; uint32_t j = i; while (j >= gap && (uintptr_t)a[j - gap] > (uintptr_t)t) { a[j] = a[j - gap]; j -= gap; } a[j] = t; }
    g->large_sorted = 1;
}

/* ------------------------------ marcado ------------------------------ */
static void ms_push(struct jgc *g, char *p, uint32_t n)
{
    if (g->msp == g->mcap) {
        uint32_t nc = g->mcap ? g->mcap * 2 : 16384; struct gment *nm = (struct gment *)kmalloc((size_t)nc * sizeof *nm);
        if (!nm) { g->overflow = 1; return; }                 /* sin memoria para la pila de marcado: se repasa despues */
        if (g->msp) memcpy(nm, g->ms, (size_t)g->msp * sizeof *nm);
        if (g->ms) kfree(g->ms);
        g->ms = nm; g->mcap = nc;
    }
    g->ms[g->msp].p = p; g->ms[g->msp].n = n; g->msp++;
}
static inline void mark_word(struct jgc *g, uintptr_t w, int edge)
{
    if (w < g->lo || w > g->hi) return;
    struct gchunk *c = find_chunk(g, w);
    if (c) {
        char *d = gc_data(c); if ((char *)w < d) return;
        uint32_t idx = (uint32_t)(((uint64_t)((char *)w - d) * c->inv) >> 32);     /* entre c->bsize, sin dividir */
        if (edge && idx > 0 && (char *)w == d + (size_t)idx * c->bsize && idx - 1 < c->nblocks) {   /* puntero "uno despues del final" en la pila */
            uint32_t pi = idx - 1; if (!(c->M->m[pi >> 6] & (1ull << (pi & 63)))) { c->M->m[pi >> 6] |= 1ull << (pi & 63); c->M->n++; if (!c->atomic) ms_push(g, d + (size_t)pi * c->bsize, c->bsize); }
        }
        if (idx >= c->nblocks) return;
        if (c->M->m[idx >> 6] & (1ull << (idx & 63))) return;
        c->M->m[idx >> 6] |= 1ull << (idx & 63); c->M->n++;
        if (!c->atomic) ms_push(g, d + (size_t)idx * c->bsize, c->bsize);
        return;
    }
    struct glarge *L = find_large(g, w, edge);
    if (L && !L->mark) { L->mark = 1; if (!L->atomic) ms_push(g, (char *)(L + 1), L->size); }
}
GC_NOSAN static void scan_range(struct jgc *g, const char *lo, const char *hi, int edge)
{
    uintptr_t a = ((uintptr_t)lo + 7) & ~(uintptr_t)7, e = (uintptr_t)hi & ~(uintptr_t)7;
    for (; a < e; a += 8) {
        uintptr_t w = *(const uintptr_t *)a;
        if (w < g->lo || w > g->hi) {
            continue;
        }
        mark_word(g, w, edge);
    }
}
#if defined(SOMA_HILOS)
/* SOMA_1031_NUCLEOS: marcar y barrer entre varios nucleos. Todo esta parado (el interprete espera aqui dentro), asi que solo hay que ponerse de acuerdo en las
 * marcas y en quien mira que. Cada uno lleva su pila de bloques por recorrer; el que va sobrado deja parte en el fondo comun y el que se queda sin nada coge
 * de ahi. Se acaba cuando nadie trabaja y el fondo esta vacio. Si algo no cabe o un ayudante se muere, lo que quede sin recorrer lo arregla el repaso de
 * siempre (g->overflow): lo marcado se vuelve a mirar entero. */
#define GP_PILA 8192                   /* bloques por recorrer que lleva cada uno */
#define GP_FONDO 65536                 /* los del fondo comun, al empezar; crece hasta GP_FMAX (SOMA_1343: al llenarse habia que repasarlo todo) */
#define GP_FMAX (4u << 20)
#define GP_LOTE 128
#if defined(WEB_HOST_TEST)
static uint32_t gp_min(void) { extern char *getenv(const char *); static int v = -1; if (v < 0) { const char *e = getenv("HL_GC_MIN"); v = e ? (int)wu_atoi(e) : 24; } return (uint32_t)v << 20; }
#define GP_MIN gp_min()
#elif defined(SOMA_GC_PRUEBA)
#define GP_MIN 0u
#else
#define GP_MIN (32u << 20)             /* con menos vivo no compensa pedir los nucleos */
#endif
struct gpar {
    struct jgc *g; struct gment *fondo, *fondo2; uint32_t cf; volatile uint32_t nf; volatile int cerrojo, activos, fin, desborda, fase, turno; int na, h[WH_N];
    struct gchunk **mapa; uintptr_t mapa0; uint32_t mapan; struct glarge **lar; uint32_t nlar; uintptr_t lo, hi; int suelto; volatile int acabados;      /* SOMA_1343: lo que habia al empezar: con la pagina en marcha, las listas del recolector cambian. suelto: 1 = a la vez que ella */
    volatile uint32_t sig; struct glib { void *cab[GC_SITIOS][GC_NCLS], *cola[GC_SITIOS][GC_NCLS]; uint64_t libre; } l[1 + WH_N]; struct gment *pila[1 + WH_N];
};
static inline void gp_toma(struct gpar *P) { while (__atomic_exchange_n(&P->cerrojo, 1, __ATOMIC_ACQUIRE)) while (P->cerrojo) __asm__ volatile ("pause"); }
static inline void gp_deja(struct gpar *P) { __atomic_store_n(&P->cerrojo, 0, __ATOMIC_RELEASE); }
static void gp_echa(struct gpar *P, struct gment *ms, uint32_t *msp, uint32_t n)       /* n de los mas viejos, al fondo: suelen colgar mas cosas de ellos */
{
    gp_toma(P); uint32_t k = P->nf;
    if (k + n > P->cf && P->cf < GP_FMAX) { struct gment *q = (struct gment *)kmalloc((size_t)P->cf * 2 * sizeof *q); if (q) { memcpy(q, P->fondo, (size_t)k * sizeof *q); kfree(P->fondo2); P->fondo = P->fondo2 = q; P->cf *= 2; } }
    if (k + n > P->cf) P->desborda = 1; else { memcpy(P->fondo + k, ms, (size_t)n * sizeof *ms); __atomic_store_n(&P->nf, k + n, __ATOMIC_RELEASE); }
    gp_deja(P); memmove(ms, ms + n, (size_t)(*msp - n) * sizeof *ms); *msp -= n;
}
static int gp_coge(struct gpar *P, struct gment *ms, uint32_t *msp)      /* 0 = no queda nada en ningun sitio */
{
    int activo = 1;
    for (uint32_t v = 1;; v++) {
        if (P->fin) return 0;
        if (__atomic_load_n(&P->nf, __ATOMIC_ACQUIRE)) {
            gp_toma(P); uint32_t n = P->nf; if (n > GP_LOTE) n = GP_LOTE;
            if (n) { memcpy(ms, P->fondo + P->nf - n, (size_t)n * sizeof *ms); __atomic_store_n(&P->nf, P->nf - n, __ATOMIC_RELEASE); *msp = n; if (!activo) __atomic_add_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); }
            gp_deja(P); if (n) return 1;
        }
        if (activo) { activo = 0; __atomic_sub_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); }
        else if (!__atomic_load_n(&P->activos, __ATOMIC_SEQ_CST) && !__atomic_load_n(&P->nf, __ATOMIC_ACQUIRE)) return 0;   /* solo echa al fondo quien esta activo */
        if (!wh_quien() && (v & 4095) == 0) for (int i = 0; i < P->na; i++) if (P->h[i] >= 0 && wh_sigue(P->h[i]) != 1) { P->h[i] = -1; P->desborda = P->fin = 1; }   /* no deberia haber acabado: se ha muerto */
        __asm__ volatile ("pause");
    }
}
GC_NOSAN static void gp_marca(struct gpar *P, int yo)
{
    struct jgc *g = P->g; struct gment *ms = P->pila[yo]; uint32_t msp = 0, cnt = 0; uintptr_t lo = P->lo, hi = P->hi;
    while (gp_coge(P, ms, &msp)) {
        struct gment q[GC_COLA]; uint32_t qa = 0, qn = 0;
        while (msp || qn) {
            if (msp && qn < GC_COLA) { struct gment m = ms[--msp]; __builtin_prefetch(m.p); if (m.n > 64) __builtin_prefetch(m.p + 64); q[(qa + qn++) & (GC_COLA - 1)] = m; if (qn < GC_COLA && msp) continue; }
            struct gment m = q[qa++ & (GC_COLA - 1)]; qn--;
            for (uintptr_t a = (uintptr_t)m.p, e = a + (m.n & ~7u); a < e; a += 8) {
                uintptr_t w = *(const uintptr_t *)a; if (w < lo || w > hi) continue;
                struct gchunk *c = P->mapa ? busca_mapa(P->mapa, P->mapa0, P->mapan, w) : find_chunk(g, w); struct gment s;
                if (c) {
                    char *d = gc_data(c); if ((char *)w < d) continue;
                    uint32_t i = (uint32_t)(((uint64_t)((char *)w - d) * c->inv) >> 32); if (i >= __atomic_load_n(&c->nblocks, __ATOMIC_RELAXED)) continue;
                    uint64_t b = 1ull << (i & 63); if (__atomic_load_n(&c->M->m[i >> 6], __ATOMIC_RELAXED) & b) continue;
                    if (__atomic_fetch_or(&c->M->m[i >> 6], b, __ATOMIC_RELAXED) & b) continue;      /* otro se ha adelantado */
                    if (!__atomic_load_n(&c->M->n, __ATOMIC_RELAXED)) __atomic_store_n(&c->M->n, 1, __ATOMIC_RELAXED);      /* solo se mira si es 0 */
                    if (c->atomic) continue;
                    s.p = d + (size_t)i * c->bsize; s.n = c->bsize;
                } else {
                    struct glarge *L = busca_large(P->lar, P->nlar, w, 0); if (!L || __atomic_exchange_n(&L->mark, 1, __ATOMIC_RELAXED) || L->atomic) continue;
                    s.p = (char *)(L + 1); s.n = L->size;
                }
                if (msp == GP_PILA) gp_echa(P, ms, &msp, GP_PILA / 2);
                ms[msp++] = s;
            }
            if ((++cnt & 63) == 0 && msp > 2 * GP_LOTE && P->nf < GP_LOTE) gp_echa(P, ms, &msp, GP_LOTE);
            if ((cnt & 1023) == 0) { if (P->fin) return; wu_tick(); }
        }
    }
}
static void gp_barre(struct gpar *P, int yo);
static void gp_ayuda(void *a)
{
    struct gpar *P = (struct gpar *)a; int yo = __atomic_add_fetch(&P->turno, 1, __ATOMIC_SEQ_CST); gp_marca(P, yo); if (P->suelto) { __atomic_add_fetch(&P->acabados, 1, __ATOMIC_SEQ_CST); return; }
    while (!__atomic_load_n(&P->fase, __ATOMIC_ACQUIRE)) __asm__ volatile ("pause");      /* mientras, el principal remata lo que cuelga de los nodos */
    if (P->fase == 1) gp_barre(P, yo);
}
/* llama a los que haya y marca con ellos lo que tiene g->ms. Los ayudantes se quedan para el barrido (gp_acaba) */
static int gp_marcar(struct jgc *g)
{
    int n = g->quar || g->committed - g->free_bytes + g->large_bytes < GP_MIN ? 0 : wh_libres(); if (n <= 0 || g->msp > GP_FONDO) return 0;
    { int cabe = 1 + (int)((g->committed - g->free_bytes + g->large_bytes) >> 26); if (n > cabe) n = cabe; }       /* uno por cada 64 MiB, mas uno */
    struct gpar *P = (struct gpar *)kmalloc(sizeof *P + ((size_t)GP_FONDO + (size_t)(n + 1) * GP_PILA) * sizeof(struct gment)); if (!P) return 0;
    memset(P, 0, sizeof *P); P->g = g; P->cf = GP_FONDO; P->fondo = (struct gment *)(P + 1); for (int i = 0; i <= n; i++) P->pila[i] = P->fondo + GP_FONDO + (size_t)i * GP_PILA;
    memcpy(P->fondo, g->ms, (size_t)g->msp * sizeof *g->ms); P->nf = g->msp; g->msp = 0; P->activos = 1; g->par = P; P->mapa = g->mapa; P->mapa0 = g->mapa0; P->mapan = g->mapan; P->lar = g->large; P->nlar = g->nlarge; P->lo = g->lo; P->hi = g->hi;
    for (int i = 0; i < n; i++) {
        __atomic_add_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); int h = wh_lanza(gp_ayuda, P);
        if (h < 0) { __atomic_sub_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); break; }
        P->h[P->na++] = h;
    }
    gp_marca(P, 0); if (P->desborda) g->overflow = 1;
    return 1;
}
#endif
#if defined(SOMA_HILOS)
#if defined(WEB_HOST_TEST)
/* pruebas (HL_GC_COMPRUEBA=1): lo que marcan entre varios tiene que ser, bit a bit, lo que marca uno solo desde las mismas raices */
static void drain(struct jgc *g); uint32_t g_gc_repartidas, g_gc_distintas, g_gc_ms;
static int gp_marcar_prueba(struct jgc *g)
{
    extern char *getenv(const char *); static int si = -1; if (si < 0) si = getenv("HL_GC_COMPRUEBA") != 0;
    if (!si) { int q = gp_marcar(g); g_gc_repartidas += (uint32_t)q; return q; }
    uint32_t n = g->msp, tot = g->nchunks * 64 + g->nlarge; uint64_t *a = (uint64_t *)kmalloc((size_t)(tot + 1) * 8), *b = (uint64_t *)kmalloc((size_t)(tot + 1) * 8); struct gment *s = (struct gment *)kmalloc((size_t)(n + 1) * sizeof *s); uint32_t *nm = (uint32_t *)kmalloc((size_t)(g->nchunks + 1) * 4);
    memcpy(s, g->ms, (size_t)n * sizeof *s);
    for (uint32_t i = 0; i < g->nchunks; i++) { memcpy(a + i * 64, g->chunks[i]->M->m, 512); nm[i] = g->chunks[i]->M->n; } for (uint32_t i = 0; i < g->nlarge; i++) a[g->nchunks * 64 + i] = g->large[i]->mark;
    int q = gp_marcar(g);
    if (q) {
        g_gc_repartidas++; for (uint32_t i = 0; i < g->nchunks; i++) { memcpy(b + i * 64, g->chunks[i]->M->m, 512); memcpy(g->chunks[i]->M->m, a + i * 64, 512); } for (uint32_t i = 0; i < g->nlarge; i++) { b[g->nchunks * 64 + i] = g->large[i]->mark; g->large[i]->mark = (uint8_t)a[g->nchunks * 64 + i]; }
        for (uint32_t i = 0; i < n; i++) ms_push(g, s[i].p, s[i].n);
        drain(g);                                                      /* con g->par puesto, en serie */
        for (uint32_t i = 0; i < g->nchunks; i++) if (memcmp(b + i * 64, g->chunks[i]->M->m, 512)) g_gc_distintas++;
        for (uint32_t i = 0; i < g->nlarge; i++) if (b[g->nchunks * 64 + i] != g->large[i]->mark) g_gc_distintas++;
    }
    kfree(a); kfree(b); kfree(s); kfree(nm); return q;
}
#define gp_marcar gp_marcar_prueba
#endif
#endif
static void drain(struct jgc *g)
{
#if defined(SOMA_HILOS)
    if (g->msp > 2000 && !g->par && gp_marcar(g) && !g->overflow) return;
#endif
    for (;;) {
        uint32_t cnt = 0;
        /* SOMA_1004: cada bloque que sale de la pila espera su turno en una cola corta mientras la memoria lo trae: casi todo el tiempo de marcar era
         * esperar a la memoria, bloque a bloque */
        struct gment q[GC_COLA]; uint32_t qa = 0, qn = 0;
        while (g->msp || qn) {
            if (g->msp && qn < GC_COLA) { struct gment m = g->ms[--g->msp]; __builtin_prefetch(m.p); if (m.n > 64) __builtin_prefetch(m.p + 64); q[(qa + qn++) & (GC_COLA - 1)] = m; if (qn < GC_COLA && g->msp) continue; }
            struct gment m = q[qa++ & (GC_COLA - 1)]; qn--; scan_range(g, m.p, m.p + m.n, 0);
            if ((++cnt & 1023) == 0) {
                wu_tick();                                     /* cede la CPU: marcar cientos de MiB tarda */
#if defined(SOMA_HILOS)
                if (g->msp > 64 && !g->par && !g->overflow) {   /* SOMA_1031: esto va para largo: entre varios. Lo que espera en la cola vuelve a la pila */
                    while (qn) { struct gment x = q[qa++ & (GC_COLA - 1)]; qn--; ms_push(g, x.p, x.n); }
                    if (gp_marcar(g) && !g->overflow) return;
                }
#endif
            }
        }
        if (!g->overflow) break;
        g->overflow = 0;                                       /* repaso: vuelve a recorrer todo lo marcado */
        for (uint32_t i = 0; i < g->nchunks; i++) {
            struct gchunk *c = g->chunks[i]; if (c->atomic || !c->M->n) continue;
            for (uint32_t k = 0; k < c->nblocks; k++) if (c->M->m[k >> 6] & (1ull << (k & 63))) { scan_range(g, gc_data(c) + (size_t)k * c->bsize, gc_data(c) + (size_t)(k + 1) * c->bsize, 0); while (g->msp) { struct gment m = g->ms[--g->msp]; scan_range(g, m.p, m.p + m.n, 0); } }
        }
        for (uint32_t i = 0; i < g->nlarge; i++) if (g->large[i]->mark && !g->large[i]->atomic) { scan_range(g, (char *)(g->large[i] + 1), (char *)(g->large[i] + 1) + g->large[i]->size, 0); while (g->msp) { struct gment m = g->ms[--g->msp]; scan_range(g, m.p, m.p + m.n, 0); } }
    }
}
/* la usa web_js_co.c para entregar las pilas de las corrutinas */
void js_gc_scan_stack(struct jrt *rt, const char *lo, const char *hi) { struct jgc *g = (struct jgc *)rt->gc; if (g && lo && hi > lo) scan_range(g, lo, hi, 1); }

void js_gc_pesa(struct jrt *rt, uint32_t n) { struct jgc *g = (struct jgc *)rt->gc; if (g) g->alloc_since += n; }   /* SOMA_980: memoria de fuera que se libera al recoger (nodos) */
void js_gc_marca(struct jrt *rt, void *p) { mark_word((struct jgc *)rt->gc, (uintptr_t)p, 0); }   /* SOMA_980 */
int js_gc_marcado(struct jrt *rt, const void *p)
{
    struct jgc *g = (struct jgc *)rt->gc; uintptr_t w = (uintptr_t)p; if (!g || !p || w < g->lo || w > g->hi) return 0;
    struct gchunk *c = find_chunk(g, w); if (c) { uint32_t i = (uint32_t)(((const char *)p - gc_data(c)) / c->bsize); return i < c->nblocks && (c->M->m[i >> 6] >> (i & 63) & 1); }
    struct glarge *L = find_large(g, w, 0); return L && L->mark;
}

int js_gc_suya(struct jrt *rt, const void *p)
{
    struct jgc *g = (struct jgc *)rt->gc; uintptr_t w = (uintptr_t)p; if (!g || w < g->lo || w > g->hi || !(find_chunk(g, w) || find_large(g, w, 0))) return 0;
    return js_gc_marcado(rt, p) ? 2 : 1;
}
/* ------------------------------ barrido ------------------------------ */
#if defined(SOMA_HILOS)
/* cada uno coge trozos de 16 en 16 y hace sus propias listas de libres; los que no tienen nada vivo los deja para el principal, que decide cuantos guarda */
static void gp_barre(struct gpar *P, int yo)
{
    struct jgc *g = P->g; struct glib *l = &P->l[yo];
    for (uint32_t i; (i = __atomic_fetch_add(&P->sig, 16, __ATOMIC_RELAXED)) < g->nchunks; ) for (uint32_t f = i + 16 < g->nchunks ? i + 16 : g->nchunks; i < f; i++) {
        struct gchunk *c = g->chunks[i]; if (!c->M->n) continue;
        char *d = gc_data(c); void *h = l->cab[c->sitio][c->cls], *cola = l->cola[c->sitio][c->cls]; uint32_t n = 0;
        for (uint32_t k = c->nblocks; k-- > 0; ) {
            if (c->M->m[k >> 6] & (1ull << (k & 63))) continue;
            char *b = d + (size_t)k * c->bsize; GC_UNPOISON(b, c->bsize); lib_pon(b, h); if (!h) cola = b; h = b; n++; GC_POISON(b + sizeof(void *), c->bsize - sizeof(void *));
        }
        l->cab[c->sitio][c->cls] = h; l->cola[c->sitio][c->cls] = cola; l->libre += (uint64_t)n * c->bsize; memset(c->M->m, 0, sizeof c->M->m);
    }
}
static void gp_barrido(struct jgc *g)
{
    struct gpar *P = g->par; __atomic_store_n(&P->fase, 1, __ATOMIC_RELEASE); gp_barre(P, 0); int mal = 0;
    for (int i = 0; i < P->na; i++) if (P->h[i] >= 0) { int q; while ((q = wh_sigue(P->h[i])) == 1) __asm__ volatile ("pause"); if (q < 0) mal = 1; }
    if (mal) { for (int i = 0; i <= WH_N; i++) memset(&P->l[i], 0, sizeof P->l[i]); }     /* se murio barriendo: sus listas pueden estar a medias. Se pierden los huecos hasta la siguiente recogida, nada mas */
    for (int i = 0; i <= WH_N; i++) for (int a = 0; a < GC_SITIOS; a++) for (int c = 0; c < GC_NCLS; c++) if (P->l[i].cab[a][c]) { GC_UNPOISON(P->l[i].cola[a][c], sizeof(void *)); lib_pon(P->l[i].cola[a][c], g->freel[a][c]); g->freel[a][c] = P->l[i].cab[a][c]; }
    for (int i = 0; i <= WH_N; i++) g->free_bytes += P->l[i].libre;
}
#endif
#if defined(BANCO_PILAS)
static struct { const void *p; struct jrt *rt; uint32_t n; void *de[16]; } *s_censo; static uint32_t s_ncenso, s_ccenso;
static void censo_quita(struct jrt *rt) { uint32_t w = 0; for (uint32_t i = 0; i < s_ncenso; i++) if (s_censo[i].rt != rt || js_gc_marcado(rt, s_censo[i].p)) s_censo[w++] = s_censo[i]; s_ncenso = w; }
#else
#define censo_quita(rt) ((void)0)
#endif
static void barre_uno(struct jgc *g, struct gchunk *c, uint64_t *libre)
{
    char *d = gc_data(c); void **head = &g->freel[c->sitio][c->cls]; void *h = *head;
    for (uint32_t k = c->nblocks; k-- > 0; ) {
        if (c->M->m[k >> 6] & (1ull << (k & 63))) continue;
        char *b = d + (size_t)k * c->bsize;
#ifdef GC_QUAR
        if (c->dead[k >> 6] & (1ull << (k & 63))) continue;
        if (g->quar && !__asan_address_is_poisoned(b + sizeof(void *))) { c->dead[k >> 6] |= 1ull << (k & 63); GC_POISON(b, c->bsize); continue; }
#endif
        GC_UNPOISON(b, c->bsize);
        lib_pon(b, h); h = b; *libre += c->bsize;
        GC_POISON(b + sizeof(void *), c->bsize - sizeof(void *));
    }
    *head = h; memset(c->M->m, 0, sizeof c->M->m); c->M->n = 0;
}
static void trozo_fuera(struct jgc *g, struct gchunk *c) { GC_UNPOISON(c, GC_CHUNK); g->committed -= GC_CHUNK; c->M->sig = g->mlib; g->mlib = c->M; gcm_suelta(c); }
static void barre_grandes(struct jgc *g)
{
    uint32_t lw = 0;
    for (uint32_t i = 0; i < g->nlarge; i++) {
        struct glarge *L = g->large[i];
        if (!L->mark) { g->large_bytes -= L->size + sizeof *L; gcm_suelta(L); continue; }
        L->mark = 0; g->large[lw++] = L;
    }
    g->nlarge = lw;
}
/* SOMA_1343: barrer tambien se nota (40 a 70 ms en una web grande): tras marcar a la vez que la pagina, se barre segun se va pidiendo memoria y entre tarea y tarea. Mientras, lo que hay sin barrer
 * no se da a nadie, y las cuentas ya son las del final: cada trozo sabe de que barrido es (ep), y los que se piden entretanto nacen barridos */
static void barre_empieza(struct jgc *g)
{
    for (int a = 0; a < GC_SITIOS; a++) for (int c = 0; c < GC_NCLS; c++) g->freel[a][c] = 0;
    uint64_t libre = 0; for (uint32_t i = 0; i < g->nchunks; i++) { struct gchunk *c = g->chunks[i]; uint32_t k = 0; for (int j = 0; j < 64; j++) k += gc_unos(c->M->m[j]); libre += (uint64_t)(c->nblocks - k) * c->bsize; c->M->n = k; c->ep = 0; }
    g->free_bytes = libre; g->ep = 1; g->bi = 0; g->barre = 1; barre_grandes(g);
}
/* barre hasta n trozos, o hasta que haya sitio en la lista que se pide. Al acabar se devuelven los vacios. 0 = no quedaba */
static int barre_algo(struct jgc *g, uint32_t n, void **hasta)
{
    if (!g->barre) return 0;
    uint64_t libre = 0;
    for (; g->bi < g->nchunks; g->bi++) {
        struct gchunk *c = g->chunks[g->bi]; if (c->ep == g->ep) continue;
        if (!n-- || (hasta && *hasta)) return 1;
        if (!c->M->n) continue;                                        /* vacio: se mira al final */
        barre_uno(g, c, &libre); c->ep = g->ep;
    }
    uint32_t w = 0, empty = 0;
    for (uint32_t i = 0; i < g->nchunks; i++) {
        struct gchunk *c = g->chunks[i]; if (c->ep == g->ep) { g->chunks[w++] = c; continue; }
        if (++empty > GC_KEEP_EMPTY) { g->free_bytes -= (uint64_t)c->nblocks * c->bsize; trozo_fuera(g, c); continue; }
        barre_uno(g, c, &libre); c->ep = g->ep; g->chunks[w++] = c;
    }
    g->nchunks = w; g->barre = 0; return 1;
}
static void sweep(struct jgc *g)
{
    for (int a = 0; a < GC_SITIOS; a++) for (int c = 0; c < GC_NCLS; c++) g->freel[a][c] = 0;
    g->free_bytes = 0; uint32_t w = 0, empty = 0; int ya = 0;
#if defined(SOMA_HILOS)
    if (g->par) { gp_barrido(g); kfree(g->par->fondo2); kfree(g->par); g->par = 0; ya = 1; }
#endif
    for (uint32_t i = 0; i < g->nchunks; i++) {
        struct gchunk *c = g->chunks[i];
        if ((i & 63) == 63) wu_tick();
        if (!c->M->n && ++empty > GC_KEEP_EMPTY) { trozo_fuera(g, c); continue; }
        if (ya && c->M->n) { c->M->n = 0; g->chunks[w++] = c; continue; }      /* SOMA_1031: este ya esta barrido */
        barre_uno(g, c, &g->free_bytes); g->chunks[w++] = c;
    }
    g->nchunks = w; barre_grandes(g);
}

int js_co_gc_roots(struct jrt *rt, const char *cur_sp);      /* web_js_co.c */
#if !defined(WEB_HOST_TEST) && (defined(__x86_64__) || defined(__aarch64__))
char *web_stack_hi(const char *sp);                          /* browser.c: tope de la pila conocida que contiene sp (0 si no) */
#endif

__attribute__((noinline)) GC_NOSAN static void gc_mark_roots(struct jrt *rt, struct jgc *g)
{
    volatile uintptr_t anchor = 0; const char *sp = (const char *)&anchor;
    __builtin_unwind_init();                                   /* vuelca a la pila los registros que conserva la llamada */
    if (rt->gc_root_lo) scan_range(g, rt->gc_root_lo, rt->gc_root_hi, 0);
    if (rt->sstack) scan_range(g, rt->sstack, rt->sstack + rt->gc_sstack_size, 0);   /* pila de ambitos */
    js_bc_raices(rt, js_gc_scan_stack);                        /* SOMA_1314: los registros de las funciones traducidas */
    if (!js_co_gc_roots(rt, sp)) g->overflow = 2;              /* pila en curso y pilas suspendidas; 2 = no se reconoce la pila: no barrer */
    if (rt->gc_outer_sp) {                                     /* marcos de quien entro en el interprete (otra pila en el nucleo) */
#if !defined(WEB_HOST_TEST) && (defined(__x86_64__) || defined(__aarch64__))
        char *top = web_stack_hi(rt->gc_outer_sp); if (!top || top - rt->gc_outer_sp > (64 << 10)) top = (char *)(((uintptr_t)rt->gc_outer_sp + 2048) & ~(uintptr_t)4095);
        scan_range(g, rt->gc_outer_sp, top, 1);
#endif
    }
}

static void mapa_haz(struct jgc *g)
{
    if (!g->nchunks) return;
    uintptr_t a = (uintptr_t)g->chunks[0] >> 16, b = (uintptr_t)g->chunks[g->nchunks - 1] >> 16; if (b - a > (1u << 20)) return;      /* mas de 64 GiB de lado a lado: como antes */
    uint32_t n = (uint32_t)(b - a) + 2; g->mapa = (struct gchunk **)kmalloc((size_t)n * sizeof *g->mapa); if (!g->mapa) return;
    memset(g->mapa, 0, (size_t)n * sizeof *g->mapa); g->mapa0 = a; g->mapan = n;
    for (uint32_t i = 0; i < g->nchunks; i++) g->mapa[((uintptr_t)g->chunks[i] >> 16) - a] = g->chunks[i];
}
static void mapa_quita(struct jgc *g) { if (g->mapa) kfree(g->mapa); g->mapa = 0; g->mapan = 0; }
/* SOMA_1311: antes de barrer: lo que quede sin dar de los trozos nuevos pasa por el barrido como cualquier hueco (y el trozo puede devolverse) */
static void avanza_cierra(struct jgc *g)
{
    for (int a = 0; a < GC_SITIOS; a++) for (int c = 0; c < GC_NCLS; c++) if (g->avanza[a][c]) { g->avanza[a][c]->nblocks = g->avanza[a][c]->tope; g->avanza[a][c] = 0; }
}
/* ------------------------------ SOMA_1343_A_LA_VEZ: marcar mientras la pagina sigue ------------------------------
 * Recorrer lo vivo de una web grande son 50 a 150 ms, y con todo parado se nota. Ahora lo hacen los ayudantes, en otros nucleos, con los scripts en marcha:
 *   ronda 0: (parado) se apuntan las raices y se pone a cero la cuenta de paginas escritas; los ayudantes siguen desde ahi.
 *   ronda n: (parado) cuando acaban: lo marcado que este en una pagina escrita desde la anterior se vuelve a mirar, y las raices otra vez. Si de ahi cuelga mucho, vuelven los
 *            ayudantes; si es poco, se termina: podar y barrer.
 * No hace falta avisar en cada escritura: que se ha escrito en una pagina lo apunta el procesador (wh_paginas). Lo nuevo no esta marcado, y se encuentra porque quien lo senala, o es una
 * raiz, o esta en una pagina escrita. Lo que muere entre medias dura una recogida mas. Sin ayudantes, sin esa cuenta o con poco que marcar, todo de una vez, como siempre. */
#define GC_RONDAS 6
#if defined(WEB_HOST_TEST)
static uint32_t gc_poco(void) { extern char *getenv(const char *); static int v = -1; if (v < 0) { const char *e = getenv("HL_GC_POCO"); v = e ? (int)wu_atoi(e) : 6000; } return (uint32_t)v; }
#define GC_POCO gc_poco()
#elif defined(SOMA_GC_PRUEBA)
#define GC_POCO 500
#else
#define GC_POCO 6000                      /* bloques que se recorren aqui antes de llamar a los ayudantes */
#endif
#if defined(SOMA_HILOS)
/* de quien es el ciclo en marcha: la cuenta de paginas escritas es una para todos los montones (cada marco tiene el suyo, y estan mezclados): si dos la leyeran, cada uno dejaria al otro sin lo suyo */
static struct jgc *s_cc;
static int cc_acaba(struct jgc *g)        /* 1 = los ayudantes han terminado (o no hay) */
{
    struct gpar *P = g->cc; if (!P) return 1;
    if (__atomic_load_n(&P->acabados, __ATOMIC_ACQUIRE) >= P->na) return 1;
    for (int i = 0; i < P->na; i++) if (P->h[i] >= 0 && wh_sigue(P->h[i]) < 0) { P->h[i] = -1; P->desborda = P->fin = 1; __atomic_add_fetch(&P->acabados, 1, __ATOMIC_SEQ_CST); }      /* se ha muerto: se repasa todo */
    return __atomic_load_n(&P->acabados, __ATOMIC_ACQUIRE) >= P->na;
}
static void cc_recoge(struct jgc *g, int tira)      /* espera a que acaben, ayudando; con tira, que lo dejen */
{
    struct gpar *P = g->cc; if (!P) return;
    if (tira) P->fin = 1; else if (!cc_acaba(g)) { __atomic_add_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); gp_marca(P, WH_N); }
    while (!cc_acaba(g)) __asm__ volatile ("pause");
    if (P->desborda || P->nf) g->overflow = 1;
    kfree(P->mapa); kfree(P->lar); kfree(P->fondo2); kfree(P); g->cc = 0;
}
/* lo que hay en g->ms, a los ayudantes, y se sigue sin esperarlos. 0 = no hay */
static int cc_lanza(struct jgc *g)
{
    int n = wh_libres(); if (n <= 0 || !g->mapa || g->msp > GP_FONDO) return 0;
    const uint64_t vivo = g->committed - g->free_bytes + g->large_bytes; { int cabe = 1 + (int)(vivo >> 26); if (n > cabe) n = cabe; }
    if (n > 2) n = 2;                                                  /* uno queda para las fotos */
    struct gpar *P = (struct gpar *)kmalloc(sizeof *P + ((size_t)GP_FONDO + (size_t)(WH_N + 1) * GP_PILA) * sizeof(struct gment)); if (!P) return 0;
    memset(P, 0, sizeof *P); P->lar = (struct glarge **)kmalloc((size_t)(g->nlarge + 1) * sizeof *P->lar); if (!P->lar) { kfree(P); return 0; }
    P->g = g; P->suelto = 1; P->cf = GP_FONDO; P->fondo = (struct gment *)(P + 1); for (int i = 0; i <= WH_N; i++) P->pila[i] = P->fondo + GP_FONDO + (size_t)i * GP_PILA;
    memcpy(P->fondo, g->ms, (size_t)g->msp * sizeof *g->ms); P->nf = g->msp; memcpy(P->lar, g->large, (size_t)g->nlarge * sizeof *P->lar); P->nlar = g->nlarge; P->lo = g->lo; P->hi = g->hi;
    P->mapa = g->mapa; P->mapa0 = g->mapa0; P->mapan = g->mapan;       /* se los queda: lo que se pida desde ahora no esta */
    for (int i = 0; i < n; i++) {
        __atomic_add_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); __atomic_add_fetch(&P->na, 1, __ATOMIC_SEQ_CST); int h = wh_lanza(gp_ayuda, P);
        if (h < 0) { __atomic_sub_fetch(&P->activos, 1, __ATOMIC_SEQ_CST); __atomic_sub_fetch(&P->na, 1, __ATOMIC_SEQ_CST); break; }
        P->h[i] = h;
    }
    if (!P->na) { kfree(P->lar); kfree(P); return 0; }
    g->msp = 0; g->mapa = 0; g->mapan = 0; g->cc = P; return 1;
}
static int suc_lee(struct jgc *g, int solo_limpia)       /* las paginas escritas desde la ultima vez, en g->suc; y se empieza de nuevo */
{
    const uintptr_t lo = g->lo & ~(uintptr_t)4095, hi = (g->hi + 4095) & ~(uintptr_t)4095; const size_t n = (hi - lo) >> 15; if (hi <= lo) return 0;
    if (!solo_limpia && g->csuc < n + 8) { if (g->suc) kfree(g->suc); g->suc = (uint8_t *)kmalloc(n + n / 4 + 64); g->csuc = g->suc ? n + n / 4 + 64 : 0; if (!g->suc) return 0; }
    if (!solo_limpia) memset(g->suc, 0, n + 8);
    return wh_paginas(lo, hi, solo_limpia ? 0 : g->suc) >= 0;
}
static inline int sucia(const struct jgc *g, uintptr_t p) { const uintptr_t k = (p - (g->lo & ~(uintptr_t)4095)) >> 12; return g->suc[k >> 3] >> (k & 7) & 1; }
/* lo marcado que esta en una pagina escrita: solo las palabras de esa pagina */
static void suc_repasa(struct jgc *g)
{
    for (uint32_t i = 0; i < g->nchunks; i++) {
        struct gchunk *c = g->chunks[i]; if (c->atomic || !c->M->n) continue;
        char *d = gc_data(c), *e = d + (size_t)c->nblocks * c->bsize; const uint32_t bs = c->bsize;
        for (uintptr_t p = (uintptr_t)d & ~(uintptr_t)4095; p < (uintptr_t)e; p += 4096) {
            if (!sucia(g, p)) continue;
            char *a = (char *)p > d ? (char *)p : d, *z = (char *)p + 4096 < e ? (char *)p + 4096 : e;
            for (uint32_t k = (uint32_t)((size_t)(a - d) / bs); k < c->nblocks; k++) {
                char *b = d + (size_t)k * bs; if (b >= z) break;
                if (c->M->m[k >> 6] >> (k & 63) & 1) scan_range(g, b > a ? b : a, b + bs < z ? b + bs : z, 0);
            }
        }
    }
    for (uint32_t i = 0; i < g->nlarge; i++) {
        struct glarge *L = g->large[i]; if (!L->mark || L->atomic) continue;
        char *d = (char *)(L + 1), *e = d + L->size;
        for (uintptr_t p = (uintptr_t)d & ~(uintptr_t)4095; p < (uintptr_t)e; p += 4096) if (sucia(g, p)) scan_range(g, (char *)p > d ? (char *)p : d, (char *)p + 4096 < e ? (char *)p + 4096 : e, 0);
    }
}
static int drena_poco(struct jgc *g, uint32_t n) { while (g->msp && !g->overflow) { if (!n--) return 0; struct gment m = g->ms[--g->msp]; scan_range(g, m.p, m.p + m.n, 0); } return !g->overflow; }      /* 0 = queda */
#else
static int cc_acaba(struct jgc *g) { (void)g; return 1; }
#endif
static void gc_mide(struct jgc *g, uint64_t t0)
{
    uint32_t ms = (uint32_t)(web_now_ms() - t0); g->ms_tot += ms; if (ms > g->ms_peor) g->ms_peor = ms; g->mide[ms < 5 ? 0 : ms < 16 ? 1 : ms < 50 ? 2 : 3]++;
    js_med[2]++; js_med[3] += ms; if (ms > js_med[4]) js_med[4] = ms; if (ms >= 16) js_med[5]++;      /* SOMA_1326 */
#if defined(WEB_HOST_TEST) && defined(SOMA_HILOS)
    g_gc_ms += ms;
#endif
}
static void marcas_fuera(struct jgc *g)
{
    for (uint32_t i = 0; i < g->nchunks; i++) memset(g->chunks[i]->M->m, 0, sizeof g->chunks[i]->M->m), g->chunks[i]->M->n = 0;
    for (uint32_t i = 0; i < g->nlarge; i++) g->large[i]->mark = 0;
}
/* las raices y lo que cuelga de ellas. poco: se puede dejar a medias para los ayudantes: 0 = ha quedado algo en g->ms */
static int gc_marca_todo(struct jrt *rt, struct jgc *g, int poco)
{
    (void)js_co_gc_vivas(rt, 2); gc_mark_roots(rt, g); if (g->overflow == 2) return 1;
#if defined(SOMA_HILOS)
    if (poco && !drena_poco(g, GC_POCO) && !g->overflow) { if (rt->al_marcar) (void)rt->al_marcar(rt, 0); return 0; }
#endif
    (void)poco; drain(g);
    for (int v = 0, mas = 1; mas; v++) {                       /* SOMA_968: las corrutinas suspendidas que alguien puede reanudar; SOMA_980: los nodos de cada arbol que alguien tiene */
        mas = js_co_gc_vivas(rt, 0);
#if defined(SOMA_HILOS)
        if (poco && mas && !drena_poco(g, GC_POCO) && !g->overflow) { if (!v && rt->al_marcar) (void)rt->al_marcar(rt, 0); return 0; }
#endif
        if (mas) drain(g);
        if (rt->al_marcar && rt->al_marcar(rt, v)) {
            mas = 1;
#if defined(SOMA_HILOS)
            if (poco && !drena_poco(g, GC_POCO) && !g->overflow) return 0;
#endif
            drain(g);
        }
    }
    return 1;
}
#if (defined(WEB_HOST_TEST) || defined(SOMA_GC_PRUEBA)) && defined(SOMA_HILOS)
/* pruebas (HL_GC_FALTA=1; en SOMA, make EXTRA_CFLAGS=-DSOMA_GC_PRUEBA=1 y 'navegador fluidez', tests/prueba_recogida_1343.py): se vuelve a marcar todo desde cero, con todo parado: lo que salga tiene que estar ya marcado. Lo que falte se habria soltado estando en uso */
uint32_t g_gc_falta, g_gc_alavez, g_gc_rondas;
static void cc_comprueba(struct jrt *rt, struct jgc *g)
{
#if defined(WEB_HOST_TEST)
    extern char *getenv(const char *); static int si = -1; if (si < 0) si = getenv("HL_GC_FALTA") != 0; if (!si) return;
#endif
    const uint32_t tot = g->nchunks * 64 + g->nlarge; uint64_t *a = (uint64_t *)kmalloc((size_t)(tot + 1) * 8); if (!a) return;
    for (uint32_t i = 0; i < g->nchunks; i++) memcpy(a + i * 64, g->chunks[i]->M->m, 512); for (uint32_t i = 0; i < g->nlarge; i++) a[g->nchunks * 64 + i] = g->large[i]->mark;
    marcas_fuera(g); (void)gc_marca_todo(rt, g, 0);
    for (uint32_t i = 0; i < g->nchunks; i++) { struct gmar *M = g->chunks[i]->M; for (int k = 0; k < 64; k++) { if (M->m[k] & ~a[i * 64 + (uint32_t)k]) g_gc_falta += gc_unos(M->m[k] & ~a[i * 64 + (uint32_t)k]); M->m[k] |= a[i * 64 + (uint32_t)k]; if (M->m[k]) M->n = 1; } }
    for (uint32_t i = 0; i < g->nlarge; i++) { if (g->large[i]->mark && !a[g->nchunks * 64 + i]) g_gc_falta++; g->large[i]->mark |= (uint8_t)a[g->nchunks * 64 + i]; }
    kfree(a); js_med[7] = g_gc_falta;
}
#endif
/* una ronda. a_la_vez: se puede dejar a los ayudantes; si no, se acaba aqui */
static void gc_ronda(struct jrt *rt, struct jgc *g, int a_la_vez)
{
    const uint64_t t0 = web_now_ms(); g->running = 1; g->msp = 0; g->overflow = 0;
#if defined(SOMA_HILOS)
    if (g->cc) cc_recoge(g, 0);
#endif
    while (barre_algo(g, ~0u, 0)) { }                          /* lo que quedara de la anterior */
    if (!g->ronda) js_codigo_suelta(rt);
    sort_large(g); mapa_haz(g);
#if defined(SOMA_HILOS)
    if (g->ronda) { if (suc_lee(g, 0)) suc_repasa(g); else { marcas_fuera(g); a_la_vez = 0; } }      /* sin saber que se ha escrito no vale lo marcado: de nuevo */
    else if (a_la_vez && !suc_lee(g, 1)) { g->cc_no = 1; a_la_vez = 0; }
    if (a_la_vez && g->ronda >= GC_RONDAS) a_la_vez = 0;
#endif
    const int todo = gc_marca_todo(rt, g, a_la_vez);
    if (g->overflow == 2) {                                    /* raices incompletas: se deshace el marcado y no se libera nada */
        marcas_fuera(g); (void)js_co_gc_vivas(rt, 2); mapa_quita(g); g->msp = 0; g->overflow = 0; g->alloc_since = 0; g->ronda = 0; g->running = 0;
#if defined(SOMA_HILOS)
        if (s_cc == g) s_cc = 0;
#endif
        return;
    }
#if defined(SOMA_HILOS)
    if (!todo) {
        if (cc_lanza(g)) {
            s_cc = g; g->ronda++; g->running = 0; gc_mide(g, t0);
#if defined(WEB_HOST_TEST) || defined(SOMA_GC_PRUEBA)
            g_gc_rondas++;
#endif
            return;
        }
        (void)gc_marca_todo(rt, g, 0);                         /* no hay nadie: se acaba aqui (lo que quedo en g->ms sigue ahi) */
    }
    if (g->ronda) js_med[6]++;
#if defined(WEB_HOST_TEST) || defined(SOMA_GC_PRUEBA)
    if (g->ronda) g_gc_alavez++;
    cc_comprueba(rt, g);
#endif
#endif
    (void)todo; (void)js_co_gc_vivas(rt, 1);
    if (rt->al_podar) rt->al_podar(rt);
    js_codigo_poda(rt); js_formas_poda(rt); censo_quita(rt);
    mapa_quita(g); avanza_cierra(g); if (g->ronda && !g->par) barre_empieza(g); else sweep(g);
    g->vez = g->ronda != 0; g->collections++; g->alloc_since = 0; g->ronda = 0;
#if defined(SOMA_HILOS)
    if (s_cc == g) s_cc = 0;
#endif

    g->live_last = g->committed - g->free_bytes + g->large_bytes;
    g->threshold = g->live_last; if (g->threshold < (8u << 20)) g->threshold = 8u << 20;   /* la siguiente recogida, cuando se haya reservado otro tanto de lo vivo */
    if (g->mcap > (1u << 20)) { kfree(g->ms); g->ms = 0; g->mcap = 0; }
    g->running = 0; gc_mide(g, t0);
}
static int gc_puede(struct jrt *rt, struct jgc *g)
{
    if (!g || g->running || g->disabled || !rt->in_task || !rt->gc_main_hi) return 0;
#if defined(WEB_HOST_TEST) && defined(__SANITIZE_ADDRESS__)
    /* Con detect_stack_use_after_return=1 ASan saca las variables locales de la pila real y un recolector conservador no puede
     * encontrarlas todas: en ese modo de prueba no se recoge. Las pruebas del recolector usan detect_stack_use_after_return=0. */
    if (__asan_get_current_fake_stack()) { g->alloc_since = 0; return 0; }
#endif
    return 1;
}
void js_gc_collect(struct jrt *rt) { struct jgc *g = (struct jgc *)rt->gc; if (gc_puede(rt, g)) gc_ronda(rt, g, 0); }      /* ya y entera */
/* 1 = compensa hacerlo a la vez */
static int cc_vale(const struct jgc *g)
{
#if defined(SOMA_HILOS)
    return !g->cc_no && !g->quar && !s_cc && g->committed - g->free_bytes + g->large_bytes >= GP_MIN / 2 && wh_libres() > 0;
#else
    (void)g; return 0;
#endif
}
static uint64_t gc_tope(struct jrt *rt, struct jgc *g)
{
    /* SOMA_1344: recogiendo a la vez que la pagina cuesta poco, y lo que se deja sin recoger es memoria ocupada: la mitad de lo vivo, y no menos de 48 MB. Con todo parado, como antes */
    if (!g->stress && (g->vez || g->live_last < (16u << 20))) { uint64_t t = g->live_last / 2, m = rt->heap_cap / 16; if (m > (48u << 20)) m = 48u << 20; if (t < m) t = m; return t; }
    uint64_t pr = g->threshold, mn = rt->heap_cap / 16; if (mn > (96u << 20)) mn = 96u << 20;   /* SOMA_974: con memoria de sobra, menos recogidas (cada una recorre todo lo vivo); SOMA_1004: eran 32 */
    if (g->live_last * 5 < rt->heap_cap) pr += g->live_last * 8 < rt->heap_cap ? pr + pr / 2 : pr / 2;   /* SOMA_1038: con ocho veces lo vivo por delante, se espera a dos veces y media */
    if (!g->stress && pr < mn) pr = mn;
    return pr;
}
static int gc_aprieta(struct jrt *rt, struct jgc *g, uint32_t want)
{
    uint64_t tot = g->committed + g->large_bytes + rt->ar.total + want;      /* cerca del tope: recoge antes de pedir mas al nucleo */
    uint64_t min = g->live_last / 8; if (min < (2u << 20)) min = 2u << 20;
    return tot + (tot >> 3) > rt->heap_cap && g->alloc_since >= min;
}
/* al pedir memoria: si toca recoger, y como */
static void gc_mira(struct jrt *rt, struct jgc *g, uint32_t want)
{
    if (g->running || g->disabled || !rt->in_task || !rt->gc_main_hi) return;
    if (gc_aprieta(rt, g, want)) { js_gc_collect(rt); return; }
    const uint64_t pr = gc_tope(rt, g);
#if defined(SOMA_HILOS)
    if (g->cc) { if (g->alloc_since >= pr && (cc_acaba(g) || g->alloc_since >= pr + pr / 2) && gc_puede(rt, g)) gc_ronda(rt, g, cc_acaba(g)); return; }      /* si no, entre tarea y tarea (js_gc_paso) */
    if (g->alloc_since >= pr - pr / 4 && cc_vale(g)) { if (gc_puede(rt, g)) gc_ronda(rt, g, 1); return; }
    if (s_cc && s_cc != g && g->live_last >= GP_MIN / 4 && g->alloc_since < pr * 2) return;      /* SOMA_1344: otro marco esta en ello: se espera el turno antes que parar la pagina */
#endif
    if (g->alloc_since >= pr) js_gc_collect(rt);
}
/* entre una tarea y otra: la ronda que toque, si los ayudantes han acabado la suya */
void js_gc_paso(struct jrt *rt)
{
#if defined(SOMA_HILOS)
    struct jgc *g = (struct jgc *)rt->gc; if (!g) return;
    if (g->barre && !g->running) { const uint64_t t = web_now_ms(); while (barre_algo(g, 32, 0) && web_now_ms() - t < 2) { } }
    if (g->cc && cc_acaba(g) && gc_puede(rt, g)) gc_ronda(rt, g, 1);
#else
    (void)rt;
#endif
}

/* SOMA_1004: en un rato libre: si ya se ha llenado un tercio de lo que haria falta para recoger */
void js_gc_ocio(struct jrt *rt)
{
    struct jgc *g = (struct jgc *)rt->gc; if (!g || g->running || g->disabled) return;
    uint64_t m = g->live_last / 3; if (m < (12u << 20)) m = 12u << 20;
    /* SOMA_1326: y si la pagina lleva tres ratos libres sin hacer casi nada, una vez, para soltar lo analizado y traducido que ya no se usa: lo de arrancar */
    const uint64_t t = web_now_ms(); if (t - rt->epoca_t >= 3000u) { rt->epoca_t = t; rt->epoca++; }
    if (g->ronda) return;                                      /* ya hay una en marcha */
    if (g->alloc_since >= m) { if (gc_puede(rt, g)) gc_ronda(rt, g, cc_vale(g)); g->quieto = 0; return; }
    if (g->alloc_since >= (8u << 20)) g->quieto = 0;
    if (g->quieto < 3 && ++g->quieto == 3 && g->live_last > (24u << 20) && gc_puede(rt, g)) gc_ronda(rt, g, cc_vale(g));
}
static struct gmar *mar_pide(struct jgc *g)
{
    if (!g->mlib) {
        struct gmar *l = (struct gmar *)kmalloc(sizeof *l * (GC_LOSA + 1)); if (!l) return 0;
        l->sig = g->losas; g->losas = l; for (int i = 1; i <= GC_LOSA; i++) { l[i].sig = g->mlib; g->mlib = &l[i]; }
    }
    struct gmar *m = g->mlib; g->mlib = m->sig; memset(m, 0, sizeof *m); return m;
}
static int add_chunk(struct jgc *g, int cls, int sitio)
{
    if (g->nchunks == g->capchunks) {
        uint32_t nc = g->capchunks ? g->capchunks * 2 : 256; struct gchunk **na = (struct gchunk **)kmalloc((size_t)nc * sizeof *na); if (!na) return 0;
        if (g->nchunks) memcpy(na, g->chunks, (size_t)g->nchunks * sizeof *na);
        if (g->chunks) kfree(g->chunks);
        g->chunks = na; g->capchunks = nc;
    }
    struct gmar *M = mar_pide(g); if (!M) return 0;
    struct gchunk *c = (struct gchunk *)gcm_pide(GC_CHUNK); if (!c) { M->sig = g->mlib; g->mlib = M; return 0; }
    memset(c, 0, GC_HDR); c->M = M; c->ep = g->ep; c->bsize = gc_cls_size(cls); c->cls = (uint8_t)cls; c->sitio = (uint8_t)sitio; c->atomic = sitio == 1; c->tope = (uint16_t)((GC_CHUNK - GC_HDR - 63) / c->bsize); c->inv = 0xFFFFFFFFu / c->bsize + 1;
    uint32_t i = g->nchunks; while (i > 0 && (uintptr_t)g->chunks[i - 1] > (uintptr_t)c) { g->chunks[i] = g->chunks[i - 1]; i--; }
    g->chunks[i] = c; g->nchunks++; g->committed += GC_CHUNK; if (g->barre && i < g->bi) g->bi++;
    if ((uintptr_t)c < g->lo) g->lo = (uintptr_t)c;
    if ((uintptr_t)c + GC_CHUNK > g->hi) g->hi = (uintptr_t)c + GC_CHUNK;
    /* SOMA_1311: enlazar aqui todos sus bloques tocaba los 64 KiB enteros antes de usar el primero */
    GC_POISON(gc_data(c), (size_t)c->tope * c->bsize); g->avanza[sitio][cls] = c; g->free_bytes += (uint64_t)c->tope * c->bsize;
    return 1;
}

/* Reserva n bytes puestos a cero (0 = sin memoria en el nucleo). atomic: el bloque no contiene punteros. */
#if defined(BANCO_PILAS)
#define js_gc_alloc js_gc_alloc_x
static
#endif
void *js_gc_alloc(struct jrt *rt, uint32_t n, int atomic)
{
    struct jgc *g = gc_get(rt); if (!g) return 0;
    int nozero = atomic == 2;                         /* SOMA_344_JS: 2 = sin punteros y sin poner a cero (cadenas: se rellenan enteras) */
    const int sitio = atomic == 3 ? 2 : atomic ? 1 : 0; atomic = sitio == 1;
    if (g->stress && rt->in_task && !g->running && ++g->stress_n >= g->stress) { g->stress_n = 0; if (!g->alavez) js_gc_collect(rt); else if (gc_puede(rt, g) && (!g->cc || cc_acaba(g))) gc_ronda(rt, g, g->ronda || cc_vale(g)); }
    if (!n) n = 1;
    if (n > GC_MAXSMALL) {
        gc_mira(rt, g, n);
        if (g->nlarge == g->caplarge) {
            uint32_t nc = g->caplarge ? g->caplarge * 2 : 256; struct glarge **na = (struct glarge **)kmalloc((size_t)nc * sizeof *na); if (!na) return 0;
            if (g->nlarge) memcpy(na, g->large, (size_t)g->nlarge * sizeof *na);
            if (g->large) kfree(g->large);
            g->large = na; g->caplarge = nc;
        }
        uint32_t sz = (n + 15u) & ~15u;
        struct glarge *L = (struct glarge *)gcm_pide(sizeof *L + sz);
        if (!L) { js_gc_collect(rt); L = (struct glarge *)gcm_pide(sizeof *L + sz); if (!L) return 0; }
        L->size = sz; L->mark = 0; L->atomic = (uint8_t)atomic; L->pad = 0; L->pad2 = 0;
        if (!nozero) memset(L + 1, 0, sz);
        if (g->nlarge && (uintptr_t)g->large[g->nlarge - 1] > (uintptr_t)L) g->large_sorted = 0;
        g->large[g->nlarge++] = L; g->large_bytes += sz + sizeof *L; g->alloc_since += sz;
        if ((uintptr_t)L < g->lo) g->lo = (uintptr_t)L;
        if ((uintptr_t)(L + 1) + sz > g->hi) g->hi = (uintptr_t)(L + 1) + sz;
        return L + 1;
    }
    int cls = gc_cls(n); void **head = &g->freel[sitio][cls]; uint32_t bs = gc_cls_size(cls);
    if (!*head) {
        if (g->barre) (void)barre_algo(g, 24, head);           /* SOMA_1343 */
        if (!*head && !g->avanza[sitio][cls]) {
            gc_mira(rt, g, GC_CHUNK);
            if (!*head && !add_chunk(g, cls, sitio)) { js_gc_collect(rt); if (!*head && !add_chunk(g, cls, sitio)) return 0; }
        }
        struct gchunk *c = g->avanza[sitio][cls];
        if (!*head && c) {
            char *b = gc_data(c) + (size_t)c->nblocks * bs; GC_UNPOISON(b, bs); if (++c->nblocks == c->tope) g->avanza[sitio][cls] = 0;
            if (!nozero) memset(b, 0, bs); else *(void **)b = 0;
            g->free_bytes -= bs; g->alloc_since += bs; return b;
        }
    }
    char *b = (char *)*head;
    GC_UNPOISON(b, bs);
    *head = lib_sig(b); if (!nozero) memset(b, 0, bs); else *(void **)b = 0;
    if (*head) __builtin_prefetch(*head, 1);                          /* SOMA_1007: el siguiente que se dara, ya en camino */   /* sin el enlace de la lista libre dentro */
    g->free_bytes -= bs; g->alloc_since += bs;
    return b;
}
#if defined(BANCO_PILAS)
/* SOMA_1326: quien ha pedido la memoria que sigue viva (tools/banco_web/memoria_js.py). Se apunta una reserva de cada 32 KB, con las llamadas que habia debajo */
#undef js_gc_alloc
static int64_t s_falta;
extern int printf(const char *, ...); extern void *realloc(void *, size_t);
void *js_gc_alloc(struct jrt *rt, uint32_t n, int atomic)
{
    void *p = js_gc_alloc_x(rt, n, atomic); const uint32_t t = n > GC_MAXSMALL ? n : gc_cls_size(gc_cls(n ? n : 1)); s_falta -= t; if (!p || s_falta > 0) return p;
    uint32_t v = 0; while (s_falta <= 0) { s_falta += 32768; v += 32768; }
    if (s_ncenso == s_ccenso) { s_ccenso = s_ccenso ? s_ccenso * 2 : 65536; s_censo = realloc(s_censo, s_ccenso * sizeof *s_censo); }
    void **f = (void **)__builtin_frame_address(0); s_censo[s_ncenso].rt = rt; s_censo[s_ncenso].p = p; s_censo[s_ncenso].n = v;
    for (int i = 0; i < 16; i++) { s_censo[s_ncenso].de[i] = f ? f[1] : 0; if (f) { void **g = (void **)f[0]; f = g > f && (char *)g < (char *)f + (1 << 20) ? g : 0; } }
    s_ncenso++; return p;
}
void js_gc_censo(struct jrt *rt)
{
    struct jgc *g = (struct jgc *)rt->gc; js_gc_collect(rt); (void)g; printf("CENSO vivo %u KB\n", js_gc_live(rt) >> 10);
    for (uint32_t i = 0; i < s_ncenso; i++) if (s_censo[i].rt == rt) { printf("CENSO %u", s_censo[i].n); for (int k = 0; k < 16; k++) printf(" %lx", (unsigned long)s_censo[i].de[k]); printf("\n"); }
}
#endif
/* SOMA_1028_AMBITOS: devolver ya un bloque pequeno que nadie mas tiene (el ambito de una llamada que no se ha quedado ninguna funcion):
 * vuelve a la lista de libres de su tamano y no cuenta para la siguiente recogida. No hace nada con los grandes ni durante una recogida.
 * Un puntero viejo en la pila de C que aun lo senale solo lo marca (el marcado es conservador): el barrido rehace las listas de libres. */
void js_gc_free(struct jrt *rt, void *p, uint32_t n)
{
    struct jgc *g = (struct jgc *)rt->gc; if (!g || !p || g->running || !n || n > GC_MAXSMALL) return;
    int cls = gc_cls(n); uint32_t bs = gc_cls_size(cls);
#ifdef GC_QUAR
    if (g->quar) {                                             /* cuarentena: no se reutiliza, y el primer acceso lo caza ASan */
        struct gchunk *c = find_chunk(g, (uintptr_t)p); if (!c || c->atomic || c->bsize != bs) __builtin_trap();
        uint32_t k = (uint32_t)(((char *)p - gc_data(c)) / c->bsize); c->dead[k >> 6] |= 1ull << (k & 63); GC_POISON(p, bs); return;
    }
#endif
    lib_pon(p, g->freel[0][cls]); g->freel[0][cls] = p; g->free_bytes += bs; g->alloc_since = g->alloc_since > bs ? g->alloc_since - bs : 0;
    GC_POISON((char *)p + sizeof(void *), bs - sizeof(void *));
}
void js_gc_free_all(struct jrt *rt)
{
    if (rt->desp) kfree(rt->desp);
    rt->desp = 0; rt->ndesp = rt->cdesp = 0;
    if (rt->formas) kfree(rt->formas);
    rt->formas = 0; rt->nformas = rt->cformas = 0; rt->fo0 = rt->fo_args[0] = rt->fo_args[1] = 0; rt->args_iter = jundef();
    struct jgc *g = (struct jgc *)rt->gc; if (!g) return;
#if defined(SOMA_HILOS)
    if (g->cc) cc_recoge(g, 1);
    if (s_cc == g) s_cc = 0;
#endif
    if (g->ronda || g->barre) marcas_fuera(g);
    sort_large(g); if (rt->al_podar) rt->al_podar(rt);           /* nadie marcado: fuera todos los de este monton */
    for (uint32_t i = 0; i < g->nchunks; i++) { GC_UNPOISON(g->chunks[i], GC_CHUNK); gcm_suelta(g->chunks[i]); }
    for (uint32_t i = 0; i < g->nlarge; i++) gcm_suelta(g->large[i]);
    if (g->chunks) kfree(g->chunks);
    if (g->large) kfree(g->large);
    if (g->ms) kfree(g->ms);
    if (g->suc) kfree(g->suc);
    while (g->losas) { struct gmar *l = g->losas; g->losas = l->sig; kfree(l); }
    kfree(g); rt->gc = 0;
}
uint32_t js_gc_count(struct jrt *rt) { struct jgc *g = (struct jgc *)rt->gc; return g ? g->collections : 0; }
uint32_t js_gc_live(struct jrt *rt) { struct jgc *g = (struct jgc *)rt->gc; if (!g) return 0; uint64_t l = g->committed - g->free_bytes + g->large_bytes; return l > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)l; }
/* SOMA_1311: cuanto para el recolector: o[0] ms en total, o[1] la peor, o[2..5] cuantas recogidas de menos de 5 ms, de 16, de 50 y mas largas */
void js_gc_pausas(struct jrt *rt, uint32_t o[6]) { struct jgc *g = (struct jgc *)rt->gc; memset(o, 0, 6 * sizeof *o); if (g) { o[0] = g->ms_tot; o[1] = g->ms_peor; memcpy(o + 2, g->mide, sizeof g->mide); } }
