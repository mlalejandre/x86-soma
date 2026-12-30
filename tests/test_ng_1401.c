/* SOMA_1401_NEOGEO_INSPECTOR: las medidas del inspector con un cartucho y una BIOS hechos aqui mismo: el tiempo libre del 68000 (con un
 * bucle de espera y con STOP), el perro guardian, los sprites por linea aunque pasen de 96, las paletas y el informe. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct ng N, M;
static uint8_t bios[0x20000], neo[4096 + 0x1000];
static uint32_t w(uint32_t o, const uint16_t *v, int k) { for (int i = 0; i < k; i++, o += 2) { bios[o] = (uint8_t)(v[i] >> 8); bios[o + 1] = (uint8_t)v[i]; } return o; }
#define W(o, ...) w(o, (const uint16_t[]){ __VA_ARGS__ }, (int)(sizeof((const uint16_t[]){ __VA_ARGS__ }) / 2))
/* espera: 0 mira una variable en bucle, 1 STOP, 2 cuenta sin parar (nunca libre), 3 mira la variable tocando el perro; vueltas: el trabajo de
 * cada VBL (10 ciclos cada una) */
static void monta(int espera, int vueltas, int perro)
{
    memset(bios, 0xFF, sizeof bios);
    W(0, 0x0010, 0xF300, 0x00C0, 0x0100);
    for (uint32_t v = 2; v < 64; v++) W(v * 4, 0x00C0, 0x0300);
    W(0x64, 0x00C0, 0x0200); W(0x300, 0x4E73);
    uint32_t o = W(0x100, 0x33FC, 0x0007, 0x003C, 0x000C);                                 /* quita las interrupciones del arranque */
    if (espera == 1) W(o, 0x4E72, 0x2000, 0x60FA);                                         /* stop #$2000; bra */
    else {
        o = W(o, 0x46FC, 0x2000);
        if (espera == 0) W(o, 0x4A79, 0x0010, 0x0000, 0x60F8);                             /* tst.w $100000; bra */
        else if (espera == 2) W(o, 0x5280, 0x60FC);                                        /* addq.l #1,d0; bra */
        else W(o, 0x13C0, 0x0030, 0x0001, 0x4A79, 0x0010, 0x0000, 0x60F2);                 /* move.b d0,$300001; tst.w; bra */
    }
    o = W(0x200, 0x33FC, 0x0004, 0x003C, 0x000C);
    if (perro) o = W(o, 0x13C0, 0x0030, 0x0001);
    if (vueltas) o = W(o, 0x3E3C, (uint16_t)(vueltas - 1), 0x51CF, 0xFFFE);                 /* move.w #n,d7; dbra d7,* */
    W(o, 0x4E73);
    memset(neo, 0, sizeof neo); memcpy(neo, "NEO\1", 4); neo[5] = 0x10;                     /* P de 4 KB */
    const uint8_t *pz[NGP_N] = { bios, 0, 0, 0 }; uint32_t pt[NGP_N] = { sizeof bios, 0, 0, 0 };
    CK(ng_carga(&N, neo, sizeof neo, pz, pt, 0) == 0 && !N.med_on, "carga (y sin medir)");
}
static double cpu(int espera, int vueltas, int perro)
{
    monta(espera, vueltas, perro); ng_mide(&N, 1);
    for (int i = 0; i < 61; i++) ng_cuadro(&N);
    CK(N.med.cuadros == 60, "60 cuadros enteros: %u", N.med.cuadros);
    return 100.0 * (double)N.med.cpu_suma / N.med.cuadros / NGM_CUADRO;
}
static void sprite(int i, int y, int alto, int x, int pal)
{
    for (int t = 0; t < 32; t++) N.vram[i * 64 + t * 2 + 1] = (uint16_t)(pal << 8);
    N.vram[0x8000 + i] = 0x0FFF; N.vram[0x8200 + i] = (uint16_t)(((0x200 - 16 - y) & 0x1FF) << 7 | alto); N.vram[0x8400 + i] = (uint16_t)(x << 7);
}

int main(void)
{
    static char o[4096]; double c;
    for (int e = 0; e < 4; e++) if (e != 2) {
        c = cpu(e, 0, 1); CK(c < 1, "espera %d sin trabajo: %.2f %%", e, c); CK(!N.med.cuadros_llenos, "le sobra tiempo");
        c = cpu(e, 10000, 1); CK(c > 49 && c < 51, "espera %d con 100000 ciclos de trabajo: %.2f %%", e, c);
        CK(N.med.cpu_max < NGM_CUADRO * 51 / 100, "y ninguno de mas: %u", N.med.cpu_max);
        c = cpu(e, 20000, 1); CK(c > 97 && c < 101, "espera %d, casi lleno: %.2f %%", e, c);
    }
    c = cpu(2, 0, 1); CK(c > 99.9 && N.med.cuadros_llenos == 60, "un bucle que cuenta no es esperar: %.2f %%, %u llenos", c, N.med.cuadros_llenos);
    /* medir no cambia el juego */
    monta(0, 5000, 1); for (int i = 0; i < 30; i++) ng_cuadro(&N);
    M = N; monta(0, 5000, 1); ng_mide(&N, 1); for (int i = 0; i < 30; i++) ng_cuadro(&N);
    CK(!memcmp(N.ram, M.ram, sizeof N.ram) && N.cpu.pc == M.cpu.pc && N.ciclos68 == M.ciclos68 && ng_estado_tam() < 512u * 1024u, "medir no cambia el juego");
    /* el perro guardian */
    CK(N.med.perro_max == 1, "se toca en cada cuadro: %u", N.med.perro_max);
    (void)cpu(0, 100, 0); CK(N.med.perro_max >= 60, "nunca se toca: %u", N.med.perro_max);
    ng_informe(&N.med, o, sizeof o); CK(strstr(o, "se reinicia sola") != 0, "el informe avisa del perro: %s", o);

    /* sprites: 100 en las lineas 40 a 55, uno fuera de la pantalla por la derecha y otro encadenado */
    monta(1, 0, 1); ng_mide(&N, 1);
    for (int i = 1; i <= 98; i++) sprite(i, 40, 1, (i * 3) % 300, i % 20);
    sprite(99, 40, 1, 340, 200);
    N.vram[0x8000 + 100] = 0x0FFF; N.vram[0x8200 + 100] = 0x40; N.vram[0x8400 + 100] = 0;
    sprite(150, 100, 4, 10, 77);
    for (int i = 0; i < 10; i++) ng_cuadro(&N);
    CK(N.med.peor_n == 100 && N.med.peor_linea == 40, "la peor linea: %u en la %u", N.med.peor_n, N.med.peor_linea);
    CK(N.med.lineas[39] == 0 && N.med.lineas[55] == 100 && N.med.lineas[56] == 0 && N.med.lineas[100] == 1 && N.med.lineas[163] == 1 && N.med.lineas[164] == 0, "linea a linea");
    CK(N.med.cuadros_mal == N.med.cuadros && N.med.cuadros == 9, "todos los cuadros mal: %u de %u", N.med.cuadros_mal, N.med.cuadros);
    CK(N.med.sprites_max == 99, "los de fuera cuentan en la linea y no en la pantalla: %u", N.med.sprites_max);
    CK(N.med.paletas_max == 21, "paletas 0-19 y la 77, no la 200: %u", N.med.paletas_max);
    ng_informe(&N.med, o, sizeof o);
    CK(strstr(o, "100 de 96 en la l\303\255nea 40") && strstr(o, "deja 4 sin dibujar") && strstr(o, "las l\303\255neas 40-55."), "el informe: %s", o);
    fputs(o, stdout);
    /* con cualquier cosa dentro y cualquier tamano, el informe no se sale */
    struct ng_medida z; srand(1401);
    for (int k = 0; k < 400; k++) {
        for (size_t i = 0; i < sizeof z; i++) ((uint8_t *)&z)[i] = (uint8_t)(k ? rand() : 0xFF);
        uint32_t cap = k < 40 ? (uint32_t)k : (uint32_t)(rand() % 1500); char *h = malloc(cap ? cap : 1);
        uint32_t r = ng_informe(&z, h, cap); CK(cap ? r < cap && strlen(h) == r : r == 0, "informe en %u bytes: %u", cap, r); free(h);
    }
    memset(&z, 0, sizeof z); ng_informe(&z, o, sizeof o); CK(strstr(o, "ning\303\272n cuadro") != 0, "sin cuadros lo dice");
    printf("%s Neo Geo, inspector (1401): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
