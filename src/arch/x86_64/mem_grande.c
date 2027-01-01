/* SOMA_1637_BLOQUES_GRANDES: ver mem_grande.h */
#include <stdint.h>
#include <stddef.h>
#include "mem_grande.h"
#include "pmm.h"
#include "vmm.h"
#include "mem.h"

#define M2   0x200000ULL
#define FL   (VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX)
#define COLA 64u                              /* octetos de control tras lo pedido, como en el monton */
#define COLA_V 0xA5u

/* Lo que se entrega no empieza en la frontera de 2 MiB, sino `sal` paginas despues, distintas de un bloque a otro. Alineados todos igual (y la memoria de la tarjeta grafica tambien lo
 * esta), al copiar de uno a otro las dos paginas caian en el mismo sitio de la TLB y de la cache y se echaban la una a la otra: en QEMU, volcar la pantalla pasaba de 6 ms a 80 */
#define SALTOS 7u
struct gr { uint64_t req, ms; uint32_t ran, nran, pags; uint8_t dueno, est, sal; };   /* est: 0 libre, 1 vivo, 2 guardado */
static struct gr g_b[GR_BLOQUES];
static uint16_t g_de[GR_RANURAS];             /* ranura donde empieza un bloque -> bloque + 1 */
static uint8_t g_ocup[GR_RANURAS];            /* 1 = es de un bloque (con su hueco de detras) */
static uint32_t g_tabla[GR_RANURAS];          /* marco de la tabla de 4 KiB de esa ranura mientras tiene una pagina de 2 MiB: se guarda, no se devuelve (un
                                               * nucleo secundario podria estar recorriendola antes de vaciar su TLB) */
static uint64_t g_ini; static uint32_t g_tope; static struct gr_cuenta g_c;

static uint8_t *dir(uint32_t ran) { return (uint8_t *)(uintptr_t)(g_ini + (uint64_t)ran * M2); }
void gr_inicia(uint64_t ventana) { if (ventana && vmm_entrada_2m(ventana)) g_ini = ventana; }   /* la tabla de arriba, ya: cada proceso copia la PML4 al crearse */
int gr_es(const void *p) { uint64_t a = (uint64_t)(uintptr_t)p; return g_ini && a >= g_ini && a < g_ini + GR_RANURAS * M2; }
static uint8_t *cara(const struct gr *b) { return dir(b->ran) + b->sal * 4096u; }
static uint32_t cola(const struct gr *b) { uint64_t r = (uint64_t)(b->pags - b->sal) * 4096u - b->req; return r < COLA ? (uint32_t)r : COLA; }

static void quita(uint32_t ran, uint32_t n)   /* las n primeras paginas de la ranura */
{
    uint64_t *pd = vmm_entrada_2m((uint64_t)(uintptr_t)dir(ran)), va = (uint64_t)(uintptr_t)dir(ran);
    if (!pd || !(*pd & VMM_FLAG_PRESENT)) return;
    if (*pd & VMM_FLAG_2M) {
        uint64_t f = *pd & 0x000FFFFFFFE00000ULL;
        vmm_pon_2m(va, g_tabla[ran] ? (uint64_t)g_tabla[ran] << 12 | VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE : 0); g_tabla[ran] = 0;
        pmm_free_2m((uintptr_t)f); g_c.grandes--;
        return;
    }
    for (uint32_t i = 0; i < n; i++) { uint64_t f = vmm_virt_to_phys(va + i * 4096u); if (f) { vmm_unmap_page(va + i * 4096u); pmm_free_frame((uintptr_t)f); } }
}
static int pon(uint32_t ran, uint32_t n)
{
    uint64_t va = (uint64_t)(uintptr_t)dir(ran);
    if (n == 512) {
        uint64_t *pd = vmm_entrada_2m(va); uintptr_t f = pd ? pmm_alloc_2m() : 0;
        if (f) {
            g_tabla[ran] = *pd & VMM_FLAG_PRESENT ? (uint32_t)((*pd & 0x000FFFFFFFFFF000ULL) >> 12) : 0;
            vmm_pon_2m(va, f | FL | VMM_FLAG_2M); g_c.grandes++;
            return 1;
        }
    }
    for (uint32_t i = 0; i < n; i++) {
        uintptr_t f = pmm_alloc_frame_high();
        if (f && vmm_map_page(va + i * 4096u, f, FL) == 0) continue;
        if (f) pmm_free_frame(f);
        quita(ran, i);
        return 0;
    }
    return 1;
}
static void fuera(uint32_t k)                 /* el bloque k deja de existir */
{
    struct gr *b = &g_b[k];
    for (uint32_t r = 0, n = b->pags; n; r++) { uint32_t q = n > 512 ? 512 : n; quita(b->ran + r, q); n -= q; }
    for (uint32_t r = 0; r < b->nran; r++) g_ocup[b->ran + r] = 0;
    g_de[b->ran] = 0; g_c.proyectado -= (uint64_t)b->pags * 4096u; g_c.devuelto += (uint64_t)b->pags * 4096u; b->est = 0;
}
static void tira(uint32_t k) { g_c.guardado -= (uint64_t)g_b[k].pags * 4096u; fuera(k); }
void gr_vacia(void) { for (uint32_t k = 0; k < g_tope; k++) if (g_b[k].est == 2) tira(k); }
void gr_caduca(uint64_t ms) { if (g_c.guardado) for (uint32_t k = 0; k < g_tope; k++) if (g_b[k].est == 2 && ms - g_b[k].ms >= GR_GUARDA_MS) tira(k); }

static void *entrega(struct gr *b, size_t n, uint8_t dueno)
{
    b->req = n; b->dueno = dueno; b->est = 1; g_c.vivos++; g_c.usado += (uint64_t)b->pags * 4096u;
    uint8_t *p = cara(b); memset(p - COLA, (int)COLA_V, COLA); memset(p + n, (int)COLA_V, cola(b));      /* por delante tambien: ahi no hay hueco sin proyectar */
    return p;
}
static int hueco(uint32_t n, uint32_t *out)     /* el primero: las tablas de paginas de esas ranuras ya estan hechas, y no se devuelven */
{
    for (uint32_t r = 0, k = 0; r < GR_RANURAS; r++) { k = g_ocup[r] ? 0 : k + 1; if (k == n) { *out = r + 1 - n; return 1; } }
    return 0;
}
static void *nuevo(size_t n, uint32_t pags, uint8_t dueno)
{
    uint32_t k = 0, ran; while (k < GR_BLOQUES && g_b[k].est) k++;
    uint32_t sal = 1 + k % SALTOS; pags += sal;
    if (pags % 512 >= 384) pags = (pags + 511) & ~511u;            /* le falta poco para otra pagina de 2 MiB: entera (menos de 512 KiB de mas) */
    uint32_t nran = pags / 512 + 1;           /* la ultima, a medias o vacia: siempre queda un hueco sin proyectar detras */
    if (k == GR_BLOQUES) return 0;
    if (!hueco(nran, &ran)) return 0;
    for (uint32_t r = 0, q = pags; q; r++) {
        uint32_t m = q > 512 ? 512 : q;
        if (!pon(ran + r, m)) { while (r--) quita(ran + r, 512); return 0; }
        q -= m;
    }
    for (uint32_t r = 0; r < nran; r++) g_ocup[ran + r] = 1;
    struct gr *b = &g_b[k]; b->ran = ran; b->nran = nran; b->pags = pags; b->sal = (uint8_t)sal; g_de[ran] = (uint16_t)(k + 1); if (k >= g_tope) g_tope = k + 1;
    g_c.proyectado += (uint64_t)pags * 4096u;
    return entrega(b, n, dueno);
}
void *gr_pide(size_t n, uint8_t dueno, size_t margen, uint64_t ms)
{
    if (!g_ini || n < GR_MINIMO || n > GR_RANURAS / 2 * M2) return 0;
    gr_caduca(ms);
    uint32_t pags = (uint32_t)((n + 8 + 4095) / 4096);
    uint32_t mejor = GR_BLOQUES;                                   /* uno guardado que valga sin sobrarle mas de un cuarto */
    for (uint32_t k = 0; k < g_tope; k++) if (g_b[k].est == 2 && g_b[k].pags - g_b[k].sal >= pags && g_b[k].pags - pags <= pags / 4 + 128 && (mejor == GR_BLOQUES || g_b[k].pags < g_b[mejor].pags)) mejor = k;
    if (mejor < GR_BLOQUES) { g_c.guardado -= (uint64_t)g_b[mejor].pags * 4096u; return entrega(&g_b[mejor], n, dueno); }
    for (int v = 0; v < 2; v++) {
        if ((uint64_t)(pags + SALTOS) * 4096u <= margen) { void *p = nuevo(n, pags, dueno); if (p) return p; }
        if (!g_c.guardado) return 0;
        margen += g_c.guardado; gr_vacia();                        /* sin sitio: lo guardado, fuera, y otra vez */
    }
    return 0;
}
int gr_suelta(void *p, size_t tope, uint64_t ms)
{
    uint64_t o = (uint64_t)(uintptr_t)p - g_ini; uint32_t ran = (uint32_t)(o / M2);
    if (!g_de[ran]) return 0;
    uint32_t k = (uint32_t)g_de[ran] - 1; struct gr *b = &g_b[k]; if (b->est != 1 || (uint8_t *)p != cara(b)) return 0;
    int bien = 1; const uint8_t *q = (const uint8_t *)p + b->req; for (uint32_t i = 0, c = cola(b); i < c; i++) if (q[i] != COLA_V) bien = -1;
    q = (const uint8_t *)p - COLA; for (uint32_t i = 0; i < COLA; i++) if (q[i] != COLA_V) bien = -1;
    uint64_t oct = (uint64_t)b->pags * 4096u; g_c.vivos--; g_c.usado -= oct;
    gr_caduca(ms);
    if (oct > tope) { fuera(k); return bien; }
    while (g_c.guardado + oct > tope) {                            /* no cabe entre lo guardado: fuera lo mas viejo */
        uint32_t v = GR_BLOQUES; for (uint32_t i = 0; i < g_tope; i++) if (g_b[i].est == 2 && (v == GR_BLOQUES || g_b[i].ms < g_b[v].ms)) v = i;
        if (v == GR_BLOQUES) break;
        tira(v);
    }
    b->est = 2; b->ms = ms; b->req = 0; g_c.guardado += oct;
    return bien;
}
void gr_cuentas(struct gr_cuenta *c) { *c = g_c; }
void gr_duenos(uint64_t out[256], uint32_t bl[256]) { for (uint32_t k = 0; k < g_tope; k++) if (g_b[k].est == 1) { out[g_b[k].dueno] += (uint64_t)g_b[k].pags * 4096u; if (bl) bl[g_b[k].dueno]++; } }
int gr_comprueba(void)
{
    int mal = 0; uint64_t vivos = 0, usado = 0, guardado = 0, grandes = 0; uint32_t ran = 0, oc = 0;
    for (uint32_t k = 0; k < GR_BLOQUES; k++) {
        const struct gr *b = &g_b[k]; if (!b->est) continue;
        if (k >= g_tope || b->nran != b->pags / 512 + 1 || b->ran + b->nran > GR_RANURAS || g_de[b->ran] != k + 1) { mal++; continue; }
        ran += b->nran; if (b->est == 1) { vivos++; usado += (uint64_t)b->pags * 4096u; } else guardado += (uint64_t)b->pags * 4096u;
        for (uint32_t r = 0; r < b->nran; r++) {
            uint64_t va = (uint64_t)(uintptr_t)dir(b->ran + r), *pd = vmm_entrada_2m(va); uint32_t n = b->pags - r * 512; if (n > 512) n = 512;
            if (!g_ocup[b->ran + r]) mal++;
            if (pd && (*pd & VMM_FLAG_PRESENT) && (*pd & VMM_FLAG_2M)) { grandes++; if (n != 512) mal++; continue; }
            if (n && (!vmm_virt_to_phys(va) || !vmm_virt_to_phys(va + (uint64_t)(n - 1) * 4096u))) mal++;
            if (n < 512 && vmm_virt_to_phys(va + (uint64_t)n * 4096u)) mal++;             /* el hueco de detras, sin proyectar */
        }
        if (b->est == 1) { const uint8_t *q = cara(b) + b->req; for (uint32_t i = 0, c = cola(b); i < c; i++) if (q[i] != COLA_V) { mal++; break; }
                           q = cara(b) - COLA; for (uint32_t i = 0; i < COLA; i++) if (q[i] != COLA_V) { mal++; break; } }
    }
    for (uint32_t r = 0; r < GR_RANURAS; r++) oc += g_ocup[r];
    return mal + (oc != ran) + (vivos != g_c.vivos) + (usado != g_c.usado) + (guardado != g_c.guardado) + (grandes != g_c.grandes) + (usado + guardado != g_c.proyectado);
}
