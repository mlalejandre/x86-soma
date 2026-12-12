/* SOMA_693_NEOGEO_SONIDO: prueba de anfitrion del sonido de la Neo Geo (ng_son.c con el FM de md_son.c): el SSG (frecuencia del
 * tono, ruido, envolvente), los ADPCM-A y ADPCM-B desde una ROM V hecha aqui (suenan, se paran al final y lo dicen en el estado), el
 * FM (un canal con el algoritmo 7, a la izquierda), los temporizadores y el paso a 48 kHz. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng_son.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct ng_son S;
static int16_t buf[1 << 18];
static uint8_t vrom[1 << 16];

static void reg(int parte, int r, uint8_t v) { ng_son_esc(&S, parte * 2, (uint8_t)r); ng_son_esc(&S, parte * 2 + 1, v); }
/* t milisegundos de sonido: devuelve pares; energia media y cruces por cero de cada lado */
static int corre(int ms, const struct ng_rom_v *v, long *el, long *er, int *cruces)
{
    int n = 0;
    for (int i = 0; i < ms; i++) { ng_son_avanza(&S, 4000, v); n += ng_son_saca(&S, buf + 2 * n, (int)(sizeof buf / 4) - n); }
    long a = 0, b = 0; int c = 0;
    for (int i = 1; i < n; i++) { a += labs(buf[2 * i]); b += labs(buf[2 * i + 1]); if ((buf[2 * i] >= 0) != (buf[2 * i - 2] >= 0)) c++; }
    if (el) *el = n ? a / n : 0;
    if (er) *er = n ? b / n : 0;
    if (cruces) *cruces = c;
    return n;
}

int main(void)
{
    struct ng_rom_v v = { vrom, 0, sizeof vrom, 0 };
    long l, r; int c;
    ng_son_reinicia(&S); ng_son_pon_salida(&S, 48000);
    int n = corre(1000, &v, &l, &r, 0);
    CK(n > 47500 && n < 48500, "un segundo a 48 kHz: %d pares", n);
    CK(l == 0 && r == 0, "callado al empezar (%ld %ld)", l, r);
    /* SSG: tono A de periodo 125 = 2 MHz / (16 x 125) = 1000 Hz */
    reg(0, 0, 125); reg(0, 1, 0); reg(0, 7, 0x3E); reg(0, 8, 15);
    n = corre(500, &v, &l, &r, &c);
    double hz = c / 2.0 / (n / 48000.0);
    CK(l > 1000 && r > 1000 && hz > 950 && hz < 1050, "SSG: tono de %.0f Hz (energia %ld)", hz, l);
    reg(0, 8, 0); reg(0, 7, 0x2F); reg(0, 9, 15); reg(0, 6, 4);          /* solo el ruido del canal B */
    n = corre(200, &v, &l, 0, &c);
    CK(l > 500 && c > 1000, "SSG: ruido (%ld, %d cruces)", l, c);
    reg(0, 9, 0x10); reg(0, 11, 50); reg(0, 12, 0); reg(0, 13, 0x0E);    /* envolvente en triangulo */
    corre(10, &v, 0, 0, 0); int e1 = S.ssg_epaso; corre(3, &v, 0, 0, 0);
    CK(S.ssg_epaso != e1 || S.ssg_ealt, "la envolvente avanza");
    reg(0, 13, 0x00); corre(50, &v, 0, 0, 0);
    CK(S.ssg_ehold && S.ssg_efijo == 0, "forma 0: una bajada y a cero");
    reg(0, 9, 0); reg(0, 7, 0x3F);
    corre(100, &v, 0, 0, 0);                                             /* lo que tarda el filtro de continua en asentarse */
    corre(20, &v, &l, 0, 0); CK(l < 50, "SSG callado otra vez (%ld)", l);
    /* ADPCM-A: canal 0, de $0000 a $00FF (256 bytes = 512 muestras a 18,5 kHz = 28 ms), a la derecha */
    for (int i = 0; i < 256; i++) vrom[i] = (uint8_t)(i & 1 ? 0x77 : 0xF8);
    reg(1, 0x01, 0x3F); reg(1, 0x08, 0x40 | 31);
    reg(1, 0x10, 0); reg(1, 0x18, 0); reg(1, 0x20, 0); reg(1, 0x28, 0);
    reg(1, 0x00, 0x01);
    n = corre(20, &v, &l, &r, 0);
    CK(r > 300 && l < 60, "ADPCM-A suena a la derecha (%ld %ld)", l, r);
    CK(!(ng_son_lee(&S, 2) & 1), "todavia no ha terminado");
    corre(20, &v, 0, 0, 0);
    CK(ng_son_lee(&S, 2) & 1, "ADPCM-A: el canal 0 dice que termino");
    reg(0, 0x1C, 0x01); CK(!(ng_son_lee(&S, 2) & 1), "y el indicador se borra");
    /* ADPCM-B: de $0100 a $01FF a la velocidad del chip (delta-N = 65535), los dos lados */
    for (int i = 256; i < 512; i++) vrom[i] = (uint8_t)(i & 1 ? 0x71 : 0x17);
    reg(0, 0x11, 0xC0); reg(0, 0x12, 1); reg(0, 0x13, 0); reg(0, 0x14, 1); reg(0, 0x15, 0);
    reg(0, 0x19, 0xFF); reg(0, 0x1A, 0xFF); reg(0, 0x1B, 0xFF); reg(0, 0x10, 0x80);
    corre(4, &v, &l, &r, 0);
    CK(l > 100 && r > 100, "ADPCM-B suena (%ld %ld)", l, r);
    corre(20, &v, 0, 0, 0);
    CK(ng_son_lee(&S, 2) & 0x80, "ADPCM-B termino");
    /* FM: canal 1 (el primero que existe en el YM2610), algoritmo 7, los cuatro operadores a tope, a la izquierda */
    for (int op = 0; op < 4; op++) {
        int o = op * 4 + 1;
        reg(0, 0x30 + o, 0x01); reg(0, 0x40 + o, op == 3 ? 0 : 0x7F); reg(0, 0x50 + o, 0x1F); reg(0, 0x60 + o, 0); reg(0, 0x70 + o, 0); reg(0, 0x80 + o, 0x0F);
    }
    reg(0, 0xB1, 0x07); reg(0, 0xB5, 0x80); reg(0, 0xA5, 0x22); reg(0, 0xA1, 0x69);   /* bloque 4, fnum $269: 617 x 55 556 x 8 / 2^20 = 261,5 Hz */
    reg(0, 0x28, 0xF1);
    corre(100, &v, 0, 0, 0);
    n = corre(200, &v, &l, &r, &c);
    hz = c / 2.0 / (n / 48000.0);
    CK(l > 500 && r < 50, "FM: suena a la izquierda (%ld %ld)", l, r);
    CK(hz > 255 && hz < 268, "FM: la nota es un Do central (261,5 Hz a 8 MHz): %.0f", hz);
    reg(0, 0x28, 0x01); corre(300, &v, 0, 0, 0); corre(100, &v, &l, 0, 0);
    CK(l < 50, "FM: al soltar la tecla, se calla (%ld)", l);
    /* temporizadores, como en el 692 */
    reg(0, 0x24, 0); reg(0, 0x25, 0); reg(0, 0x27, 0x05);
    ng_son_avanza(&S, 1024 * 72 + 10, &v);
    CK(ng_son_irq(&S) && (ng_son_lee(&S, 0) & 1), "temporizador A: IRQ");
    reg(0, 0x27, 0x15); CK(!ng_son_irq(&S), "y se borra");
    /* un estado roto no rompe nada */
    memset(&S.a[2], 0x7F, sizeof S.a[2]); S.ssg_epaso = 99; S.b_paso = -5; S.fm.ch[1].alg = 99;
    ng_son_sanea(&S); corre(20, &v, 0, 0, 0);
    printf("%s sonido de la Neo Geo (693): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
