/* SOMA_588_COMPRESOR_AISLADO: el Compresor de ring 3 (ver src/core/arc_abi.h). Un proceso por operacion: abre (reconoce y lista)
 * o saca entradas de un archivo comprimido con src/apps/arc_motor.c. Los bytes del archivo los pide al nucleo; lo que sale de cada
 * entrada se lo da al nucleo, que lo escribe donde el decida. Capacidades: dormir y esperar un aviso del nucleo. */
#include "sbxrt.h"
#include "../core/arc_abi.h"
#include "../apps/arc_motor.h"
#include "../arch/x86_64/usermode.h"

#define BAR() __asm__ volatile ("" ::: "memory")

static inline long sc2(long nr, long a, long b)
{
    long r; register long rsi __asm__("rsi") = b;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"(nr) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    return r;
}
static void espera(long ms) { (void)sc2(SYS_SOMA_ESPERA, ms, 0); }

static struct arcs_ctl *const C = (struct arcs_ctl *)(uintptr_t)ARCS_SH_VA;
static uint8_t *const BUF = (uint8_t *)(uintptr_t)(ARCS_SH_VA + ARCS_BUF_OFF);

/* tlscrypto.c lo enlaza (tls_random); aqui no se cifra nada ni se crea ninguna clave: nadie lo llama */
void rng_bytes(void *p, size_t n);
void rng_bytes(void *p, size_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }

void *arc_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  arc_free(void *p) { kfree(p); }

/* una peticion al nucleo; devuelve su respuesta */
static int32_t pide(uint32_t que, uint32_t i, uint32_t len, int32_t r, uint64_t off)
{
    C->que = que; C->i = i; C->len = len; C->r = r; C->off = off;
    BAR();
    uint32_t s = C->pide + 1; C->pide = s;
    BAR();
    while (C->hecho != s) { espera(1000); BAR(); }
    return C->res;
}

/* ---------------------------------------------------------------- leer el archivo, con una ventana de 1 MiB */
static uint64_t g_tam, g_vbase; static uint32_t g_vlen; static uint8_t *g_ven;
static int trae(uint64_t off, uint32_t n)                    /* los bytes [off, off+n) a BUF; leidos o <0 */
{
    int32_t k = pide(ARCS_P_LEE, 0, n, 0, off);
    return k < 0 || (uint32_t)k > n ? -1 : k;
}
static int lee(void *ctx, uint64_t off, void *bv, uint32_t n)
{
    (void)ctx;
    uint8_t *b = (uint8_t *)bv;
    if (off >= g_tam) return 0;
    if (n > g_tam - off) n = (uint32_t)(g_tam - off);
    uint32_t h = 0;
    while (h < n) {
        uint64_t o = off + h;
        if (!(g_vlen && o >= g_vbase && o < g_vbase + g_vlen)) {   /* fuera de la ventana: se trae la que empieza aqui */
            uint64_t q = g_tam - o; uint32_t m = q < ARCS_BUF_MAX ? (uint32_t)q : ARCS_BUF_MAX;
            int k = trae(o, m);
            if (k <= 0) { g_vlen = 0; return h ? (int)h : -1; }
            memcpy(g_ven, BUF, (uint32_t)k); g_vbase = o; g_vlen = (uint32_t)k;
        }
        uint32_t a = (uint32_t)(o - g_vbase), c = g_vlen - a;
        if (c > n - h) c = n - h;
        memcpy(b + h, g_ven + a, c); h += c;
    }
    return (int)h;
}
static int prog(void *ctx, uint64_t n) { (void)ctx; C->leidos = C->leidos + n; BAR(); return C->cancelar != 0; }
static int infla(void *ctx, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *u, uint32_t *h)
{ (void)ctx; return ainf_paso(z, in, n, fin, out, cap, u, h); }
static void *g_trabajo;
static int vdec(void *ctx, struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin, uint32_t *u, uint32_t *h)
{
    (void)ctx;
    if (!g_trabajo) { g_trabajo = kmalloc(AV_TRABAJO); if (!g_trabajo) { *u = 0; *h = 0; return AV_E_ESTADO; } }
    return arc_vdec(v, buf, hist, cap, in, n, fin, u, h, g_trabajo, AV_TRABAJO);
}

/* ---------------------------------------------------------------- lo que sale, al nucleo */
static int k_quiere(void *ctx, uint32_t i) { (void)ctx; return pide(ARCS_P_QUIERE, i, 0, 0, 0); }
static int k_sale(void *ctx, const uint8_t *p, uint32_t n)
{
    (void)ctx;
    while (n) {
        uint32_t k = n > ARCS_BUF_MAX ? ARCS_BUF_MAX : n;
        memcpy(BUF, p, k);
        int32_t r = pide(ARCS_P_SALE, 0, k, 0, 0);
        if (r) return r;
        p += k; n -= k;
    }
    return 0;
}
static int k_hecha(void *ctx, uint32_t i, int r) { (void)ctx; return pide(ARCS_P_HECHA, i, 0, r, 0); }
static void k_falla(void *ctx, uint32_t i, int r) { (void)ctx; (void)pide(ARCS_P_FALLA, i, 0, r, 0); }
static void k_total(void *ctx, uint64_t t) { (void)ctx; (void)pide(ARCS_P_TOTAL, 0, 0, 0, t); }
static int k_cancelado(void *ctx) { (void)ctx; BAR(); return C->cancelar != 0; }
static void k_explica(void *ctx, const char *a)
{
    (void)ctx;
    uint32_t k = 0; for (; a[k] && k + 1 < sizeof C->texto; k++) C->texto[k] = a[k];
    C->texto[k] = 0;
    (void)pide(ARCS_P_EXPLICA, 0, 0, 0, 0);
}

static int devuelve_lista(const struct arc_lista *l)
{
    uint32_t t = arcm_lista_tam(l);
    if (!t || t > ARCS_LISTA_MAX) return ARC_E_LIMITE;
    uint8_t *b = (uint8_t *)kmalloc(t);
    if (!b) return ARC_E_MEMORIA;
    if (arcm_lista_pon(l, b, t) != t) { kfree(b); return ARC_E_MEMORIA; }
    int r = 0;
    for (uint32_t o = 0; o < t && !r; ) {
        uint32_t k = t - o > ARCS_BUF_MAX ? ARCS_BUF_MAX : t - o;
        memcpy(BUF, b + o, k);
        r = pide(ARCS_P_LISTA, 0, k, (int32_t)t, o);
        o += k;
    }
    kfree(b);
    return r;
}

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = ARCS_VERSION; C->magic = ARCS_MAGIC; C->err[0] = 0;
    const struct arcs_req *q = (const struct arcs_req *)(const void *)data;
    int r = ARC_E_FORMATO, fm = ARC_DESCONOCIDO;
    C->estado = ARCS_E_TRABAJANDO;
    g_ven = (uint8_t *)kmalloc(ARCS_BUF_MAX);
    if (in->len >= sizeof *q && g_ven && (uint64_t)sizeof *q + q->lista_len + q->sel_len == in->len) {
        char nombre[256], clave[256];
        for (uint32_t k = 0; k < sizeof nombre; k++) nombre[k] = q->nombre[k];
        for (uint32_t k = 0; k < sizeof clave; k++) clave[k] = q->clave[k];
        nombre[sizeof nombre - 1] = 0; clave[sizeof clave - 1] = 0;
        g_tam = q->tam;
        struct arc_io io; memset(&io, 0, sizeof io);
        io.lee = lee; io.tam = g_tam; io.infla = infla; io.prog = prog; io.vdec = vdec; io.ventana_max = ARC_VENTANA_MAX;
        struct arcm_sal s = { 0, k_quiere, k_sale, k_hecha, k_falla, k_total, k_cancelado, k_explica };
        struct arc_lista l; arc_lista_ini(&l, ARC_DESCONOCIDO);
        if (q->op == ARCS_ABRE) {
            r = arcm_abre(&io, nombre, q->con_clave ? clave : 0, &fm, &l, &s, C->err, sizeof C->err);
            if (!r) r = devuelve_lista(&l);
        } else if (q->op == ARCS_SACA) {
            const uint8_t *lb = data + sizeof *q, *sel = q->sel_len ? lb + q->lista_len : 0;
            fm = q->formato;
            r = arcm_lista_de(&l, lb, q->lista_len);
            if (!r && sel && q->sel_len != l.n) r = ARC_E_FORMATO;
            if (!r) r = arcm_saca(&io, fm, nombre, &l, sel, q->con_clave ? clave : 0, &s, C->err, sizeof C->err);
        }
        arc_lista_libera(&l);
        for (uint32_t k = 0; k < sizeof clave; k++) ((volatile char *)clave)[k] = 0;
    }
    C->formato = fm; C->resultado = r;
    BAR();
    C->estado = ARCS_E_ACABADO;
    return 0;
}
