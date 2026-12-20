/* SOMA_906_32X_JUEGOS: lo que se arreglo del 32X con juegos de verdad en mente.
 *   - Reconocer la ROM: con "SEGA 32X" en la cabecera o, si no (los del kit de Chilly Willy dicen "SEGA GENESIS"), por el arranque
 *     estandar del 32X en 0x3F0; una de Mega Drive que arranca en otro sitio no.
 *   - El condensador de la salida del PWM: con el PWM quieto lejos del centro (en 1), el sonido vuelve a cero en una fraccion de
 *     segundo (antes se quedaba en -12000 y saturaba el sonido de la Mega Drive: estridente); un tono sigue sonando.
 *   - La DMA del SH-2 con TCR a 0 hace 0x1000000 transferencias (antes acababa en la primera).
 *   - emulacion.txt: las direcciones que no se emulan (de los SH-2 y de la 68000), las instrucciones ilegales y el PWM. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "s32x.h"

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static struct s32x S;
void s32x_prueba_dma(struct s32x *s, int k, int canal);
static uint8_t ROM[0x20000];
static int16_t A[8192];
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void sh16(uint32_t a, uint16_t v) { S.actual = 0; S.sh[0].esc16(S.sh[0].ctx, a, v); S.actual = -1; }
/* un cuadro y lo que dio el sonido: media y extremos del canal izquierdo */
static void cuadro(int32_t *media, int32_t *mn, int32_t *mx)
{
    s32x_cuadro(&S); int n = s32x_saca(&S, A, 2048);
    int64_t s = 0; *mn = 32767; *mx = -32768;
    for (int i = 0; i < n; i++) { int32_t v = A[i * 2]; s += v; if (v < *mn) *mn = v; if (v > *mx) *mx = v; }
    *media = n ? (int32_t)(s / n) : 0;
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    /* ---- reconocer */
    memset(ROM, 0, sizeof ROM);
    memcpy(ROM + 0x100, "SEGA GENESIS    ", 16); pon32(ROM, 0x01000000); pon32(ROM + 4, 0x3F0);
    CK(s32x_es_rom(ROM, sizeof ROM), "SEGA GENESIS que arranca en 0x3F0: 32X");
    pon32(ROM + 4, 0x200);
    CK(!s32x_es_rom(ROM, sizeof ROM), "SEGA GENESIS que arranca en 0x200: Mega Drive");
    memcpy(ROM + 0x100, "SEGA 32X        ", 16);
    CK(s32x_es_rom(ROM, sizeof ROM), "SEGA 32X: 32X, arranque donde sea");
    memcpy(ROM + 0x100, "NADA            ", 16); pon32(ROM + 4, 0x3F0);
    CK(!s32x_es_rom(ROM, sizeof ROM) && !s32x_es_rom(ROM, 0x100), "sin SEGA, o corta: no");

    /* un cartucho que no hace nada: la 68000 en un bucle (bra.s *) en 0x200; los SH-2 sin soltar */
    memcpy(ROM + 0x100, "SEGA 32X        ", 16); pon32(ROM, 0x00FFFF00); pon32(ROM + 4, 0x200); ROM[0x200] = 0x60; ROM[0x201] = 0xFE;
    CK(s32x_carga(&S, ROM, sizeof ROM, -1) == 0, "carga");
    s32x_pon_salida(&S, 44100);

    /* ---- el PWM quieto en 1 (lo mas bajo): sin condensador, -12000 para siempre */
    sh16(0x00004032, 1047);                              /* 22 kHz */
    sh16(0x00004030, 0x0005);                            /* izquierdo y derecho, cada uno lo suyo */
    sh16(0x00004038, 1); sh16(0x00004038, 1); sh16(0x00004038, 1);
    int32_t me, mn, mx, primero = 0;
    cuadro(&me, &mn, &mx); primero = mn;
    for (int f = 0; f < 30; f++) { sh16(0x00004038, 1); cuadro(&me, &mn, &mx); }
    if (getenv("VER")) printf("  PWM quieto: al empezar %d, medio segundo despues media %d (%d..%d)\n", primero, me, mn, mx);
    CK(primero < -5000, "al empezar se oye el escalon (el condensador no lo quita de golpe)");
    CK(me > -300 && me < 300 && mn > -600, "medio segundo despues, la continua ya no esta (antes -12000 para siempre)");
    /* un tono de 30 Hz (un cuadro arriba, otro abajo) sigue sonando */
    int32_t mn2 = 32767, mx2 = -32768;
    for (int f = 0; f < 20; f++) { for (int k = 0; k < 3; k++) sh16(0x00004038, (f & 1) ? 1000 : 47); cuadro(&me, &mn, &mx); if (f > 4) { if (mn < mn2) mn2 = mn; if (mx > mx2) mx2 = mx; } }
    if (getenv("VER")) printf("  tono: %d..%d\n", mn2, mx2);
    CK(mx2 - mn2 > 15000, "un tono sigue sonando fuerte");
    struct s32x_salud z = S.salud;
    CK(z.pwm_pulsos > 10000 && z.pwm_vacios > 1000, "se cuentan los pulsos y los que no tenian muestra");
    for (int k = 0; k < 5; k++) sh16(0x00004038, 500);
    CK(S.salud.pwm_llenos >= 2, "y las escrituras con la cola llena");

    /* ---- DMA con TCR a 0: 0x1000000 transferencias (la de pedido propio para a las 0x100000 en cada vuelta) */
    struct sh2 *c = &S.sh[0];
    c->sar[0] = 0x26000000; c->dar[0] = 0x26000004; c->tcr[0] = 0; c->dmaor = 1; c->chcr[0] = 0x0200 | 1;   /* SDRAM a SDRAM, fijos, de a byte */
    s32x_prueba_dma(&S, 0, 0);
    CK(c->tcr[0] == 0xF00000 && !(c->chcr[0] & 2), "TCR a 0: tras 0x100000 transferencias quedan 0xF00000 (antes acababa en la primera)");
    c->tcr[0] = 3; c->chcr[0] = 0x0200 | 1;
    s32x_prueba_dma(&S, 0, 0);
    CK(c->tcr[0] == 0 && (c->chcr[0] & 2), "TCR a 3: tres y acaba");

    /* ---- emulacion.txt */
    S.actual = 0; (void)c->lee16(c->ctx, 0x00004500); c->esc16(c->ctx, 0x08000000, 1); (void)c->lee16(c->ctx, 0x00004500); S.actual = -1;
    (void)s32x_lee16(&S.md, 0xA15150); s32x_esc16(&S.md, 0xA151C0, 7);
    S.sdram[0x100] = 0xFF; S.sdram[0x101] = 0xFF; c->pc = 0x06000100; c->sr = 0xF0; c->vbr = 0x06000000;
    S.actual = 0; (void)sh2_paso(c); S.actual = -1;
    CK(c->ilegales == 1 && c->pc_ilegal == 0x06000100, "una instruccion ilegal se cuenta");
    static char t[4000];
    uint32_t n = s32x_salud_txt(&S, t, sizeof t);
    if (getenv("VER")) printf("%s", t);
    CK(n == strlen(t) && n > 200, "el texto");
    CK(strstr(t, "direcciones que no se emulan: 4 (SH-2 lee 0x00004500, SH-2 escribe 0x08000000, 68000 lee 0x00A15150, 68000 escribe 0x00A151C0)"), "las direcciones raras, sin repetir");
    CK(strstr(t, "maestro: PC ") && strstr(t, "instrucciones ilegales 1 (la ultima en 0x06000100)"), "las ilegales");
    CK(strstr(t, "PWM: control 0x00000005, ciclo 1047"), "el PWM");
    CK(strstr(t, "los SH-2 sueltos: NO"), "los SH-2 sin soltar");
    /* SOMA_920_32X_DATOS: lo que escribe el juego en el PWM, el sonido que sale y como se mezcla la imagen */
    CK(S.salud.pwm_escritas > 50 && S.salud.pwm_max > S.salud.pwm_min && S.salud.pwm_cambios > 10, "SOMA_920: las muestras escritas");
    CK(S.salud.sal_n > 1000 && S.salud.pwm_sal_suma > 0, "SOMA_920: el sonido que sale se mide");
    CK(strstr(t, "PWM, lo que escribe el juego: ") && strstr(t, "sonido que sale (media de |muestra|): PWM ") && strstr(t, "imagen del 32X, lineas por modo: ") && strstr(t, "puntos (de cada 1000): "), "SOMA_920: y lo dice el texto");
    s32x_reinicia(&S);
    CK(S.salud.raros_n == 0 && S.salud.pwm_pulsos == 0, "al reiniciar, de cero");
    printf("%s  32X con juegos (906): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok ", checks, fails);
    return fails ? 1 : 0;
}
