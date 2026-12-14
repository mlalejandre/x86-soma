/* SOMA_790_DECO_32X: el Deconstructor del 32X en el anfitrion, con el cartucho de prueba del 32X (tests/s32x_rom_711.py: la 68000
 * arranca en $400, sigue en $880000 y suelta los SH-2, cuyo programa copia la BIOS de $2000 de la ROM a la SDRAM). La carpeta lleva
 * los dos procesadores ("cpu 68000" y "cpu sh2") en sus direcciones; lo que cargan los mov.l @(...,pc) va con su etiqueta (y las
 * rutinas que se llaman asi, con dl); vuelve a dar la misma ROM; un cambio en el codigo de cada procesador llega, con la suma de la
 * cabecera rehecha. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

#define NA 4096
static struct { char ruta[96]; uint8_t *d; uint32_t n; } A[NA]; static int nA;
static int busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return i; return -1; }
static int es_escribe(void *ctx, const char *r, const uint8_t *d, uint32_t n)
{
    (void)ctx; int i = busca(r); if (i < 0) { if (nA >= NA) return -1; i = nA++; snprintf(A[i].ruta, sizeof A[i].ruta, "%s", r); } else free(A[i].d);
    A[i].d = malloc(n + 1); memcpy(A[i].d, d, n); A[i].d[n] = 0; A[i].n = n; return 0;
}
static int es_lee(void *ctx, const char *r, uint8_t **d)
{
    (void)ctx; int i = busca(r); if (i < 0) return -1;
    *d = malloc(A[i].n + 1); memcpy(*d, A[i].d, A[i].n); (*d)[A[i].n] = 0; return (int)A[i].n;
}
static const struct deco_es ES = { 0, es_escribe, es_lee, 0, 0 };
static const char *texto(const char *r) { int k = busca(r); return k >= 0 ? (const char *)A[k].d : ""; }
static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }

/* el cargador de cc65 (la cabecera .lnx, el cifrado y el segundo, hasta su directorio): de tests/lynx_rom_712.py */
static uint16_t suma(const uint8_t *r, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0x200; i + 1 < n; i += 2) s = (uint16_t)(s + (r[i] << 8 | r[i + 1])); return s; }
static int cambia(const char *ruta, const char *de, const char *a)
{
    int k = busca(ruta); if (k < 0) return -1;
    char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
    char *p = strstr(t, de); if (!p) { free(t); return -1; }
    memcpy(p, a, strlen(a));
    es_escribe(0, ruta, (uint8_t *)t, (uint32_t)strlen(t)); free(t); return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 2) { printf("uso: test_deco_790 rom.32x\n"); return 1; }
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    static uint8_t rom[1u << 20]; uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_32X, rom, n, "Prueba del 32X", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u fotos, %u musicas\n", r.codigo_archivos, r.instrucciones, r.datos, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == n / 65536 && r.instrucciones > 900 && r.fondos >= 1);
    const char *c0 = texto("codigo/rom_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", c0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: 32X") && strstr(texto("juego.txt"), "SOMA 32X PRUEBA") && strstr(texto("mapa.txt"), "consola: 32x") && strstr(texto("mapa.txt"), "sumas: si"));
    CHECK(strstr(c0, "    cpu 68000\n    rom $000412\n    org $880412") && strstr(c0, "    cpu sh2\n    rom $002400\n    org $06000400"));
    CHECK(strstr(c0, "cmpi.l #$4D415253,($00A130EC).l") && strstr(c0, "mov.l @(L03_06000414,pc), r0") && strstr(c0, "jsr @r0") && strstr(c0, "L03_06000414:\n    dl L03_0600079C"));
    CHECK(strstr(cob, "de la 68000 y") && strstr(cob, "SH-2 en $06000400") && strstr(texto("juego.txt"), "a $06000000"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == n && !memcmp(r.rom_hecha, rom, n) && !strcmp(r.rom_nombre, "reconstruida.32x"));
    deco_res_libera(&r);
    /* un cambio en cada procesador: llegan, y la suma de la cabecera se rehace */
    CHECK(!cambia("codigo/rom_00.asm", "    mov.l r5, @-r15", "    mov.l r6, @-r15") && !cambia("codigo/rom_00.asm", "move.w #$BAD1", "move.w #$BAD2"));
    memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, n, &pri);
    int sh = 0, m68 = 0;
    if (!x) for (uint32_t i = 0x200; i < n; i++) if (r.rom_hecha[i] != rom[i]) { if (rom[i] == 0x2F && r.rom_hecha[i] == 0x2F) continue; if (i >= 0x2000 && rom[i] == 0x56 && r.rom_hecha[i] == 0x66) sh++; if (i < 0x2000 && rom[i] == 0xD1 && r.rom_hecha[i] == 0xD2) m68++; }
    printf("   dos cambios: %d bytes distintos (el primero en %05X)\n", kd, pri);
    CHECK(!x && !r.identica && sh == 1 && m68 == 1 && kd >= 2 && kd <= 4 && suma(r.rom_hecha, n) == (uint16_t)(r.rom_hecha[0x18E] << 8 | r.rom_hecha[0x18F]));
    deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_790] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
