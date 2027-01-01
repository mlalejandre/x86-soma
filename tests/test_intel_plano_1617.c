/* SOMA_1617_INTEL_PLANO: prueba de anfitrion del plano escalado de la Intel (src/arch/x86_64/pc_intel.c) con la grafica simulada: el reparto,
 * el escalador 1 fuera antes de usar el 2 y como estaba al dejarlo, la tabla de direcciones, la prueba de arranque y miles de cuadros de
 * todos los tamanos sin escribir nunca en la imagen que se ve. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define PC_INTEL_PRUEBA
#include "pc_intel.c"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 12) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
#include "intel_simulada.h"
static struct maq m;
static struct pi_acceso a = { f_pci, f_lee, f_pon, f_gtt, f_gtt_pon, f_espera, &m };
static struct pi_estado e; static struct pi_plano p;
static uint64_t pag(void *c, uint32_t i) { (void)c; return 0x200000000ull + (uint64_t)((i * 7919u) % 100000u) * 4096u; }
static void listo(void) { t480s(&m, 8192); (void)pi_prepara(&a, &e, 1920, 1080, 7680, 0xA0000000ull); }
static void cuadro(void) { m.us += 16670; panel(&m); }

int main(void)
{
    listo(); CK(pi_pla_prepara(&a, &e, &p) == 0 && p.ok && p.bl_de == 446 && p.bl_a == 860, "en el T480s, bloques 446 a 859 (%u a %u)", p.bl_de, p.bl_a); CK(m.escr_reg == 0 && m.escr_gtt == 0, "mirar no escribe");
    CK(pi_pla_ensena(&a, &e, &p, 0, 320, 240, 1280, 0, 0, 1440, 1080) != 0 && !m.escr_reg, "sin memoria no se ensena");
    CK(pi_pla_tabla(&a, &p, 1280 * 240, pag, 0) == 0 && p.hueco == 512 * 1024 && p.paginas == 3 * 75, "tres imagenes en la tabla (%u, %u)", p.hueco, p.paginas);
    { int mal = 0, n = 0; for (uint32_t i = 0; i < ENT; i++) if (i >= 8192 && (m.gtt[i] & 1)) { n++; mal += i < PI_PLA_GGTT / 4096 || i >= PI_PLA_GGTT / 4096 + 3 * 128 + 136; } CK(!mal && n == 3 * 128 + 136 && m.gtt[16384 + 100] == m.gtt[16384] && m.gtt[16384 + 3 * 128 + 135] == m.gtt[16384] && m.gtt[16384] == (pag(0, 0) | 1) && m.gtt[16384 + 128] == (pag(0, 75) | 1), "en su sitio (%d, %d mal)", n, mal); }
    for (uint32_t i = 0; i < 8192; i++) if (m.gtt[i] != 0x9A800001ull + (uint64_t)i * 4096u) { CK(0, "ha tocado la entrada %u", i); break; }

    /* un cuadro: el escalador 1 sale antes, y todo a la vez */
    CK(pi_pla_ensena(&a, &e, &p, 0, 320, 240, 1280, 240, 0, 1440, 1080) == 0 && p.esc1_fuera && *reg(&m, PS_CTRL) == 0, "se pide"); cuadro();
    CK((m.viva2 >> 31) && m.viva2_surf == PI_PLA_GGTT && !m.esc_mal && !m.hambres, "y se ve (%d, %d)", m.esc_mal, m.hambres);
    CK(m.pla[1] == (239u << 16 | 319u) && m.pla[2] == 20u && m.pla[5] == 240u << 16 && m.pla[6] == (1440u << 16 | 1080u), "con sus medidas");
    CK(*reg(&m, PLANE_SURF) == 0 && *reg(&m, PLANE_CTL) == 0x84000000u, "la pantalla no se toca");
    pi_pla_suelta_tabla(&a, &p); CK(p.paginas && (m.gtt[16384] & 1), "puesto, la tabla no se suelta");
    pi_pla_deja(&a, &e, &p); cuadro(); CK(!(m.viva2 >> 31) && *reg(&m, PS_CTRL) == 0x90800000u && *reg(&m, PS_WIN_SZ) == (1920u << 16 | 1080u) && !m.esc_mal, "al dejarlo, el escalador 1 como estaba");
    pi_pla_suelta_tabla(&a, &p); CK(!p.paginas && m.gtt[16384] == 0 && m.gtt[16384 + 300] == 0, "y la tabla vacia");

    /* la fase: de 1 a 1 empieza en 0; estirando mucho, medio punto antes */
    CK(pi_fase(1000, 1000) == 1u, "a su tamano, 0 (%x)", pi_fase(1000, 1000)); CK(pi_fase(1, 4096) == (((0x10000u - 0x8000u + 8u) >> 2) & 0xFFFEu), "estirando mucho (%x)", pi_fase(1, 4096));

    /* la prueba */
#define PREP() do { listo(); (void)pi_pla_prepara(&a, &e, &p); (void)pi_pla_tabla(&a, &p, 1024, pag, 0); } while (0)
    PREP(); CK(pi_pla_prueba(&a, &e, &p) == 0 && p.ok && !p.puesto && !m.hambres && !m.esc_mal, "el panel obedece");
    PREP(); m.pla_sordo = 1; CK(pi_pla_prueba(&a, &e, &p) == PI_NO_OBEDECE && !p.ok && *reg(&m, PS_CTRL) == 0x90800000u, "un panel que no obedece: todo como estaba");
    PREP(); m.hambre = 1; CK(pi_pla_prueba(&a, &e, &p) == PI_HAMBRE && !p.ok, "sin datos, no");

    /* lo que se rechaza sin escribir */
#define NO(que, ...) do { listo(); __VA_ARGS__; CK(pi_pla_prepara(&a, &e, &p) != 0 && !p.ok && !m.escr_reg && !m.escr_gtt, "%s", que); } while (0)
    NO("el plano 2 ya encendido", *reg(&m, PLANE_CTL + PLANE2) = 0x84000000u); NO("el escalador 2 en uso", *reg(&m, PS_CTRL + PS2) = 0x80000000u); NO("el 1 estira de verdad", *reg(&m, PS_WIN_SZ) = 1600u << 16 | 900u);
    NO("el 1 atado a un plano", *reg(&m, PS_CTRL) = 0x82000000u); NO("poco sitio", *reg(&m, PLANE_BUF_CFG) = 750u << 16); NO("la tuberia C", e.tuberia = 2); NO("sin preparar", e.ok = 0);
    listo(); (void)pi_pla_prepara(&a, &e, &p); m.gtt[16384 + 10] = 0x12345001u; CK(pi_pla_tabla(&a, &p, 1024 * 1024, pag, 0) == PI_TABLA && !m.escr_gtt, "la tabla ocupada por otro");
    CK(pi_pla_tabla(&a, &p, 11u << 20, pag, 0) == PI_TABLA, "demasiado grande");
    PREP(); { int q = 0; q += pi_pla_ensena(&a, &e, &p, 0, 16, 16, 64, 0, 0, 8, 16) == 0; q += pi_pla_ensena(&a, &e, &p, 0, 16, 16, 64, 1900, 0, 32, 32) == 0; q += pi_pla_ensena(&a, &e, &p, 0, 16, 16, 64, -1, 0, 32, 32) == 0; q += pi_pla_ensena(&a, &e, &p, 3, 16, 16, 64, 0, 0, 32, 32) == 0;
              q += pi_pla_ensena(&a, &e, &p, 0, 16, 16, 60, 0, 0, 32, 32) == 0; q += pi_pla_ensena(&a, &e, &p, 0, 4, 16, 64, 0, 0, 32, 32) == 0; q += pi_pla_ensena(&a, &e, &p, 0, 1000, 900, 4032, 0, 0, 1100, 950) == 0; CK(q == 0 && !m.escr_reg, "encoger, salirse, medidas raras: no (%d)", q); }

    /* video y juegos: todos los tamanos, a cualquier ritmo, con y sin quitarlo entre medias */
    static const int16_t T[][2] = { { 160, 144 }, { 256, 224 }, { 320, 240 }, { 640, 360 }, { 854, 480 }, { 1280, 720 }, { 1920, 1080 }, { 720, 576 } };
    uint32_t sem = 5u; int pisadas = 0, malos = 0, n = 0; listo(); (void)pi_pla_prepara(&a, &e, &p);
    for (int v = 0; v < 40; v++) {
        const int w = T[v % 8][0], h = T[v % 8][1]; const uint32_t paso = ((uint32_t)w * 4u + 63u) & ~63u; int dh = 1080, dw = 1080 * w / h; if (dw > 1920) { dw = 1920; dh = 1920 * h / w; }
        if (pi_pla_tabla(&a, &p, paso * (uint32_t)h, pag, 0) != 0) { malos++; continue; }
        for (int i = 0; i < 400; i++, n++) {
            sem = sem * 1664525u + 1013904223u;
            const int k = pi_pla_libre(&a, &e, &p); panel(&m);
            pisadas += p.puesto && (k == p.cual || ((m.viva2 >> 31) && m.viva2_surf == PI_PLA_GGTT + (uint32_t)k * p.hueco));
            m.us += (sem >> 8) % 1500u; panel(&m); pisadas += (m.viva2 >> 31) && m.viva2_surf == PI_PLA_GGTT + (uint32_t)k * p.hueco && p.cual != k;
            malos += pi_pla_ensena(&a, &e, &p, k, w, h, paso, (1920 - dw) / 2, (1080 - dh) / 2, dw, dh) != 0;
            m.us += (sem >> 12) % 24000u; panel(&m);
        }
        pi_pla_quita(&a, &e, &p); m.us += 20000; panel(&m); pi_pla_suelta_tabla(&a, &p);
    }
    CK(!pisadas && !malos && !m.esc_mal && !m.hambres, "%d cuadros: %d pisadas, %d rechazados, %d veces mal el escalador, %d sin datos", n, pisadas, malos, m.esc_mal, m.hambres);
    { int q = 0; for (uint32_t i = 8192; i < ENT; i++) q += m.gtt[i] != 0; CK(!q, "al final no queda nada en la tabla (%d)", q); }
    printf("test_intel_plano_1617: %d comprobaciones, %d fallos (%d cuadros)\n", total, fallos, n);
    return fallos != 0;
}
