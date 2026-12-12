/* SOMA_715_NEOGEO_CD: prueba de anfitrion de los discos (disco.c) y de la Neo Geo CD (ngcd.c) con el disco de prueba de
 * tests/ngcd_disco_715.py: el .cue, el contenedor que arma Consolas, la BIOS de SOMA (IPL.TXT, peticiones 0 y 2, mandos, Start,
 * UPLOAD, lista de archivos, pista de audio), la imagen, el Z80, la memoria de partidas y los estados. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "disco.h"
#include "ngcd.h"
#define EMU_BUF_PRUEBA (1u << 20)               /* EMU_BUF_MAX de emu_abi.h: mas grande que el bufer, va a trozos */

static int g_ok, g_mal;
#define CK(c, ...) do { if (c) g_ok++; else { g_mal++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t *lee(const char *r, long *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1); if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { fclose(f); free(b); return 0; }
    fclose(f); b[*n] = 0; return b;
}
static int lee_mem(void *ctx, uint64_t off, uint8_t *b, uint32_t n) { memcpy(b, (const uint8_t *)ctx + off, n); return 0; }
/* lo que hace Consolas con un .cue: la cabecera y los archivos detras */
static uint8_t *contenedor(const char *dir, const char *cue, uint32_t *tam)
{
    char r[400]; snprintf(r, sizeof r, "%s/%s", dir, cue);
    long n; char *t = (char *)lee(r, &n); if (!t) return 0;
    static struct disco_cue c; if (disco_cue(t, (uint32_t)n, &c)) { free(t); return 0; }
    free(t);
    uint64_t ta[DISCO_ARCH]; uint8_t *d[DISCO_ARCH];
    for (int f = 0; f < c.narch; f++) { long k; snprintf(r, sizeof r, "%s/%s", dir, c.arch[f]); d[f] = lee(r, &k); if (!d[f]) return 0; ta[f] = (uint64_t)k; }
    uint8_t cab[DISCO_CAB]; uint64_t total = disco_arma(&c, ta, cab);
    if (!total) return 0;
    uint8_t *img = malloc(total); memcpy(img, cab, DISCO_CAB);
    uint64_t o = DISCO_CAB; for (int f = 0; f < c.narch; f++) { memcpy(img + o, d[f], ta[f]); o += ta[f]; free(d[f]); }
    if (disco_completa(img, lee_mem, img)) return 0;
    *tam = (uint32_t)total;
    return img;
}
static uint32_t px(struct ngcd *c, int x, int y) { return c->ng.pantalla[y * NG_ANCHO + x] & 0xFFFFFF; }
static int domina(uint32_t p, int canal) { int v[3] = { (int)(p >> 16 & 255), (int)(p >> 8 & 255), (int)(p & 255) }; return v[canal] > 150 && v[(canal + 1) % 3] < 80 && v[(canal + 2) % 3] < 80; }
static void cuadros(struct ngcd *c, int n) { for (int i = 0; i < n; i++) { c->ng.destino = c->ng.pantalla; ngcd_cuadro(c); int16_t o[2048]; ngcd_saca(c, o, 1024); } }
static uint32_t ram32(struct ngcd *c, uint32_t a) { return (uint32_t)c->prg[a] << 24 | (uint32_t)c->prg[a + 1] << 16 | (uint32_t)c->prg[a + 2] << 8 | c->prg[a + 3]; }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build/tests/ngcd_715";
    /* ---------------------------------------------------------------- el .cue */
    { static struct disco_cue c;
      const char *t = "REM x\nFILE \"a b.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n  TRACK 02 AUDIO\n    PREGAP 00:02:00\n    INDEX 01 01:00:00\n"
                      "FILE pista3.bin BINARY\n  TRACK 03 AUDIO\n    INDEX 00 00:00:00\n    INDEX 01 00:02:00\n";
      CK(!disco_cue(t, (uint32_t)strlen(t), &c) && c.narch == 2 && c.n == 3 && !strcmp(c.arch[0], "a b.bin") && !strcmp(c.arch[1], "pista3.bin"), "un .cue con dos archivos");
      CK(c.p[1].tipo == DP_AUDIO && c.p[1].idx1 == 4500 && c.p[1].pregap == 150 && c.p[2].idx1 == 150 && c.p[0].tam_sector == 2352, "pistas, INDEX y PREGAP");
      uint64_t ta[2] = { 2352ull * 6000, 2352ull * 1000 }; uint8_t cab[DISCO_CAB];
      uint64_t tot = disco_arma(&c, ta, cab);
      CK(tot == DISCO_CAB + ta[0] + ta[1] && disco_es_cab(cab, DISCO_CAB), "la cabecera del contenedor");
      static struct disco d; uint8_t *falso = calloc(1, (size_t)tot); memcpy(falso, cab, DISCO_CAB);
      CK(!disco_abre(&d, falso, (uint32_t)tot) && d.n == 3 && d.p[1].lba == 4500 + 150 && d.p[2].lba == 6000 + 150 + 150 && d.p[2].sectores == 850 && d.fin == 7150,
         "las LBA (pausas del archivo y PREGAP): %u %u %u", d.p[1].lba, d.p[2].lba, d.fin);
      CK(disco_datos(&d, 10) && !disco_datos(&d, 4700) && disco_audio(&d, 4700) && !disco_audio(&d, 4600), "datos y audio por sector");
      free(falso);
      const char *malos[] = { "TRACK 01 MODE1/2352\n", "FILE x BINARY\nTRACK 01 MODE9/1\nINDEX 01 00:00:00\n", "FILE x BINARY\nTRACK 01 AUDIO\nINDEX 01 00:61:00\n", "FILE x BINARY\nTRACK 01 AUDIO\n" };
      int bien = 0; for (int i = 0; i < 4; i++) bien += disco_cue(malos[i], (uint32_t)strlen(malos[i]), &c) == 0;
      CK(!bien, "los .cue mal hechos no pasan");
      CK(disco_es_ext("/x/Juego.CUE") && disco_es_ext("a.iso") && !disco_es_ext("a.bin") && !disco_es_ext("cue"), "las extensiones"); }
    /* ---------------------------------------------------------------- el disco de prueba */
    uint32_t tam = 0; uint8_t *img = contenedor(dir, "prueba_715.cue", &tam);
    CK(img != 0, "el disco de prueba (%s)", dir);
    if (!img) { printf("MAL Neo Geo CD (715): %d comprobaciones, %d fallos\n", g_ok + g_mal, g_mal); return 1; }
    CK((disco_marcas(img) & DM_IPL) != 0, "IPL.TXT en la raiz");
    static struct disco d; CK(!disco_abre(&d, img, tam) && d.n == 2 && !strcmp(d.volumen, "SOMA_PRUEBA_715"), "el volumen ISO 9660: %s", d.volumen);
    uint32_t lba, t; CK(!disco_busca(&d, "ipl.txt", &lba, &t) && t > 20 && !disco_busca(&d, "TEST.PRG;1", &lba, &t) && disco_busca(&d, "NADA.PRG", &lba, &t), "buscar archivos");
    { long n; char r[400]; snprintf(r, sizeof r, "%s/prueba_715.iso", dir); uint8_t *iso = lee(r, &n); uint64_t ta = (uint64_t)n; uint8_t cab[DISCO_CAB];
      uint64_t tot = iso ? disco_arma(0, &ta, cab) : 0; uint8_t *im = tot ? malloc(tot) : 0;
      if (im) { memcpy(im, cab, DISCO_CAB); memcpy(im + DISCO_CAB, iso, (size_t)n); disco_completa(im, lee_mem, im); }
      CK(im && (disco_marcas(im) & DM_IPL) && !memcmp(disco_sector0(im), iso, 512), "el .iso, igual");
      free(iso); free(im); }

    static struct ngcd c;
    CK(ngcd_carga(&c, img, tam, 1) == 0 && !strcmp(c.titulo, "SOMA PRUEBA 715"), "cargar el disco (%s)", c.titulo);
    { uint8_t basura[DISCO_CAB + 4096]; memset(basura, 0, sizeof basura); static struct ngcd x; CK(ngcd_carga(&x, basura, sizeof basura, 1) == -1, "lo que no es un disco"); }
    ngcd_salida(&c, 48000);
    cuadros(&c, 3);
    CK(c.arrancado && c.prg[0x100020] == 1 && c.fallo == 0, "la BIOS carga IPL.TXT y le pide al juego que se prepare (%u, fallo %06X)", c.prg[0x100020], c.fallo);
    CK(c.prg[0x122] == 0x4E && c.fix[32] == 0x11 && c.spr[1] == 0xFF && c.zram[0x66] == 0xDB, "el programa, la capa fija, los sprites y el Z80 en su sitio");
    cuadros(&c, 20);
    CK(ram32(&c, 0x100040) >> 16 == 0xC0DE && c.peticion == 2, "y luego que juegue");
    CK(!memcmp(&c.prg[0x100100], "\xDE\xAD\xBE\xEF\x01\x23\x45\x67", 8), "UPLOAD a la RAM del programa");
    { int b = 1; for (int i = 0; i < 64; i++) b &= c.prg[0x180000 + i] == i; CK(b, "la lista de archivos: DATA.PRG a $180000"); }
    CK(c.copia[0] == 0x55 && c.copia_sucia, "la memoria de partidas");
    CK(c.prg[0x100011] == 0x42 && c.z80_on, "el Z80 responde a su orden (%02X)", c.prg[0x100011]);
    uint32_t v0 = ram32(&c, 0x100000); cuadros(&c, 60);
    uint32_t v1 = ram32(&c, 0x100000);
    CK(v1 - v0 >= 58 && v1 - v0 <= 62, "la VBL del juego, una por cuadro (%u)", v1 - v0);
    CK(domina(px(&c, 300, 200), 0), "el fondo rojo (%06X)", px(&c, 300, 200));
    CK(domina(px(&c, 11, 3), 1), "la capa fija, verde (%06X)", px(&c, 11, 3));
    CK(domina(px(&c, 47, 47), 2), "el sprite, azul (%06X)", px(&c, 47, 47));
    CK(c.sonando && c.disco.p[1].num == 2 && c.cd_lba >= c.disco.p[1].lba, "la pista 2, sonando");
    { c.ng.destino = c.ng.pantalla; ngcd_cuadro(&c); int16_t o[4096]; int k = ngcd_saca(&c, o, 2048), fuerte = 0;
      for (int i = 0; i < k * 2; i++) if (o[i] > 3000 || o[i] < -3000) fuerte++;
      CK(k > 700 && k < 900 && fuerte > k / 2, "y se oye (%d pares, %d fuertes)", k, fuerte); }
    cuadros(&c, 200);
    CK(!c.sonando, "al acabar la pista, el CD se para");
    c.ng.mandos[0] = NG_A | NG_DCHA; cuadros(&c, 3);
    CK(c.prg[0x100010] == (16 | 8), "los mandos, donde los deja la BIOS (%02X)", c.prg[0x100010]);
    c.ng.mandos[0] = NG_START; cuadros(&c, 3); c.ng.mandos[0] = 0; cuadros(&c, 2);
    CK(c.prg[0x100030] == 1, "Start: la BIOS llama a PLAYER_START con un jugador (%u)", c.prg[0x100030]);
    /* estados */
    uint32_t et = ngcd_estado_tam(); uint8_t *e = malloc(et);
    CK(et > EMU_BUF_PRUEBA && ngcd_estado_guarda(&c, e, et) == et, "guardar (%u bytes: van a trozos)", et);
    uint32_t a = ram32(&c, 0x100000); cuadros(&c, 30);
    CK(ngcd_estado_carga(&c, e, et) == 0 && ram32(&c, 0x100000) == a, "cargar");
    cuadros(&c, 5); CK(ram32(&c, 0x100000) == a + 5 && domina(px(&c, 47, 47), 2), "y sigue igual");
    e[0] ^= 1; CK(ngcd_estado_carga(&c, e, et) != 0, "un estado roto no se carga"); e[0] ^= 1;
    memcpy(e + 8 + offsetof(struct ng, p) + (offsetof(struct ngcd, titulo) - offsetof(struct ngcd, prg)), "OTRO", 5);
    CK(ngcd_estado_carga(&c, e, et) != 0, "ni el de otro disco");
    /* reiniciar: vuelve a arrancar desde el disco */
    ngcd_reinicia(&c); cuadros(&c, 30);
    CK(c.arrancado && ram32(&c, 0x100040) >> 16 == 0xC0DE && c.prg[0x100020] == 1, "reiniciar");
    /* una entrada de la BIOS que no existe: se para alli (no se pierde por la memoria) */
    c.ng.cpu.pc = 0xC01000; cuadros(&c, 1);
    CK(c.fallo == 0xC01000 && (c.ng.cpu.pc & 0xFFFFFF) == NB_PARADA, "una llamada que la BIOS no tiene");
    free(e); free(img);
    printf("%s Neo Geo CD (715): %d comprobaciones, %d fallos\n", g_mal ? "MAL" : "ok ", g_ok + g_mal, g_mal);
    return g_mal != 0;
}
