/* SOMA_731_DECONSTRUCTOR: el Deconstructor de ring 3 (ver src/core/deco_abi.h). Un proceso por operacion: deshace una ROM en su
 * carpeta, o la vuelve a montar desde la carpeta, con src/apps/deco*.c y el emulador de la consola. Los archivos de la carpeta se
 * los pide y se los da al nucleo, que es quien los escribe (y comprueba donde). Capacidades: dormir y esperar un aviso. */
#include "sbxrt.h"
#include "../core/deco_abi.h"
#include "../apps/deco.h"
#include "../apps/neo_proy.h"
#include "../apps/neo_prue.h"
#include "../apps/emu_bios_libres.h"
#include "../arch/x86_64/usermode.h"

#define BAR() __asm__ volatile ("" ::: "memory")

static inline long sc2(long nr, long a, long b)
{
    long r; register long rsi __asm__("rsi") = b;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"(nr) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    return r;
}
static void espera(long ms) { (void)sc2(SYS_SOMA_ESPERA, ms, 0); }

static struct deco_ctl *const C = (struct deco_ctl *)(uintptr_t)DECO_SH_VA;
static uint8_t *const BUF = (uint8_t *)(uintptr_t)(DECO_SH_VA + DECO_BUF_OFF);

/* tlscrypto.c lo enlaza (tls_random); aqui no se crea ninguna clave: nadie lo llama */
void rng_bytes(void *p, size_t n);
void rng_bytes(void *p, size_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }

void *deco_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  deco_free(void *p) { kfree(p); }

static void pon_ruta(const char *r) { uint32_t k = 0; while (r[k] && k + 1 < sizeof C->ruta) { C->ruta[k] = r[k]; k++; } C->ruta[k] = 0; }
static int32_t pide(uint32_t que, uint32_t off, uint32_t len, uint32_t total)
{
    C->que = que; C->off = off; C->len = len; C->total = total;
    BAR();
    uint32_t s = C->pide + 1; C->pide = s;
    BAR();
    while (C->hecho != s) { espera(1000); BAR(); }
    return C->res;
}
static int k_escribe(void *ctx, const char *ruta, const uint8_t *d, uint32_t n)
{
    (void)ctx;
    if (n > DECO_ARCH_MAX) return DECO_E_ESCRIBE;
    pon_ruta(ruta);
    uint32_t off = 0;
    do {
        uint32_t k = n - off > DECO_BUF_MAX ? DECO_BUF_MAX : n - off;
        memcpy(BUF, d + off, k);
        if (pide(DECO_P_ESCRIBE, off, k, n) < 0) return DECO_E_ESCRIBE;
        off += k;
    } while (off < n);
    return 0;
}
static int k_lee(void *ctx, const char *ruta, uint8_t **d)
{
    (void)ctx;
    pon_ruta(ruta);
    int32_t r = pide(DECO_P_LEE, 0, 0, 0);
    if (r < 0) return r;
    uint32_t total = C->total;
    if (total > DECO_ARCH_MAX || (uint32_t)r > total) return DECO_E_LEE;
    uint8_t *b = (uint8_t *)kmalloc(total + 1);
    if (!b) return DECO_E_MEMORIA;
    uint32_t hechos = (uint32_t)r; memcpy(b, BUF, hechos);
    while (hechos < total) {
        pon_ruta(ruta);
        r = pide(DECO_P_LEE, hechos, 0, 0);
        if (r <= 0 || hechos + (uint32_t)r > total) { kfree(b); return DECO_E_LEE; }
        memcpy(b + hechos, BUF, (uint32_t)r); hechos += (uint32_t)r;
    }
    b[total] = 0; *d = b;
    return (int)total;
}
static int k_trozo(void *ctx, const char *ruta, uint32_t off, uint8_t *d, uint32_t n, uint32_t *total)   /* SOMA_1408_NEOGEO_PROYECTO */
{
    (void)ctx; pon_ruta(ruta);
    int32_t r = pide(DECO_P_LEE, off, 0, 0); if (r < 0) return r;
    uint32_t k = (uint32_t)r < n ? (uint32_t)r : n; if (k > DECO_BUF_MAX) return DECO_E_LEE;
    memcpy(d, BUF, k); *total = C->total; return (int)k;
}
static void k_fase(void *ctx, int fase, int pct) { (void)ctx; (void)pide(DECO_P_FASE, (uint32_t)fase, (uint32_t)pct, 0); }
static int k_cancela(void *ctx) { (void)ctx; BAR(); return C->cancelar != 0; }

/* SOMA_785_DECO_CV: la BIOS del jugador que manda el nucleo (la de la ColecoVision; SOMA_787: o la de la Neo Geo); las libres de
 * SOMA (C-BIOS), por su nombre */
static const uint8_t *g_bios; static uint32_t g_bios_n;
static const uint8_t *pide_bios(const char *nombre, uint32_t *n)
{
    const uint8_t *b = emu_bios_libre(nombre, n);
    if (b) return b;
    if (g_bios_n) { *n = g_bios_n; return g_bios; }
    return 0;
}
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = DECO_VERSION; C->magic = DECO_MAGIC; C->err[0] = 0; C->rom_nombre[0] = 0;
    C->estado = DECO_EST_TRABAJANDO;
    deco_pide_bios = pide_bios;                                         /* SOMA_784_DECO_MSX: las BIOS libres de SOMA (C-BIOS); SOMA_785: y la del jugador */
    const struct deco_req *q = (const struct deco_req *)(const void *)data;
    int r = DECO_E_FORMATO;
    struct deco_es es = { 0, k_escribe, k_lee, k_fase, k_cancela, k_trozo };
    struct deco_res res; memset(&res, 0, sizeof res);
    if (in->len >= sizeof *q && (uint64_t)sizeof *q + q->rom_n + q->ficha_n + q->bios_n == in->len) {
        g_bios = data + sizeof *q + q->rom_n + q->ficha_n; g_bios_n = q->bios_n;
        char nombre[128]; for (uint32_t k = 0; k < sizeof nombre; k++) nombre[k] = q->nombre[k];
        nombre[sizeof nombre - 1] = 0;
        if (q->op == DECO_OP_DESHACE) {
            const uint8_t *rom = data + sizeof *q;
            char *ficha = (char *)kmalloc(q->ficha_n + 1);
            if (ficha) { memcpy(ficha, rom + q->rom_n, q->ficha_n); ficha[q->ficha_n] = 0;
                         r = deco_deshace((int)q->sis, rom, q->rom_n, nombre, ficha, &es, &res, C->err, sizeof C->err);
                         kfree(ficha); }
            else r = DECO_E_MEMORIA;
            if (!r && res.previa && res.prev_w * res.prev_h * 4u <= DECO_BUF_MAX) {
                memcpy(BUF, res.previa, res.prev_w * res.prev_h * 4u);
                (void)pide(DECO_P_PREVIA, res.prev_w, res.prev_h, 0);
            }
        } else if (q->op == DECO_OP_REHACE) {
            r = deco_rehace(&es, &res, C->err, sizeof C->err);
        } else if (q->op == DECO_OP_NEO_NUEVO) {
            char pl[16]; uint32_t k = 0; for (; k < q->ficha_n && k + 1 < sizeof pl; k++) pl[k] = (char)data[sizeof *q + q->rom_n + k];   /* SOMA_1410: que plantilla */
            pl[k] = 0; r = neo_proy_nuevo(&es, nombre, pl, &res, C->err, sizeof C->err);
        }   /* SOMA_1408 */
        else if (q->op >= DECO_OP_NEO_MONTA && q->op <= DECO_OP_NEO_PRUEBA) r = neo_proy_hace((int)q->op, &es, &res, C->err, sizeof C->err);
    }
    uint32_t v[] = { res.codigo_archivos, res.instrucciones, res.datos, res.graficos, res.tiles_rom, res.tiles_vistos, res.tiles_fuera,
                     res.sprites, res.fondos, res.paletas, res.musicas, res.ondas, res.ejecutado, res.rom_tam };
    for (uint32_t i = 0; i < 16; i++) C->cuenta[i] = i < sizeof v / sizeof v[0] ? v[i] : 0;
    C->identica = res.identica; C->cambios = res.cambios; C->archivos = res.archivos; C->bytes = res.bytes;
    for (uint32_t k = 0; k < sizeof C->rom_nombre; k++) { C->rom_nombre[k] = res.rom_nombre[k]; if (!res.rom_nombre[k]) break; }
    C->rom_nombre[sizeof C->rom_nombre - 1] = 0;
    deco_res_libera(&res);
    C->resultado = r;
    BAR();
    C->estado = DECO_EST_ACABADO;
    return 0;
}
