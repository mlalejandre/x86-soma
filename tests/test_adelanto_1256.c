/* SOMA_1256_ADELANTO: los sectores pedidos por adelantado (src/apps/maq_adelanto.h) y el bufer que comparten el disco, el CD, S: y los informes, con el motor de verdad y una
 * ventana de mentira: lo que llega es siempre lo que hay en la imagen, y con muchos menos viajes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_motor.h"
#define N 4096u
static int fallos; static uint8_t D[N * 512], C[N * 512], buf[PC_BUF_MAX], son[PC_SON_MAX * 4], b[65536], w[65536]; static struct pc_ctl ctl; static uint32_t viajes, malo = ~0u;
#define OK(x) do { if (!(x)) { printf("test_adelanto_1256: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 8) exit(1); } } while (0)
static uint32_t azar(void) { static uint32_t s = 12345; s = s * 1103515245u + 12345u; return s >> 8; }
static void ventana(void)
{
    uint32_t l = ctl.d_lba, n = ctl.d_n; viajes++; int r = -1; if (ctl.d_unidad == 2 && n && n <= PC_BUF_MAX / 512 && l < N && n <= N - l && !(malo >= l && malo < l + n)) { r = 0; if (ctl.d_escribe) memcpy(D + l * 512, buf, n * 512); else memcpy(buf, D + l * 512, n * 512); }
    ctl.d_res = r; ctl.d_listo = 1;
}
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; memset(buf, 0xEE, sizeof buf); memset(d, 0x11, 2352); o->res = 2352; return 0; }
/* el que molesta: despues de pedir, o con la respuesta ya puesta, algo usa el bufer */
static int molesta; static void lio(struct pc_motor *o) { uint32_t q = (azar() >> 7) % 5; if (!molesta || q > 2) return; if (q == 0) { struct pcr_op p; static uint8_t d[4096]; (void)o->cd.pide(o->cd.ctx, &p, d); } else { ctl.a[0] = q == 1; pcmo_orden(o, PC_C_TEXTO); } }
static int pide(struct pc_motor *o, uint32_t lba, uint32_t n, uint8_t *p, int esc) { int r, v = 0; while ((r = o->m.sectores(o->m.ctx, 2, lba, n, p, esc)) == 1) { lio(o); ventana(); lio(o); if (++v > 500) { OK(!"no acaba"); return -1; } } return r; }
int main(void)
{
    struct pc_motor *o = calloc(1, sizeof *o); uint8_t *img = calloc(1, PC_IMG_MAX), *ram = calloc(1, pcmo_ram(1)); struct pc_req *q = calloc(1, sizeof *q); q->perfil = 1; q->d[2].total = N; for (uint32_t i = 0; i < sizeof D; i++) D[i] = (uint8_t)azar(); memcpy(C, D, sizeof D);
    OK(!pcmo_enciende(o, &ctl, img, buf, son, ram, pcmo_ram(1), q, archivo));
    for (uint32_t l = 0; l < 2048; l++) { OK(!pide(o, l, 1, b, 0) && !memcmp(b, D + l * 512, 512)); }
    OK(viajes <= 2048 / 64 + 2); uint32_t seguidos = viajes; { uint32_t v = viajes; for (uint32_t i = 0; i < 300; i++) { uint32_t l = azar() % N; OK(!pide(o, l, 1, b, 0) && !memcmp(b, D + l * 512, 512)); } OK(viajes - v <= 300 && ctl.d_n == 1); }      /* salteados: ni uno de mas */
    for (int v = 0; v < 60000; v++) {      /* de todo, y con quien pisa el bufer a la mitad del tiempo */
        static uint32_t s; molesta = v & 1024; uint32_t n = 1 + azar() % (azar() % 4 ? 8 : 128), l = azar() % 3 ? s : azar() % N; if (l + n > N) l = 0;
        if (azar() % 5) { OK(!pide(o, l, n, b, 0)); if (memcmp(b, C + l * 512, n * 512)) { OK(!"lo leido no es lo que hay"); } } else { for (uint32_t i = 0; i < n * 512; i++) w[i] = (uint8_t)azar(); memcpy(C + l * 512, w, n * 512); OK(!pide(o, l, n, w, 1)); if (memcmp(D, C, l * 512 + n * 512)) { OK(!"lo escrito no es lo que se mando"); } }
        s = l + n; }
    OK(!memcmp(C, D, sizeof D)); molesta = 0;
    malo = 100; for (uint32_t l = 60; l < 140; l++) { int r = pide(o, l, 1, b, 0); OK(l == malo ? r == -1 : !r && !memcmp(b, D + l * 512, 512)); } malo = ~0u;      /* un sector malo no estropea los de al lado */
    for (uint32_t l = 10; l < 14; l++) { OK(!pide(o, l, 1, b, 0)); }
    memset(D, 0x77, sizeof D); ctl.a[0] = 2; ctl.a[1] = N; ctl.a[2] = 0; memset(buf, 0, 512); pcmo_orden(o, PC_C_DISCO); OK(!pide(o, 14, 1, b, 0) && b[0] == 0x77);      /* otro disco: se olvida lo que habia */
    free(o); free(img); free(ram); free(q); if (fallos) return 1;
    printf("test_adelanto_1256: OK (2048 sectores seguidos, en %u viajes)\n", seguidos); return 0;
}
