/* SOMA_1402_NEOGEO_BIOS: la BIOS de Neo Geo de SOMA jugando el cartucho de tests/asm/ng_1402.s: las peticiones, los mandos, Start, las
 * monedas y los creditos, los mensajes, la tarjeta de memoria, la memoria de la recreativa, su reloj y la pantalla de error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"
#include "emu_sis.h"
#include "ng_cart_1402.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)c; (void)n; (void)tam; return 0; }
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct ng N; static uint8_t neo[4096 + 0x1000], bios[NG_BIOS_TAM], sfix[NG_SFIX_TAM];
static uint8_t r8(uint32_t a) { return N.ram[a & 0xFFFF]; }
static uint16_t r16(uint32_t a) { return (uint16_t)(r8(a) << 8 | r8(a + 1)); }
static uint32_t r32(uint32_t a) { return (uint32_t)r16(a) << 16 | r16(a + 2); }
static void w8(uint32_t a, uint8_t v) { N.ram[a & 0xFFFF] = v; }
static void w16(uint32_t a, uint16_t v) { w8(a, (uint8_t)(v >> 8)); w8(a + 1, (uint8_t)v); }
static void w32(uint32_t a, uint32_t v) { w16(a, (uint16_t)(v >> 16)); w16(a + 2, (uint16_t)v); }
static void anda(int k) { while (k--) ng_cuadro(&N); }
static void carga(int mvs)
{
    memset(neo, 0, sizeof neo); memcpy(neo, "NEO\1", 4); neo[5] = 0x10; memcpy(neo + 44, "PRUEBA 1402", 11); memcpy(neo + 4096, CART, sizeof CART);
    const uint8_t *pz[NGP_N] = { bios, sfix, 0, 0 }; uint32_t pt[NGP_N] = { sizeof bios, sizeof sfix, 0, 0 };
    CK(ng_carga(&N, neo, sizeof neo, pz, pt, mvs) == 0, "carga"); ng_rtc_pon(&N, 1765454400 + 59); N.destino = N.pantalla;
}
static int orden(int o) { int h = r8(0x100041); w8(0x100040, (uint8_t)o); anda(4); return r8(0x100041) == h + 1; }
/* lo que hay escrito en la capa fija desde (col, fila), hacia la derecha */
static const char *fija(int col, int fila, int n) { static char t[41]; int k = 0; for (; k < n && col + k < 40; k++) { int v = N.vram[0x7000 + (col + k) * 32 + fila] & 0xFF; t[k] = v >= 32 && v < 127 ? (char)v : v == 0xA2 ? 'o' : ' '; } t[k] = 0; return t; }
static int esta(const char *s) { for (int f = 2; f < 30; f++) if (strstr(fija(0, f, 40), s)) return 1; return 0; }

static void consola(void)
{
    carga(0); anda(60);
    CK(r8(0x100010) == 1 && r8(0x100011) == 0 && r8(0x100012) == 1, "AES: prepararse y demostracion, una vez cada una (%d %d %d)", r8(0x100010), r8(0x100011), r8(0x100012));
    CK(r16(0x100018) == 0 && r8(0x10FD80) == 0x80 && r8(0x10FD82) == 0 && r8(0x10FD83) == 2 && r8(0x10FDAE) == 2 && r8(0x10FDAF) == 1, "las variables al empezar");
    CK(N.vec_cart && N.fix_cart, "con los vectores y la capa fija del cartucho");
    CK(r16(0x10FD84) == 0x1230 && r16(0x10FD86) == 0xFFFF && r8(0x10FD88) == 5 && r8(0x10FD8A) == 2 && r8(0x10FD8B) == 0 && r8(0x10FD8C) == 1, "los ajustes de fabrica del juego");
    CK(r16(0x100000) > 20 && r32(0x10FE88) > 20, "la VBL del juego y la cuenta de la BIOS: %d", r16(0x100000));
    /* mandos */
    N.mandos[0] = NG_DCHA | NG_A; N.mandos[1] = NG_ARRIBA | NG_D; anda(1);
    CK(r8(0x10FD94) == 1 && r8(0x10FD96) == 0x18 && r8(0x10FD97) == 0x18 && r8(0x10FD98) == 0x18 && r8(0x10FD9C) == 0x81 && r8(0x10FD9D) == 0x81, "recien pulsado: %02X %02X", r8(0x10FD96), r8(0x10FD97));
    int rep = 0, primera = 0; for (int i = 1; i <= 40; i++) { anda(1); CK(!r8(0x10FD97) && r8(0x10FD96) == 0x18 && r8(0x10FD95) == 0x18, "mantenido"); if (r8(0x10FD98)) { rep++; if (!primera) primera = i; } }
    CK(primera == 16 && rep == 4, "repite a los 16 cuadros y luego cada 8 (%d, %d veces)", primera, rep);
    N.mandos[0] = N.mandos[1] = 0; anda(2); CK(!r8(0x10FD96) && !r8(0x10FD98), "suelto");
    /* Start */
    N.mandos[1] = NG_START | NG_SELECT; anda(1); CK(r8(0x10FDAC) == 0x0C && r8(0x10FDAD) == 0x0C, "Start y Select del 2: %02X", r8(0x10FDAC));
    N.mandos[1] = 0; anda(1);
    CK(r8(0x100030) == 1 && r8(0x100031) == 2 && r32(0x100034) == 0xA5A5A5A4, "PLAYER_START, con los registros del juego: %d %d %08X", r8(0x100030), r8(0x100031), r32(0x100034));
    CK(r8(0x100041) != 0xEE, "SYSTEM_IO devuelve los registros como estaban");
    /* volver */
    CK(!orden(1), "SYSTEM_RETURN"); anda(20);
    CK(r8(0x100010) == 1 && r8(0x100012) == 2 && r8(0x10FDAF) == 1 && !r8(0x10FDB7), "y otra vez la demostracion (%d)", r8(0x100012));
    /* con su presentacion */
    carga(0); neo[4096 + 0x114] = 1; ng_reinicia(&N); anda(80); CK(r8(0x100011) == 1 && r8(0x100012) == 1, "si el cartucho trae presentacion, se le pide, y vuelve con RTS");
}
static void creditos(void)
{
    carga(1); anda(60);
    CK(r8(0x10FD82) == 0x80 && r8(0x100010) == 1 && r8(0x100012) == 1 && !memcmp(N.sram + 0x10, "BACKUP RAM OK !\x80", 16) && N.sram[0x124] == 0x14 && N.sram[0x125] == 0x02, "MVS: su memoria, preparada");
    CK(r8(0x10FDD2) == 0x25 && r8(0x10FDD3) == 0x12 && r8(0x10FDD4) == 0x11 && r8(0x10FDD5) == 4 && r8(0x10FDD6) == 0x12 && r8(0x10FDD7) == 0 && r8(0x10FDD8) == 0x59, "el reloj: %02X-%02X-%02X (%d) %02X:%02X:%02X",
       r8(0x10FDD2), r8(0x10FDD3), r8(0x10FDD4), r8(0x10FDD5), r8(0x10FDD6), r8(0x10FDD7), r8(0x10FDD8));
    N.mandos[0] = NG_START; anda(2); N.mandos[0] = 0; anda(2); CK(!r8(0x100030), "sin credito, Start no hace nada");
    N.mandos[0] = NG_SELECT; anda(3); N.mandos[0] = 0; anda(1); CK(N.sram[0x34] == 1 && r8(0x100039) == 1, "una moneda, un credito y su sonido: %d", N.sram[0x34]);
    anda(20); CK(r8(0x100038) == 1 && r8(0x100013) == 1 && r8(0x10FDAE) == 3, "DEMO_END y el titulo (%d %d)", r8(0x100038), r8(0x100013));
    N.mandos[0] = NG_SELECT; anda(1); CK(!r8(0x10FDAC), "Select no se da en la recreativa"); N.mandos[0] = 0; anda(12);
    w8(0x100032, 1); N.mandos[0] = NG_START; anda(2); N.mandos[0] = 0; anda(2); CK(r8(0x100030) == 1 && N.sram[0x34] == 2, "si el juego no quiere, no se cobra");
    w8(0x100032, 0); N.mandos[0] = NG_START; anda(2); N.mandos[0] = 0; anda(2); CK(r8(0x100030) == 2 && N.sram[0x34] == 1 && r8(0x10FDAF) == 2, "empieza y paga: queda %d", N.sram[0x34]);
    N.mandos[0] = NG_START; anda(2); N.mandos[0] = 0; anda(2); CK(r8(0x100030) == 2 && N.sram[0x34] == 1, "jugando, Start no gasta otro");
    N.sram[0x34] = 0x09; N.mandos[0] = NG_SELECT; anda(2); N.mandos[0] = 0; anda(2); CK(N.sram[0x34] == 0x10, "en BCD: %02X", N.sram[0x34]);
    N.sram[0x34] = 0x99; N.mandos[0] = NG_SELECT; anda(2); N.mandos[0] = 0; anda(2); CK(N.sram[0x34] == 0x99, "y no pasa de 99");
    N.sram[0x34] = 0x10; N.sram[0x35] = 0x01; w8(0x10FDB0, 3); w8(0x10FDB1, 2); CK(orden(6) && r8(0x10FDB0) == 3 && r8(0x10FDB1) == 0, "CREDIT_CHECK: al 2 no le llega (%d %d)", r8(0x10FDB0), r8(0x10FDB1));
    CK(orden(7) && N.sram[0x34] == 0x07 && N.sram[0x35] == 0x01, "CREDIT_DOWN: %02X %02X", N.sram[0x34], N.sram[0x35]);
    CK(N.sram_bloq, "la memoria queda cerrada");
    /* los datos del juego sobreviven al apagado */
    w8(0x100100, 0x77); w8(0x10013F, 0x55); orden(1); anda(20); CK(N.sram[0x320] == 0x77 && N.sram[0x35F] == 0x55, "al volver a la BIOS se guardan");
    CK(r8(0x10FDAE) == 3, "si quedan creditos, otra vez el titulo (%d)", r8(0x10FDAE));
    N.sram[0x34] = N.sram[0x35] = 0; w8(0x100100, 0); ng_reinicia(&N); anda(60);
    CK(r8(0x100010) == 0 && r8(0x100012) == 1 && r8(0x100100) == 0x77 && r8(0x10013F) == 0x55, "al encender vuelven, sin pedir que se prepare (%d %02X)", r8(0x100010), r8(0x100100));
}
static int fila(uint32_t dir, const char *s, int alto) { for (int i = 0; s[i]; i++) if (N.vram[dir + (uint32_t)i * 32] != (uint16_t)((uint8_t)s[i] | alto)) return 0; return N.vram[dir + 32 * strlen(s)] == 0xFF; }
static void mensajes(void)
{
    carga(0); anda(60);
    w8(0x10FDC2, 1); w32(0x10FF00, 0); w16(0x10FF04, 3); w16(0x10FF06, 0x7318); w16(0x10FF08, 0x0301); w16(0x10FF0A, 1); w16(0x10FF0C, 7); w16(0x10FF0E, 0x1234); w16(0x10FF10, 0);
    w32(0x10FF12, CART_LISTA); w32(0x10FDBE, 0x10FF16); anda(2); CK(N.vram[0x7318] == 0xFF && r32(0x10FDBE) == 0x10FF16, "ocupado: espera");
    w8(0x10FDC2, 0); anda(2);
    CK(N.vram[0x7318] == 0x1234 && r32(0x10FDBE) == 0x10FF00, "ordenes sueltas y la lista vacia despues");
    CK(fila(0x7024, "MESSAGE 1", 0) && fila(0x7025, "MESSAGE 2", 0) && fila(0x7026, "MESSAGE3", 0), "textos: '%s'", fija(1, 4, 12));
    CK(fila(0x7027, "ABCDE", 0x100) && fila(0x7028, "ABCDE", 0x200), "letra alta: %04X %04X", N.vram[0x7027], N.vram[0x7028]);
    static const uint16_t R[] = { 0x22, 0x22, 0x22, 0x42FE, 0x42FF, 0x4200, 0x4201 };
    for (int l = 0; l < 2; l++) for (int i = 0; i < 7; i++) CK(N.vram[0x7029 + l + i * 32] == R[i], "repetir y contar, lista llamada %d, %d: %04X", l, i, N.vram[0x7029 + l + i * 32]);
    CK(N.vram[0x7101] == 0x1111 && N.vram[0x7121] == 0x2222 && N.vram[0x7141] == 0x3333 && N.vram[0x7161] == 0x4444 && N.vram[0x7181] == 0x1541 && N.vram[0x71A1] == 0x1542 && N.vram[0x71C1] == 0xFF, "palabras con largo y con marca, y bytes con largo");
}
static int card(int cmd, int fcb, int sub, uint32_t dir, int tam) { w8(0x10FDC4, (uint8_t)cmd); w16(0x10FDCE, (uint16_t)fcb); w16(0x10FDD0, (uint16_t)sub); w32(0x10FDC8, dir); w16(0x10FDCC, (uint16_t)tam); CK(orden(2), "CARD %d vuelve", cmd); return r8(0x10FDC6); }
static void tarjeta(void)
{
    carga(0); anda(60);
    static const uint8_t F[16] = { 'N', 0x40, 'E', 0x44, 'O', 0x48, '-', 0x4C, 'G', 0x50, 'E', 0x54, 'O', 0x58, 0x80, 0x5C };
    CK(N.tarjeta[0x0A] == 0x10 && !memcmp(N.tarjeta + 0x20, F, 16) && N.tarjeta[0x40] == 0xFF && N.tarjeta[0xC4] == 2 && N.tarjeta[0xC5] == 0, "una tarjeta sin estrenar, con su formato");
    CK(card(1, 0x1402, 0, 0, 0) == 0x82, "vacia"); CK(card(2, 0x1402, 0, 0x100400, 64) == 0x82, "no hay que leer");
    for (int i = 0; i < 200; i++) w8(0x100300 + (uint32_t)i, (uint8_t)(i * 7 + 1));
    CK(card(3, 0x1402, 3, 0x100300, 200) == 0, "guardar 200 bytes"); CK(card(3, 0x1402, 9, 0x100310, 64) == 0 && card(3, 0x2222, 3, 0x100320, 64) == 0, "otras dos");
    CK(card(1, 0x1402, 0, 0, 0) == 0 && r16(0x10FDD0) == (1 << 3 | 1 << 9), "las de este juego: %04X", r16(0x10FDD0));
    CK(card(2, 0x1402, 3, 0x100400, 200) == 0 && !memcmp(N.ram + 0x300, N.ram + 0x400, 200) && r8(0x100400 + 200) == 0, "leerla");
    CK(card(2, 0x1402, 9 << 8, 0x100500, 64) == 0 && !memcmp(N.ram + 0x310, N.ram + 0x500, 64), "el numero, tambien como byte");
    CK(!memcmp(N.tarjeta + 0xC0, N.tarjeta + 0x100, 64), "las dos listas de bloques, iguales");
    { uint8_t s = 0; for (int i = 0; i < 64; i++) s = (uint8_t)(s + N.tarjeta[0xC0 + i]); CK(N.tarjeta[0x0D] == s && N.tarjeta[0x0E] == s, "y su suma"); }
    CK(card(5, 0, 0, 0x100600, 1) == 0 && !memcmp(N.ram + 0x600, N.ram + 0x310, 20), "el letrero de la segunda");
    CK(card(3, 0x1402, 3, 0x100340, 64) == 0 && card(2, 0x1402, 3, 0x100400, 64) == 0 && !memcmp(N.ram + 0x340, N.ram + 0x400, 64), "encima de la que habia, mas corta");
    int libres = 0; for (int i = 5; i < 32; i++) libres += N.tarjeta[0xC0 + i] == 0; CK(libres == 24, "y suelta lo que sobra: %d bloques libres", libres);
    CK(card(3, 0x1402, 5, 0x100300, 24 * 64 + 1) == 0x84, "no cabe"); CK(card(3, 0x1402, 5, 0x100300, 24 * 64) == 0 && card(3, 0x1402, 6, 0x100300, 1) == 0x84, "justa, y llena");
    CK(card(2, 0x1402, 9, 0x100500, 64) == 0 && !memcmp(N.ram + 0x310, N.ram + 0x500, 64), "las otras siguen bien");
    CK(card(4, 0x1402, 5, 0, 0) == 0 && card(2, 0x1402, 5, 0x100500, 64) == 0x82 && card(4, 0x1402, 5, 0, 0) == 0x82, "borrar");
    memcpy(N.ram + 0x300, "MIGUEL          ", 16); CK(card(6, 0, 0, 0x100300, 0) == 0 && card(7, 0, 0, 0x100500, 0) == 0 && !memcmp(N.ram + 0x500, "MIGUEL          ", 16), "el nombre");
    CK(card(9, 0, 0, 0, 0) == 0x82, "una orden que no existe");
    static uint8_t t[2048]; memcpy(t, N.tarjeta, 2048); ng_reinicia(&N); anda(60); CK(!memcmp(t, N.tarjeta, 2048), "al encender no se toca lo que hay");
    memset(N.tarjeta + 0x20, 0x33, 16); memcpy(t, N.tarjeta, 2048); ng_reinicia(&N); anda(60); CK(!memcmp(t, N.tarjeta, 2048) && card(1, 0x1402, 0, 0, 0) == 0x81, "una con otra cosa: ni se toca ni se lee");
    CK(card(0, 0, 0, 0, 0) == 0 && card(1, 0x1402, 0, 0, 0) == 0x82, "darle formato");
    /* una tarjeta rota a proposito: nada se sale ni se queda dando vueltas */
    srand(1402); for (int k = 0; k < 150; k++) { for (int i = 0x40; i < 0x140; i++) N.tarjeta[i] = (uint8_t)(rand() % (k & 1 ? 256 : 40)); N.tarjeta[0x40] = 3; N.tarjeta[0x41] = 0x14; N.tarjeta[0x42] = 0x02;
        w32(0x100800, 0xCAFECAFE); w8(0x10FDC6, 0x55); (void)card(1 + k % 5, 0x1402, 3, 0x100300, 0x4C0); CK(r8(0x10FDC6) != 0x55 && r32(0x100800) == 0xCAFECAFE, "rota %d", k); }
}
static void errores(void)
{
    static const struct { int o; const char *t; } E[] = { { 3, "Direccion impar en palabra" }, { 4, "Instruccion que no existe" }, { 5, "Division entre 0" } };
    for (unsigned i = 0; i < 3; i++) {
        carga(0); anda(60); w8(0x100040, (uint8_t)E[i].o); anda(6);
        CK(esta("EL JUEGO SE HA PARADO") && esta(E[i].t), "%s: '%s'", E[i].t, fija(3, 6, 30));
        if (!i) {
            char pc[9]; snprintf(pc, sizeof pc, "%06X", CART_AQUI); CK(esta("Direccion  00100201") && esta("D3 12345678") && esta("A2 00100201"), "los registros: '%s' '%s'", fija(3, 9, 30), fija(3, 14, 36));
            uint32_t v = (uint32_t)strtoul(fija(6, 8, 8), 0, 16); CK(v >= CART_AQUI && v <= CART_AQUI + 4, "el PC: %s (la instruccion, en %s)", fija(6, 8, 8), pc);
            int n = 0; for (int p = 0; p < NG_ANCHO * NG_ALTO; p++) n += N.pantalla[p] == ng_color(0x7FFF); CK(n > 1500, "y se ve: %d puntos blancos", n);
            if (getenv("FOTO")) { FILE *f = fopen(getenv("FOTO"), "wb"); if (f) { fprintf(f, "P6 320 224 255\n"); for (int p = 0; p < 320 * 224; p++) { fputc((int)(N.pantalla[p] >> 16 & 255), f); fputc((int)(N.pantalla[p] >> 8 & 255), f); fputc((int)(N.pantalla[p] & 255), f); } fclose(f); } }
        }
        N.mandos[0] = NG_START; anda(3); N.mandos[0] = 0; anda(60); CK(!esta("PARADO") && r8(0x100012) == 1, "Start: empieza de nuevo");
    }
    carga(0); neo[4096 + 0x100] = 'X'; ng_reinicia(&N); anda(30); CK(esta("ESTE CARTUCHO NO SE PUEDE ARRANCAR") && esta("Falta NEO-GEO"), "sin cabecera, lo dice: '%s'", fija(3, 4, 36));
}
static int reservas; static void *res(uint32_t n) { reservas++; return malloc(n); }
static void lib(void *p) { reservas--; free(p); }
static void consolas(void)
{
    const struct emu_sis *s = &EMU_NG; void *e = calloc(1, s->tam);
    CK(s->carga_piezas(e, neo, sizeof neo, 0, 0, -1, "x.neo") != 0, "sin memoria que pedir, no");
    neo[4096 + 0x100] = 'N'; emu_reserva = res; emu_libera = lib;
    CK(s->carga_piezas(e, neo, sizeof neo, 0, 0, -1, "x.neo") == 0 && strstr(s->region_txt(e), "AES") && strstr(s->region_txt(e), "SOMA"), "sin BIOS, con la de SOMA: %s", s->region_txt(e));
    CK(s->carga_piezas(e, neo, sizeof neo, 0, 0, EMU_NG_MVS, "x.neo") == 0 && ((struct ng *)e)->mvs, "y como recreativa");
    static uint8_t otra[NG_BIOS_TAM]; memcpy(otra, bios, sizeof otra); otra[0x3000] ^= 1;
    const uint8_t *pz[4] = { otra, 0, 0, 0 }; uint32_t pt[4] = { sizeof otra, 0, 0, 0 };
    CK(s->carga_piezas(e, neo, sizeof neo, pz, pt, -1, "x.neo") == 0 && ((struct ng *)e)->bios == otra && !strstr(s->region_txt(e), "SOMA"), "con BIOS, la del jugador");
    CK(s->carga_piezas(e, neo, sizeof neo, pz, pt, EMU_NG_SOMA, "x.neo") == 0 && ((struct ng *)e)->bios != otra && strstr(s->region_txt(e), "SOMA"), "o la de SOMA si se pide");
    for (int i = 0; i < 60; i++) s->cuadro(e, 1);
    CK(((struct ng *)e)->ram[0x12] == 1, "y juega"); CK(reservas == 2, "sin dejar memoria por ahi: %d", reservas);
    free(e);
}
int main(void)
{
    ng_bios_soma(bios, sfix);
    CK(ng_pieza_valida(NGP_BIOS, bios, sizeof bios) && ng_pieza_valida(NGP_SFIX, sfix, sizeof sfix), "es una BIOS");
    static const uint32_t EN[] = { 0x402, 0x438, 0x43E, 0x444, 0x44A, 0x450, 0x456, 0x45C, 0x462, 0x468, 0x46E, 0x474, 0x47A, 0x4BC, 0x4C2, 0x4C8, 0x4CE, 0x4D4, 0x4DA };
    for (unsigned i = 0; i < sizeof EN / sizeof *EN; i++) CK(bios[EN[i]] == 0x4E && bios[EN[i] + 1] == 0xF9 && bios[EN[i] + 3] == 0xC0, "la entrada $C00%X", EN[i]);
    consola(); creditos(); mensajes(); tarjeta(); errores(); consolas();
    printf("%s Neo Geo, BIOS de SOMA (1402): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
