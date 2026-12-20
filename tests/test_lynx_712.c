/* SOMA_712_LYNX: el Atari Lynx. El descifrado del primer cargador (con el de cc65), el 65SC02 (instrucciones sueltas y, si se da,
 * la prueba funcional de Klaus Dormann), Suzy por separado (sprites literales y empaquetados, el giro, las colisiones, el tamano,
 * multiplicar con signo y acumular, dividir por cero), y el cartucho de prueba de tests/lynx_rom_712.py entero: la ROM propia lo
 * arranca, la imagen, el sprite, la unidad de calculo, la interrupcion del retrazado, el sonido de 440 Hz, el mando, las partidas
 * guardadas y la pantalla girada.
 *   test_lynx_712 prueba.lnx [6502_functional_test.bin] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>                                                 /* SOMA_917: offsetof */
#include "lynx.h"

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static struct lynx L;
static uint8_t ROM[1u << 20];
static int16_t AUD[8192];

static void prueba_cpu(const char *bin)
{
    static uint8_t M[65536];
    FILE *f = fopen(bin, "rb"); if (!f) { CK(0, "abrir la prueba funcional"); return; }
    size_t n = fread(M, 1, sizeof M, f); fclose(f); (void)n;
    struct w65c02 c; memset(&c, 0, sizeof c); c.ram = M; c.io = 0xFFFF; c.ctx = 0; c.lee = 0; c.esc = 0;
    c.pc = 0x400; c.s = 0xFF; c.p = 0x24;
    long k = 0; uint16_t pc;
    do { pc = c.pc; w65c02_paso(&c); k++; } while (c.pc != pc && k < 100000000);
    CK(pc == 0x3469, "la prueba funcional del 6502 de Klaus Dormann acaba bien");
}

static void instrucciones(void)
{
    static uint8_t M[65536]; memset(M, 0, sizeof M);
    struct w65c02 c; memset(&c, 0, sizeof c); c.ram = M; c.io = 0xFFFF;
    /* SED; CLC; LDA #$19; ADC #$28 (47); SBC #$09 -> 37 con C a 0 (38-1); TSB/TRB; STZ; BRA; PHX/PLY; INC A; (zp) */
    static const uint8_t P[] = { 0xF8, 0x18, 0xA9, 0x19, 0x69, 0x28, 0x85, 0x10, 0x38, 0xE9, 0x09, 0x85, 0x11, 0xD8,
                                 0xA9, 0x0F, 0x04, 0x12, 0xA9, 0x03, 0x14, 0x13, 0x9C, 0x00, 0x20, 0x80, 0x02, 0xA9, 0xEE,
                                 0xA2, 0x77, 0xDA, 0x7A, 0x1A, 0x85, 0x14, 0xA9, 0x00, 0x85, 0x20, 0xA9, 0x30, 0x85, 0x21, 0xA9, 0x5A,
                                 0x92, 0x20, 0x89, 0x00, 0xDB };
    memcpy(M + 0x200, P, sizeof P); M[0x12] = 0x30; M[0x13] = 0xFF; M[0x2000] = 0x99;
    c.pc = 0x200; c.s = 0xFF; c.p = 0x24;
    for (int i = 0; i < 40 && c.pc < 0x200 + sizeof P - 1; i++) w65c02_paso(&c);
    CK(M[0x10] == 0x47 && M[0x11] == 0x38, "el modo decimal (ADC y SBC)");
    CK(M[0x12] == 0x3F && M[0x13] == 0xFC, "TSB y TRB");
    CK(M[0x2000] == 0 && c.y == 0x77 && M[0x14] == 0x04, "STZ, BRA, PHX/PLY e INC A");
    CK(M[0x3000] == 0x5A && (c.p & WC_Z), "STA (zp) y BIT inmediato");
}

static void cifrado(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) return;
    uint32_t n = (uint32_t)fread(ROM, 1, sizeof ROM, f); fclose(f); (void)n;
    uint8_t claro[50];
    CK(ROM[64] == 0xFF, "un bloque cifrado");
    lynx_descifra(ROM + 65, claro, 1);
    CK(claro[0] == 0x9C && claro[1] == 0xF9 && claro[2] == 0xFF, "el cargador descifrado empieza con STZ MAPCTL (el de cc65)");
    CK(claro[15] == 0xA0 && claro[16] == 0x97, "y lee 0x97 bytes del cartucho");
}

/* ---------------------------------------------------------------- Suzy por separado */
static void suzy_prep(void)
{
    memset(&L, 0, sizeof L);
    static uint8_t c[2048]; memset(c, 0, sizeof c); c[0] = 0;
    L.cart = c; L.cart_tam = sizeof c; L.blq0 = 1024; L.destino = L.pantalla;
    lynx_reinicia(&L);
    lynx_esc(&L, 0xFC08, 0x00); lynx_esc(&L, 0xFC09, 0xA0);                  /* VIDBAS $A000 */
    lynx_esc(&L, 0xFC0A, 0x00); lynx_esc(&L, 0xFC0B, 0xC0);                  /* COLLBAS $C000 */
    lynx_esc(&L, 0xFC24, 0x20);                                              /* COLLOFF 32 */
    lynx_esc(&L, 0xFC19, 0x01); lynx_esc(&L, 0xFC1B, 0x01);                  /* tamano 1 x 1 (para los que no lo traen) */
    L.sreg[0x18 / 2] = 0x0100; L.sreg[0x1A / 2] = 0x0100;
    lynx_esc(&L, 0xFC90, 1);
}
static int px(int x, int y) { uint8_t b = L.ram[0xA000 + y * 80 + x / 2]; return (x & 1) ? (b & 15) : (b >> 4); }
static int col(int x, int y) { uint8_t b = L.ram[0xC000 + y * 80 + x / 2]; return (x & 1) ? (b & 15) : (b >> 4); }
static void scb(uint16_t a, uint8_t c0, uint8_t c1, uint8_t coll, uint16_t sig, uint16_t datos, int x, int y)
{
    uint8_t *p = L.ram + a;
    p[0] = c0; p[1] = c1; p[2] = coll; p[3] = (uint8_t)sig; p[4] = (uint8_t)(sig >> 8);
    p[5] = (uint8_t)datos; p[6] = (uint8_t)(datos >> 8); p[7] = (uint8_t)x; p[8] = (uint8_t)(x >> 8); p[9] = (uint8_t)y; p[10] = (uint8_t)(y >> 8);
    static const uint8_t PEN[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF };
    memcpy(p + 11, PEN, 8);
}
static void pinta(uint16_t primero) { lynx_esc(&L, 0xFC10, (uint8_t)primero); lynx_esc(&L, 0xFC11, (uint8_t)(primero >> 8)); lynx_esc(&L, 0xFC91, 1); suzy_pinta(&L); }

static void suzy(void)
{
    suzy_prep();
    /* literal de 4 bits: 1 2 3 4 0 0 en una linea */
    static const uint8_t LIT[] = { 0x04, 0x12, 0x34, 0x00, 0x00 };
    memcpy(L.ram + 0x5000, LIT, sizeof LIT);
    scb(0x4000, 0xC4, 0x80, 0x01, 0, 0x5000, 10, 5);
    pinta(0x4000);
    CK(px(10, 5) == 1 && px(11, 5) == 2 && px(12, 5) == 3 && px(13, 5) == 4 && px(14, 5) == 0, "sprite literal");
    CK(col(10, 5) == 1 && col(13, 5) == 1 && col(14, 5) == 0, "deja su numero en el bufer de colisiones");
    /* el mismo, girado en horizontal: hacia la izquierda */
    scb(0x4000, 0xE4, 0x80, 0x02, 0, 0x5000, 50, 6);
    pinta(0x4000);
    CK(px(50, 6) == 1 && px(49, 6) == 2 && px(47, 6) == 4, "girado en horizontal");
    /* empaquetado: 5 del color 7, el doble de ancho; y choca con el primero */
    static const uint8_t EMP[] = { 0x04, 0x23, 0x80, 0x00 };              /* 0 0100 0111 | 0 0000: 5 del 7 y fin */
    memcpy(L.ram + 0x5100, EMP, sizeof EMP);
    scb(0x4100, 0xC4, 0x10, 0x03, 0, 0x5100, 8, 5);
    {   static const uint8_t PEN[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF };     /* tamano 2 x 1 y luego los colores */
        L.ram[0x4100 + 11] = 0x00; L.ram[0x4100 + 12] = 0x02; L.ram[0x4100 + 13] = 0x00; L.ram[0x4100 + 14] = 0x01;
        memcpy(L.ram + 0x4100 + 15, PEN, 8); }
    pinta(0x4100);
    CK(px(8, 5) == 7 && px(17, 5) == 7 && px(18, 5) == 0, "empaquetado y el doble de ancho");
    CK(L.ram[0x4100 + 0x20] == 1, "el deposito de colisiones dice con quien choco (el 1)");
    /* SOMA_719_CONSOLAS_RITMO: lo que Suzy tiene dormida a la CPU. Un sprite que llena la pantalla (16 puntos de un color estirados a
     * 160 x 102) son 16 320 puntos escritos a 6 relojes de 16 MHz: ~98 000, un tercio de cuadro. Antes salian unos 340 000, mas de un
     * cuadro entero: con muchos sprites el juego se quedaba sin CPU y se ralentizaba. */
    {   static const uint8_t LLENO[] = { 0x03, 0x7B, 0x80, 0x00 };      /* 0 1111 0111 | 0 0000: 16 del color 7 y fin; y fin del sprite */
        memcpy(L.ram + 0x5200, LLENO, sizeof LLENO);
        scb(0x4200, 0xC1, 0x10, 0x20, 0, 0x5200, 0, 0);
        static const uint8_t PEN[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF };
        L.ram[0x4200 + 11] = 0x00; L.ram[0x4200 + 12] = 0x0A; L.ram[0x4200 + 13] = 0x00; L.ram[0x4200 + 14] = 0x66;   /* x10, x102 */
        memcpy(L.ram + 0x4200 + 15, PEN, 8);
        lynx_esc(&L, 0xFC10, 0x00); lynx_esc(&L, 0xFC11, 0x42); lynx_esc(&L, 0xFC91, 1);
        int r = suzy_pinta(&L);
        printf("   un sprite que llena la pantalla: %d relojes de 16 MHz (%d %% de un cuadro)\n", r, r * 100 / (16000000 / 60));
        CK(px(0, 0) == 7 && px(159, 101) == 7, "el sprite llena la pantalla");
        CK(r >= 16320 * 6 && r <= 16320 * 6 + 8000, "Suzy cobra 6 relojes por punto escrito (como Handy), no el triple");
    }
    /* la unidad de calculo: con signo y acumulando */
    lynx_esc(&L, 0xFC92, 0xC0);
    lynx_esc(&L, 0xFC6C, 0); lynx_esc(&L, 0xFC6D, 0); lynx_esc(&L, 0xFC6E, 0); lynx_esc(&L, 0xFC6F, 0);
    lynx_esc(&L, 0xFC52, 0x03); lynx_esc(&L, 0xFC53, 0x00); lynx_esc(&L, 0xFC54, 0xFE); lynx_esc(&L, 0xFC55, 0xFF);   /* -2 * 3 */
    uint32_t r = (uint32_t)(lynx_lee(&L, 0xFC60) | lynx_lee(&L, 0xFC61) << 8 | lynx_lee(&L, 0xFC62) << 16 | (uint32_t)lynx_lee(&L, 0xFC63) << 24);
    CK(r == (uint32_t)-6, "multiplicar con signo");
    lynx_esc(&L, 0xFC55, 0xFF);
    r = (uint32_t)(lynx_lee(&L, 0xFC6C) | lynx_lee(&L, 0xFC6D) << 8 | lynx_lee(&L, 0xFC6E) << 16 | (uint32_t)lynx_lee(&L, 0xFC6F) << 24);
    CK(r == (uint32_t)-12, "y acumular");
    lynx_esc(&L, 0xFC92, 0);
    lynx_esc(&L, 0xFC56, 0); lynx_esc(&L, 0xFC57, 0); lynx_esc(&L, 0xFC63, 1);
    CK((lynx_lee(&L, 0xFC92) & 0x40) && lynx_lee(&L, 0xFC55) == 0xFF, "dividir por cero avisa");
}

/* ---------------------------------------------------------------- el cartucho de prueba */
static uint32_t hash_img(void) { uint32_t h = 2166136261u; for (int i = 0; i < LYNX_ANCHO * LYNX_ALTO; i++) { h ^= L.pantalla[i]; h *= 16777619u; } return h; }
static void cartucho(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(ROM, 1, sizeof ROM, f); fclose(f);
    memset(&L, 0, sizeof L);
    CK(lynx_carga(&L, ROM, n, "/j/prueba.lnx") == 0 && L.blq0 == 1024, "carga el .lnx");
    lynx_pon_salida(&L, 48000);
    int cambios = 0, total = 0; int16_t ant = 0;
    for (int i = 0; i < 60; i++) {
        lynx_cuadro(&L);
        int k = lynx_saca(&L, AUD, 4096);
        if (i >= 30) for (int j = 0; j < k; j++) { if ((AUD[j * 2] > 0) != (ant > 0)) cambios++; ant = AUD[j * 2]; total++; }
    }
    CK(L.ram[0xF0F] == 0x55, "la ROM propia descifra el cargador y el juego arranca");
    CK(L.ram[0xF00] == 0x60 && L.ram[0xF01] == 0x00 && L.ram[0xF02] == 0x26 && L.ram[0xF03] == 0x06, "Suzy multiplica: $1234 x $5678");
    CK(L.ram[0xF04] == 0xCD && L.ram[0xF05] == 0x37 && L.ram[0xF08] == 5, "Suzy divide: 100000 / 7 = 14285, resto 5");
    int irq = L.ram[0xF12] | L.ram[0xF13] << 8;
    CK(irq >= 55 && irq <= 62, "la interrupcion del retrazado, a 60 Hz");
    CK((L.pantalla[0] & 0xFFFFFF) == 0xFF0000 && (L.pantalla[50 * 160 + 100] & 0xFFFFFF) == 0x0000FF, "la imagen: rojo arriba, azul debajo");
    CK((L.pantalla[30 * 160 + 45] & 0xFFFFFF) == 0xFFFFFF && (L.pantalla[36 * 160 + 45] & 0xFFFFFF) == 0x0000FF, "el sprite (10 x 8, el doble de alto)");
    CK(total > 14000 && cambios > 2 * 440 / 2 - 30 && cambios < 2 * 440 / 2 + 30, "el canal 0 suena a 440 Hz");
    L.botones = LX_A; lynx_cuadro(&L); lynx_cuadro(&L);
    CK(L.ram[0xF10] == LX_A && (L.pantalla[0] & 0xFFFFFF) == 0xFFFF00, "el boton A llega y pone amarillo el rojo");
    L.botones = LX_ARRIBA; lynx_cuadro(&L);
    CK(L.ram[0xF10] == LX_ARRIBA, "la cruceta");
    L.botones = 0; lynx_cuadro(&L);
    /* partidas guardadas */
    static uint8_t est[1 << 18];
    uint32_t t = lynx_estado_tam();
    CK(lynx_estado_guarda(&L, est, sizeof est) == t, "guardar");
    for (int i = 0; i < 5; i++) lynx_cuadro(&L);
    uint32_t h = hash_img(); int v = L.ram[0xF12];
    CK(lynx_estado_carga(&L, est, t) == 0, "cargar");
    for (int i = 0; i < 5; i++) lynx_cuadro(&L);
    CK(hash_img() == h && L.ram[0xF12] == v, "despues de cargar sigue igual");
    {   /* SOMA_917_PARTIDAS_SEGURAS: el reloj de la partida negativo o enorme (el sonido se quedaba en un bucle sin fin) */
        static uint8_t e2[1 << 18]; int64_t malos[2] = { -1, (int64_t)1 << 48 };
        for (int k = 0; k < 2; k++) {
            memcpy(e2, est, t); memcpy(e2 + 8 + offsetof(struct lynx, t), &malos[k], 8);
            CK(lynx_estado_carga(&L, e2, t) == 0 && L.t >= 0 && L.t <= ((int64_t)1 << 46), "SOMA_917: reloj de la partida, saneado");
            for (int i = 0; i < 2; i++) lynx_cuadro(&L);
        }
        CK(lynx_estado_carga(&L, est, t) == 0, "SOMA_917: y la buena otra vez");
    }
    est[0] ^= 1; CK(lynx_estado_carga(&L, est, t) != 0, "un estado roto no se carga");
    /* la pantalla girada (byte 58 de la cabecera) */
    ROM[58] = 1; memset(&L, 0, sizeof L); lynx_carga(&L, ROM, n, "/j/g.lnx");
    for (int i = 0; i < 30; i++) lynx_cuadro(&L);
    int w, hh; const uint32_t *g = lynx_imagen(&L, &w, &hh);
    CK(w == 102 && hh == 160 && g[159 * 102 + 0] == L.pantalla[0] && g[0] == L.pantalla[159], "girada a la izquierda");
    ROM[58] = 0;
    CK(lynx_carga(&L, ROM, 100, "x") != 0, "un archivo corto no se carga");
}

int main(int argc, char **argv)
{
    instrucciones();
    suzy();
    if (argc > 1) { cifrado(argv[1]); cartucho(argv[1]); }
    if (argc > 2) prueba_cpu(argv[2]);
    printf("%s  Atari Lynx (712): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
