/* SOMA_792_DECO_CPC: el Deconstructor del Amstrad CPC en el anfitrion, con la instantanea y la ROM del sistema de prueba de
 * tests/cpc_prueba_736.py (el programa en $4000 pone la Gate Array, el CRTC y la pantalla). La carpeta vuelve a dar la misma
 * instantanea, con el codigo del Z80 en su direccion; un cambio en el codigo llega; sin la ROM del sistema, el error. */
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
static uint8_t g_bios[12 + 65536]; static uint32_t g_bn;
static const uint8_t *pide(const char *nombre, uint32_t *n) { (void)nombre; *n = g_bn; return g_bn ? g_bios : 0; }

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 3) { printf("uso: test_deco_792 prueba_736.sna sistema_736.rom\n"); return 1; }
    static uint8_t rom[1u << 20]; uint32_t n;
    { FILE *f = fopen(argv[1], "rb"); if (!f) return 1; n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f); }
    { FILE *f = fopen(argv[2], "rb"); if (!f) return 1; uint32_t s = (uint32_t)fread(g_bios + 12, 1, 65536, f); fclose(f);
      g_bios[0] = (uint8_t)s; g_bios[1] = (uint8_t)(s >> 8); g_bios[2] = (uint8_t)(s >> 16); g_bn = 12 + s; }
    deco_pide_bios = pide;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_CPC, rom, n, "Prueba del CPC", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u fotos, %u musicas\n", r.codigo_archivos, r.instrucciones, r.datos, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 2 && r.instrucciones > 100 && r.fondos >= 1);
    const char *c0 = texto("codigo/cpc_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", c0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Amstrad CPC") && strstr(texto("juego.txt"), "instant\303\241nea (.sna)") && strstr(texto("mapa.txt"), "consola: cpc") && strstr(texto("mapa.txt"), "cpu: z80"));
    CHECK(strstr(c0, "    rom $04100\n    org $4000\n    di\n    ld sp, $BFF0") && strstr(c0, "jr nz, L00_400E") && strstr(cob, "L00: $04100"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == n && !memcmp(r.rom_hecha, rom, n) && !strcmp(r.rom_nombre, "reconstruida.sna"));
    deco_res_libera(&r);
    { int k = busca("codigo/cpc_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "ld sp, $BFF0"); CHECK(p != 0);
      if (p) p[10] = 'E';
      es_escribe(0, "codigo/cpc_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, n, &pri);
      printf("   un byte cambiado: %d bytes distintos (en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && pri == 0x4102 && r.rom_hecha[pri] == 0xE0 && rom[pri] == 0xF0);
      deco_res_libera(&r); }
    g_bn = 0;
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    memset(&r, 0, sizeof r);
    x = deco_deshace(DECO_CPC, rom, n, "Prueba del CPC", 0, &ES, &r, err, sizeof err);
    CHECK(x == DECO_E_BIOS && strstr(err, "ROM del Amstrad"));
    deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_792] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
