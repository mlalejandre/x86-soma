/* SOMA_793_DECO_NGP: el Deconstructor de la Neo Geo Pocket en el anfitrion, con el cartucho de prueba de tests/ngp_rom_713.py (el
 * TLCS-900/H en $200040: la pantalla, el Z80, el sonido, un bucle con saltos). La carpeta vuelve a dar el mismo cartucho, con el codigo
 * en su direccion y las etiquetas de los saltos relativos; un cambio en el codigo llega. Y el TLCS-900/H solo: 300.000 instrucciones
 * al azar vuelven a sus mismos bytes. */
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
static uint32_t g_az = 12345u;
static uint32_t az(void) { g_az ^= g_az << 13; g_az ^= g_az >> 17; g_az ^= g_az << 5; return g_az; }

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 2) { printf("uso: test_deco_793 prueba.ngc\n"); return 1; }
    /* el TLCS-900/H: de bytes a texto y vuelta, con instrucciones al azar */
    { int dis = 0, bien = 0;
      for (int it = 0; it < 300000; it++) {
          uint8_t b[16]; for (int i = 0; i < 16; i++) b[i] = (uint8_t)az(); if (it & 1) b[0] = (uint8_t)(0x80 + az() % 0x80);
          char t[128]; uint32_t pc = 0x200000 + (az() & 0xFFFF); int l = t900_dis(b, 16, pc, t, sizeof t, 0, 0, 0, 0); if (!l) continue;
          dis++; uint8_t o[16]; const char *e = 0; int m = t900_ensambla(t, pc, 0, 0, o, &e);
          if (m == l && !memcmp(o, b, (size_t)l)) bien++; else if (dis - bien < 5) printf("   mal: %s\n", t);
      }
      printf("   TLCS-900/H: %d instrucciones, %d vuelven a sus bytes\n", dis, bien);
      CHECK(dis > 150000 && bien == dis); }
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    static uint8_t rom[1u << 20]; uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_NGP, rom, n, "Prueba de la Neo Geo Pocket", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u fotos, %u musicas\n", r.codigo_archivos, r.instrucciones, r.datos, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 1 && r.instrucciones > 60 && r.fondos >= 1);
    const char *c0 = texto("codigo/ngp_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", c0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Neo Geo Pocket Color") && strstr(texto("juego.txt"), "arranque: $200040") && strstr(texto("mapa.txt"), "consola: ngp") && strstr(texto("mapa.txt"), "cpu: tlcs900"));
    CHECK(strstr(c0, "    rom $000040\n    org $200040\n    ld xsp, $00006C00") && strstr(c0, "ld.w ($83E0), $000F") && strstr(c0, "jr z, L00_2") && strstr(c0, "jr t, L00_2") && strstr(c0, "reti") && strstr(cob, "L00: $00040"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == n && !memcmp(r.rom_hecha, rom, n) && !strcmp(r.rom_nombre, "reconstruida.ngc"));
    deco_res_libera(&r);
    { int k = busca("codigo/ngp_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "ld.b ($8800), $2C"); CHECK(p != 0);
      if (p) p[16] = 'D';
      es_escribe(0, "codigo/ngp_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      if (x) printf("   rehace: %d %s\n", x, err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, n, &pri);
      printf("   un byte cambiado: %d bytes distintos (en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x2D && rom[pri] == 0x2C);
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_793] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
