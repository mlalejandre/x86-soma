/* SOMA_1614_INTEL_CAMBIO: prueba de anfitrion del controlador de la Intel (src/arch/x86_64/pc_intel.c) con una grafica simulada como la del
 * T480s (los valores son los de su GRAFICA.TXT), y de las cuentas de fb_cambio.h con TRES memorias y un panel que cambia en el retrazado.
 *   - todo lo que no este como se espera se rechaza sin haber escrito ni un registro ni una entrada de la tabla;
 *   - la tabla: lo que esta, se deja; lo vacio, se pone; lo que apunta a otro sitio, no se toca;
 *   - la prueba de arranque detecta un panel que no obedece y acaba siempre pidiendo la primera memoria;
 *   - miles de cuadros a cualquier ritmo: nunca se escribe en la memoria que el panel ensena ni en la pedida, y lo que se ve es siempre un
 *     cuadro entero, igual que el dibujo de ese momento. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define PC_INTEL_PRUEBA
#include "pc_intel.c"
#include "fb_cambio.h"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 12) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

enum { ENT = 65536 };
struct maq { uint32_t pci2[64]; struct { uint32_t off, v; } reg[64]; int nreg; uint64_t gtt[ENT]; int escr_reg, escr_gtt, sordo, vaciada; uint64_t us; uint32_t pedida, viva; uint64_t cuadro; };
static uint32_t *reg(struct maq *m, uint32_t off) { for (int i = 0; i < m->nreg; i++) if (m->reg[i].off == off) return &m->reg[i].v; m->reg[m->nreg].off = off; m->reg[m->nreg].v = 0; return &m->reg[m->nreg++].v; }
static void panel(struct maq *m) { const uint64_t c = m->us / 16670u; if (c != m->cuadro) { m->cuadro = c; if (!m->sordo) m->viva = m->pedida; } }
static uint32_t f_pci(void *c, uint32_t dev, uint32_t off) { struct maq *m = c; return dev == 2 ? m->pci2[(off & 0xFCu) >> 2] : 0xFFFFFFFFu; }
static uint32_t f_lee(void *c, uint32_t off) { struct maq *m = c; panel(m); return off == PLANE_SURFLIVE ? (m->viva | 0x20u) : *reg(m, off); }   /* 0x20: asi lo leyo la sonda en el portatil */
static void f_pon(void *c, uint32_t off, uint32_t v) { struct maq *m = c; panel(m); if (off == GFX_FLSH_CNTL) m->vaciada++; else m->escr_reg++; *reg(m, off) = v; if (off == PLANE_SURF) m->pedida = v; }
static uint64_t f_gtt(void *c, uint32_t i) { struct maq *m = c; return i < ENT ? m->gtt[i] : 1; }
static void f_gtt_pon(void *c, uint32_t i, uint64_t v) { struct maq *m = c; m->escr_gtt++; if (i < ENT) m->gtt[i] = v; }
static void f_espera(void *c, uint32_t us) { struct maq *m = c; m->us += us; }
/* el T480s, con `hasta` entradas de la tabla puestas */
static void t480s(struct maq *m, uint32_t hasta)
{
    memset(m, 0, sizeof *m);
    m->pci2[0] = 0x59178086u; m->pci2[1] = 0x00100007u; m->pci2[2] = 0x03000007u; m->pci2[4] = 0xEB000004u; m->pci2[6] = 0xA000000Cu;
    m->pci2[0x50 >> 2] = 0x01C1u; m->pci2[0x5C >> 2] = 0x9A800001u;
    *reg(m, PLANE_CTL) = 0x84000000u; *reg(m, PLANE_STRIDE) = 0x78u; *reg(m, PLANE_SIZE) = (1079u << 16) | 1919u; *reg(m, PSR_CTL) = 0x00100001u; *reg(m, PSR2_CTL) = 0x00002811u;
    for (uint32_t i = 0; i < hasta; i++) m->gtt[i] = 0x9A800001ull + (uint64_t)i * 4096u;
}
#define FB 0xA0000000ull
static int prep(struct maq *m, struct pi_estado *e) { struct pi_acceso a = { f_pci, f_lee, f_pon, f_gtt, f_gtt_pon, f_espera, m }; return pi_prepara(&a, e, 1920, 1080, 7680, FB); }

static struct maq m;
/* la pantalla simulada para las cuentas */
enum { W = 96, H = 64, CUR = 7 };
static uint32_t dib[W * H], mem[3][W * H]; static struct cb_rect suc[80]; static int nsuc;
static uint32_t sem = 777u; static uint32_t azar(void) { sem = sem * 1664525u + 1013904223u; return sem >> 8; }
static void ensucia(void *c, int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)c; if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (x + w > W) w = W - x; if (y + h > H) h = H - y; if (w <= 0 || h <= 0) return;
    if (nsuc < 80) { suc[nsuc].x0 = x; suc[nsuc].y0 = y; suc[nsuc].x1 = x + w; suc[nsuc].y1 = y + h; nsuc++; }
    else { suc[0].x0 = 0; suc[0].y0 = 0; suc[0].x1 = W; suc[0].y1 = H; nsuc = 1; }
}
static void encima(uint32_t *d, int px, int py) { for (int j = 0; j < CUR; j++) for (int i = 0; i < CUR; i++) { int x = px + i, y = py + j; if (x >= 0 && y >= 0 && x < W && y < H) d[y * W + x] = 0xFFFFFFu; } }

int main(void)
{
    struct pi_estado e; struct pi_acceso a = { f_pci, f_lee, f_pon, f_gtt, f_gtt_pon, f_espera, &m };
    const uint32_t FIN = (2u * 8u * MIB + 7680u * 1080u + 4095u) / 4096u;
    /* la memoria entera ya en la tabla: no se escribe nada */
    t480s(&m, 8192); CK(prep(&m, &e) == 0 && e.ok, "el T480s, con la tabla puesta");
    CK(e.sup[0] == 0 && e.sup[1] == 8 * MIB && e.sup[2] == 16 * MIB && e.hueco == 8 * MIB && e.tuberia == 0, "superficies %x %x %x", e.sup[0], e.sup[1], e.sup[2]);
    CK(m.escr_reg == 0 && m.escr_gtt == 0 && e.gtt_ya == FIN && e.gtt_puestas == 0, "sin escribir nada (%d, %d)", m.escr_reg, m.escr_gtt);
    /* solo la pantalla del firmware: se ponen las que faltan, seguidas, y ninguna mas */
    t480s(&m, 2025); CK(prep(&m, &e) == 0 && e.gtt_ya == 2025 && e.gtt_puestas == FIN - 2025 && m.escr_gtt == (int)(FIN - 2025) && m.vaciada, "la tabla a medias (%u ya, %u puestas)", e.gtt_ya, e.gtt_puestas);
    { int mal = 0; for (uint32_t i = 0; i < FIN; i++) mal += m.gtt[i] != 0x9A800001ull + (uint64_t)i * 4096u; for (uint32_t i = FIN; i < ENT; i++) mal += m.gtt[i] != 0; CK(!mal && FIN * 4096ull <= 24ull * MIB, "%d entradas mal", mal); }
    CK(m.escr_reg == 0, "preparar no cambia ningun registro");
    /* solo mirar */
    t480s(&m, 2025); { struct pi_acceso s = a; s.gtt_pon = 0; CK(pi_prepara(&s, &e, 1920, 1080, 7680, FB) == 0 && !e.ok && e.gtt_faltan == FIN - 2025 && !m.escr_gtt && !m.escr_reg, "solo mirar no escribe ni lo da por listo"); }
    /* la prueba */
    t480s(&m, 8192); (void)prep(&m, &e); CK(pi_prueba(&a, &e) == 0 && m.pedida == 0 && pi_visible(&a, &e) == 0 && e.tardo_us <= 16800u, "el panel obedece (%u us)", e.tardo_us);
    t480s(&m, 8192); m.sordo = 1; (void)prep(&m, &e); CK(pi_prueba(&a, &e) == PI_NO_OBEDECE && m.pedida == 0, "un panel que no obedece: se vuelve a la primera");
    t480s(&m, 8192); (void)prep(&m, &e); m.viva = m.pedida = 0x123000u; CK(pi_prueba(&a, &e) == PI_NO_OBEDECE && m.pedida == 0, "si ensena otra cosa, no");
    pi_ensena(&a, &e, 3); pi_ensena(&a, &e, -1); CK(m.pedida == 0, "una memoria que no existe no se pide");
    /* lo que se rechaza, sin escribir nada */
#define NO(que, r, ...) do { t480s(&m, 2025); __VA_ARGS__; int q = prep(&m, &e); CK(q == (r) && !e.ok, "%s: %d", que, q); CK(!m.escr_reg && !m.escr_gtt, "%s: ha escrito", que); pi_ensena(&a, &e, 1); CK(!m.escr_reg, "%s: y no se puede usar", que); } while (0)
    NO("otra marca", PI_NO_INTEL, m.pci2[0] = 0x73BF1002u); NO("otra generacion", PI_NO_INTEL, m.pci2[0] = 0x9A498086u); NO("registros sin activar", PI_NO_INTEL, m.pci2[1] = 0);
    NO("otra tuberia tambien", PI_TUBERIAS, *reg(&m, PLANE_CTL + 0x1000u) = 0x84000000u); NO("un segundo plano", PI_TUBERIAS, *reg(&m, PLANE_CTL + 0x100u) = 0x84000000u); NO("nada encendido", PI_TUBERIAS, *reg(&m, PLANE_CTL) = 0);
    NO("en teselas", PI_PLANO, *reg(&m, PLANE_CTL) |= 1u << 10); NO("girada", PI_PLANO, *reg(&m, PLANE_CTL) |= 1u); NO("16 bits", PI_PLANO, *reg(&m, PLANE_CTL) = 0x8E000000u); NO("comprimida", PI_PLANO, *reg(&m, PLANE_CTL) |= 1u << 15);
    NO("cambios sin retrazado", PI_PLANO, *reg(&m, PLANE_CTL) |= 1u << 9); NO("otro paso", PI_PLANO, *reg(&m, PLANE_STRIDE) = 0x80u); NO("otro tamano", PI_PLANO, *reg(&m, PLANE_SIZE) = 0); NO("desplazada", PI_PLANO, *reg(&m, PLANE_OFFSET) = 4u);
    NO("FBC", PI_AHORRO, *reg(&m, FBC_CTL) = 0x80000000u); NO("PSR", PI_AHORRO, *reg(&m, PSR_CTL) |= 0x80000000u); NO("PSR2", PI_AHORRO, *reg(&m, PSR2_CTL) |= 0x80000000u);
    NO("otra memoria", PI_MEMORIA, m.pci2[6] = 0xB000000Cu); NO("fuera de la reservada", PI_MEMORIA, m.gtt[0] = 0x50000001u); NO("sin tabla", PI_MEMORIA, m.gtt[0] = 0);
    NO("16 MiB", PI_SITIO, m.pci2[0x50 >> 2] = 0xF3C1u); NO("la zona de la grafica llega antes", PI_SITIO, *reg(&m, STOLEN_RESERVED) = 0x9B800001u);
    NO("la tabla apunta a otro sitio", PI_TABLA, m.gtt[3000] = 0x12345001u); NO("en la ultima", PI_TABLA, m.gtt[FIN - 1] = 0x12345001u);
    t480s(&m, 2025); m.gtt[FIN] = 0x12345001u; *reg(&m, STOLEN_RESERVED) = 0x9C000001u; CK(prep(&m, &e) == 0 && m.gtt[FIN] == 0x12345001u, "lo de despues de la tercera no se mira ni se toca");
    CK(pi_prepara(&a, &e, 1920, 1080, 8192, FB) == PI_PLANO && pi_prepara(&a, &e, 0, 0, 0, FB) == PI_PLANO, "medidas raras");
    for (int r = -10; r <= 0; r++) CK(pi_motivo(r)[0] && strcmp(pi_motivo(r), "motivo sin nombre"), "motivo %d", r);

    /* tres memorias, un panel de 60 Hz y cuadros a cualquier ritmo */
    t480s(&m, 8192); (void)prep(&m, &e);
    struct cb_estado c; cb_inicia_n(&c, 3);
    int px = 5, py = 5, dx = 5, dy = 5, pisadas = 0, malos = 0, vistos = 0, sinsitio = 0; long copia = 0; static uint32_t foto[3][W * H]; int hecha[3] = { 0, 0, 0 };
    for (int q = 0; q < 30000 && fallos < 10; q++) {
        const uint32_t que = azar() % 100u;
        if (que < 50) { int k = 1 + (int)(azar() % 4u); while (k--) { int x = (int)(azar() % W) - 6, y = (int)(azar() % H) - 6, w = 1 + (int)(azar() % 25u), h = 1 + (int)(azar() % 18u); uint32_t v = azar(); for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (i >= 0 && j >= 0 && i < W && j < H) dib[j * W + i] = v; ensucia(0, x, y, w, h); } }
        else if (que < 90) { px = (int)(azar() % W); py = (int)(azar() % H); }
        if (dx != px || dy != py) ensucia(0, dx, dy, CUR, CUR);
        const int vivo = pi_visible(&a, &e), k = cb_libre(&c, vivo);
        if (k < 0) { sinsitio++; continue; }
        if (k == vivo || k == c.frente) pisadas++;
        struct cb_rect mios[80]; const int nm = nsuc; memcpy(mios, suc, sizeof mios);
        cb_empieza_en(&c, k, mios, nm > CB_PEND ? -1 : nm, W, H, ensucia, 0);
        for (int s = 0; s < nsuc; s++) for (int j = suc[s].y0; j < suc[s].y1; j++) for (int i = suc[s].x0; i < suc[s].x1; i++) { mem[k][j * W + i] = dib[j * W + i]; copia++; }
        nsuc = 0; encima(mem[k], px, py); cb_sobre(&c, k, px, py, CUR, CUR); dx = px; dy = py;
        memcpy(foto[k], dib, sizeof dib); encima(foto[k], px, py); hecha[k] = 1;
        if (memcmp(mem[k], foto[k], sizeof dib)) malos++;
        f_espera(&m, azar() % 300u);                                  /* copiando: el panel sigue, y no puede cruzarse */
        { const int v2 = pi_visible(&a, &e); if (v2 == k) pisadas++; }
        pi_ensena(&a, &e, k); cb_acaba(&c, k);
        f_espera(&m, azar() % (que < 95 ? 6000u : 40000u));
        { const int v = pi_visible(&a, &e); if (v >= 0 && hecha[v]) { vistos++; if (memcmp(mem[v], foto[v], sizeof dib)) malos++; } }
    }
    CK(pisadas == 0, "%d veces se ha escrito en la que se ve o en la pedida", pisadas); CK(malos == 0, "%d cuadros mal", malos); CK(sinsitio == 0, "%d veces sin memoria libre", sinsitio);
    CK(vistos > 25000, "casi todo se comprueba (%d)", vistos); CK(copia / 30000 < W * H / 2, "se copia lo que cambia, no la pantalla entera (%ld puntos de media, de %d)", copia / 30000, W * H);
    printf("test_intel_cambio_1614: %d comprobaciones, %d fallos (30000 cuadros con tres memorias)\n", total, fallos);
    return fallos != 0;
}
