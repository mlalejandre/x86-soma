/* SOMA_1616_INTEL_PUNTERO: prueba de anfitrion del puntero por hardware de la Intel (src/arch/x86_64/pc_intel.c) con la grafica simulada:
 * la imagen premultiplicada, la posicion con signo, el reparto del bufer de la pantalla sin pisar a nadie, la prueba de arranque (un panel
 * que no obedece y uno que se queda sin datos) y miles de movimientos y cambios de forma sin ver nunca una imagen a medio escribir. */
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
static struct pi_estado e; static struct pi_puntero p;
static void listo(void) { t480s(&m, 8192); (void)pi_prepara(&a, &e, 1920, 1080, 7680, 0xA0000000ull); }

int main(void)
{
    listo(); CK(pi_pun_prepara(&a, &e, &p) == 0 && p.ok, "en el T480s se puede");
    CK(m.escr_reg == 0, "preparar no escribe");
    CK(p.sup[0] == 0x7F8000u && p.sup[1] == 0x7FC000u && p.sup[0] >= e.bytes + 32768u && p.sup[1] + PI_PUN_BYTES <= e.sup[1], "las imagenes, en el hueco tras la primera pantalla (%x, %x)", p.sup[0], p.sup[1]);
    CK(pi_pun_mueve(&a, &e, &p, 1, 1) != 0 && m.escr_reg == 0, "sin ensenarlo antes no se mueve");

    /* la imagen */
    static uint32_t d[64 * 64], f[12 * 19]; memset(d, 0x55, sizeof d);
    for (int i = 0; i < 12 * 19; i++) f[i] = 0xFF102030u + (uint32_t)i;
    f[0] = 0x80FF8040u; f[1] = 0x00FFFFFFu;
    CK(pi_pun_imagen(d, f, 12, 19) == 0, "cabe"); CK(d[0] == 0x80804020u, "premultiplicada (%08x)", d[0]); CK(d[1] == 0, "transparente del todo es 0"); CK(d[2] == f[2] && d[64 * 18 + 11] == f[18 * 12 + 11], "opaca, tal cual");
    int mal = 0; for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) if (x >= 12 || y >= 19) mal += d[y * 64 + x] != 0; CK(!mal, "el resto, transparente");
    for (int i = 0; i < 64 * 64; i++) { const uint32_t v = d[i], al = v >> 24; mal += ((v >> 16) & 0xFF) > al || ((v >> 8) & 0xFF) > al || (v & 0xFF) > al; } CK(!mal, "ningun color pasa de su alfa");
    CK(pi_pun_imagen(d, f, 65, 1) && pi_pun_imagen(d, f, 1, 65) && pi_pun_imagen(d, f, 0, 1) && pi_pun_imagen(0, f, 1, 1) && pi_pun_imagen(d, 0, 1, 1), "lo que no cabe o no existe, no");

    /* la prueba */
    listo(); (void)pi_pun_prepara(&a, &e, &p); CK(pi_pun_prueba(&a, &e, &p) == 0 && p.ok && !p.puesto && m.hambres == 0, "el panel lo toma y no pasa hambre (%d)", m.hambres);
    m.us += 17000; panel(&m); CK((m.viva_ctl & 0x27u) == 0 && m.viva_base == 0, "y acaba apagado");
    listo(); m.cur_sordo = 1; (void)pi_pun_prepara(&a, &e, &p); CK(pi_pun_prueba(&a, &e, &p) == PI_NO_OBEDECE && !p.ok, "un panel que no lo toma");
    listo(); m.hambre = 1; (void)pi_pun_prepara(&a, &e, &p); CK(pi_pun_prueba(&a, &e, &p) == PI_HAMBRE && !p.ok && !(*reg(&m, CUR_CTL) & 0x27u), "un panel que se queda sin datos");

    /* lo que se rechaza sin escribir */
#define NO(que, ...) do { listo(); __VA_ARGS__; const int r = pi_pun_prepara(&a, &e, &p); CK(r != 0 && !p.ok && !m.escr_reg, "%s: %d, %d escrituras", que, r, m.escr_reg); pi_pun_ensena(&a, &e, &p, 0, 1, 1); CK(!m.escr_reg, "%s: y no se puede usar", que); } while (0)
    NO("el plano 1 llega hasta el final", *reg(&m, PLANE_BUF_CFG) = 891u << 16); NO("usa uno de los 32", *reg(&m, PLANE_BUF_CFG) = 860u << 16); NO("el puntero ya encendido", *reg(&m, CUR_CTL) = 0x27u);
    NO("el bufer apagado", *reg(&m, DBUF_CTL) = 0); NO("reparto sin sentido", *reg(&m, PLANE_BUF_CFG) = 5u); NO("sin hueco", e.hueco = e.bytes + 40000u); NO("sin preparar", e.ok = 0);
    listo(); *reg(&m, PLANE_BUF_CFG) = 859u << 16; CK(pi_pun_prepara(&a, &e, &p) == 0 && pi_pun_prueba(&a, &e, &p) == 0 && !m.hambres, "justo por debajo, si");

    /* usarlo: lo que ensena el panel es siempre la ultima posicion pedida antes del retrazado, y nunca se escribe en la imagen que se ve */
    listo(); (void)pi_pun_prepara(&a, &e, &p); (void)pi_pun_prueba(&a, &e, &p); pi_pun_ensena(&a, &e, &p, 0, 10, 20);
    uint32_t sem = 9u; int32_t x = 10, y = 20; int pisadas = 0, malas = 0;
    for (int i = 0; i < 20000; i++) {
        sem = sem * 1664525u + 1013904223u; const uint32_t v = sem >> 8;
        if (v % 200u == 0) { const int otra = 1 - p.cual; panel(&m); pisadas += m.viva_base == p.sup[otra] && m.cur_base == p.sup[otra]; m.us += 20000; panel(&m); pi_pun_ensena(&a, &e, &p, otra, x, y); }
        else { x = (int32_t)(v % 1980u) - 30; y = (int32_t)((v >> 7) % 1140u) - 30; malas += pi_pun_mueve(&a, &e, &p, x, y) != 0; }
        m.us += v % 9000u; const uint64_t c = m.cuadro; panel(&m);
        if (m.cuadro != c) { const int32_t vx = (m.viva_pos & 0x8000u) ? -(int32_t)(m.viva_pos & 0x7FFFu) : (int32_t)(m.viva_pos & 0x7FFFu), vy = (m.viva_pos >> 31) ? -(int32_t)((m.viva_pos >> 16) & 0x7FFFu) : (int32_t)((m.viva_pos >> 16) & 0x7FFFu);
                             malas += vx != x || vy != y || m.viva_base != p.sup[p.cual] || m.viva_ctl != 0x27u; }
    }
    CK(!malas && !pisadas && !m.hambres, "%d posiciones mal, %d imagenes pisadas, %d veces sin datos", malas, pisadas, m.hambres);
    CK(pi_pun_mueve(&a, &e, &p, -64, 0) != 0 && pi_pun_mueve(&a, &e, &p, 0, 9000) != 0, "fuera de la pantalla, no");
    pi_pun_quita(&a, &e, &p); CK(!p.puesto && pi_pun_mueve(&a, &e, &p, 1, 1) != 0, "quitado");
    CK(*reg(&m, PLANE_SURF) == 0 && *reg(&m, PLANE_CTL) == 0x84000000u && *reg(&m, PLANE_BUF_CFG) == 445u << 16, "la pantalla no se ha tocado");
    printf("test_intel_puntero_1616: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos != 0;
}
