/* SOMA_716_MEGACD: prueba de anfitrion del Mega-CD (mcd.c) con el disco de prueba de tests/mcd_disco_716.py: la BIOS de SOMA en las
 * dos CPU (el IP y el SP del sector 0), la comunicacion, la Word RAM, el CDC (CDCTRN y DMA), el CD de audio, el PCM, la memoria de
 * partidas, el temporizador, el procesador de graficos, la imagen y los estados. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "disco.h"
#include "mcd.h"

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
static void cuadros(struct mcd *c, int n) { for (int i = 0; i < n; i++) { mcd_cuadro(c); int16_t o[4096]; mcd_saca(c, o, 2048); } }
static uint32_t ram32(struct mcd *c, uint32_t a) { const uint8_t *r = c->md.ram + (a & 0xFFFF); return (uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3]; }
static uint16_t ram16(struct mcd *c, uint32_t a) { const uint8_t *r = c->md.ram + (a & 0xFFFF); return (uint16_t)(r[0] << 8 | r[1]); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build/tests/mcd_716";
    uint32_t tam = 0; uint8_t *img = contenedor(dir, "prueba_716.cue", &tam);
    CK(img != 0, "el disco de prueba (%s)", dir);
    if (!img) { printf("MAL Mega-CD (716): %d comprobaciones, %d fallos\n", g_ok + g_mal, g_mal); return 1; }
    { const uint8_t *s0 = disco_sector0(img); CK(!memcmp(s0, "SEGADISCSYSTEM", 14), "la cabecera del sector 0, en el contenedor"); }
    static struct mcd c;
    CK(mcd_carga(&c, img, tam, -1) == 0 && !strcmp(c.titulo, "SOMA PRUEBA MEGA-CD 716") && !c.md.pal && c.md.extranjera, "cargar el disco (%s)", c.titulo);
    { uint8_t *otro = malloc(tam); memcpy(otro, img, tam); otro[DISCO_CAB + 16] = 'X'; static struct mcd x; CK(mcd_carga(&x, otro, tam, -1) == -2, "un disco que no es de Mega-CD"); free(otro); }
    mcd_salida(&c, 48000);
    cuadros(&c, 2);
    CK(c.arrancado && c.sub_arrancada && c.fallo == 0 && c.sp_usercall[1] > 0x6000, "la BIOS de SOMA arranca las dos CPU (fallo %06X)", c.fallo);
    CK(c.md.ram[0] == 0x46 && c.prg[0x6000] == 'M', "el IP en $FF0000 y el SP en $6000");
    cuadros(&c, 120);
    CK(c.comstat[0] == 0xC0DE, "la secundaria acaba sus pruebas (%04X)", c.comstat[0]);
    CK(c.comstat[1] == 0x1234, "la RAM de programa por la ventana de $020000 (%04X)", c.comstat[1]);
    CK(c.comstat[2] == 0xA55A && (c.prg[0x40800] << 24 | c.prg[0x40801] << 16 | c.prg[0x40802] << 8 | c.prg[0x40803]) == 0x00022001, "un sector por el CDC (CDCREAD y CDCTRN) y su cabecera");
    CK(ram32(&c, 0xFF8100) == 0x12345678u && ram32(&c, 0xFF8104) == 0x9ABCDEF0u, "otro con DMA a la Word RAM, y la principal lo ve al recuperarla (%08X)", ram32(&c, 0xFF8100));
    CK(c.comstat[3] == 0xBEEF && c.bram_sucia, "la memoria de partidas: escribir y leer (%04X)", c.comstat[3]);
    CK(c.comstat[4] == 0x1111, "el procesador de graficos (%04X)", c.comstat[4]);
    CK(c.ret == 1 && !c.modo, "la Word RAM, de vuelta en la principal");
    uint16_t i2 = c.comstat[7], i3 = c.comstat[6]; cuadros(&c, 30);
    CK((uint16_t)(c.comstat[7] - i2) >= 28 && (uint16_t)(c.comstat[7] - i2) <= 32, "la INT2 de la VBL de la principal, una por cuadro (%u)", (unsigned)(uint16_t)(c.comstat[7] - i2));
    CK(c.comstat[6] != i3, "el temporizador (INT3)");
    CK(ram16(&c, 0xFF8000) == 0xC0DE && ram16(&c, 0xFF800E) == c.comstat[7], "la principal lee COMSTAT");
    { uint32_t p = c.md.pantalla[100 * 320 + 100] & 0xFFFFFF; CK((p >> 8 & 255) > 150 && (p >> 16 & 255) < 80, "el fondo verde (%06X)", p); }
    CK(c.sonando && c.pista == 2, "la pista 2, sonando");
    { mcd_cuadro(&c); int16_t o[4096]; int k = mcd_saca(&c, o, 2048), fuerte = 0;
      for (int i = 0; i < k * 2; i++) if (o[i] > 3000 || o[i] < -3000) fuerte++;
      CK(k > 700 && fuerte > k / 2, "y se oye (%d pares, %d fuertes)", k, fuerte); }
    { c.sonando = 0; c.can[0].dir = 0; int16_t l, r; int alto = 0; for (int i = 0; i < 200; i++) { mcd_pcm_muestra(&c, &l, &r); if (l > 3000) alto++; }
      CK(alto > 50 && !(c.pcm_on & 1), "el PCM: el canal 0 suena (%d, ctrl %02X on %02X env %02X fd %04X)", alto, c.pcm_ctrl, c.pcm_on, c.can[0].env, c.can[0].fd); }
    /* estados */
    uint32_t et = mcd_estado_tam(); uint8_t *e = malloc(et);
    CK(et > (1u << 20) && mcd_estado_guarda(&c, e, et) == et, "guardar (%u bytes: van a trozos)", et);
    uint32_t a = ram32(&c, 0xFF8020); cuadros(&c, 20);
    CK(mcd_estado_carga(&c, e, et) == 0 && ram32(&c, 0xFF8020) == a, "cargar");
    cuadros(&c, 5); CK(ram32(&c, 0xFF8020) == a + 5 && c.comstat[0] == 0xC0DE, "y sigue igual");
    e[0] ^= 1; CK(mcd_estado_carga(&c, e, et) != 0, "un estado roto no se carga"); e[0] ^= 1;
    memcpy(e + 8 + md_estado_tam() + (offsetof(struct mcd, titulo) - offsetof(struct mcd, sub)), "OTRO", 5);
    CK(mcd_estado_carga(&c, e, et) != 0, "ni el de otro disco");
    mcd_reinicia(&c); cuadros(&c, 150);
    CK(c.arrancado && c.comstat[0] == 0xC0DE && c.fallo == 0, "reiniciar");
    c.md.cpu.pc = 0x2A0; cuadros(&c, 1);
    CK(c.fallo == 0x2A0, "una rutina de la BIOS principal que SOMA no tiene: se queda alli (%06X)", c.fallo);
    free(e); free(img);
    printf("%s Mega-CD (716): %d comprobaciones, %d fallos\n", g_mal ? "MAL" : "ok ", g_ok + g_mal, g_mal);
    return g_mal != 0;
}
