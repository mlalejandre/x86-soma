/* fuzz_consolas_571.c: SOMA_571_FUZZ_ARCHIVOS: fuzzer de lo que llega de fuera a las Consolas y a Partituras, con ASan y UBSan:
 *   - ROM de NES, Master System, Super Nintendo, Mega Drive, Atari 2600 (SOMA_690) y Neo Geo (SOMA_692, con la BIOS de prueba): cabecera y codigo estropeados, se cargan y se juegan 3 cuadros;
 *   - partidas guardadas (estados) estropeadas de las cuatro, que se cargan y se juegan 2 cuadros;
 *   - partituras ABC (lo que escribe un modelo o trae un archivo .abc) estropeadas: se leen y se vuelven a escribir.
 *     fuzz_consolas_571 <nes|sms|snes|md|a26|ng|abc> ITERACIONES [SEMILLA] [ROM de muestra]     (md y abc: muestra incluida)
 * Un bucle sin fin cuenta como fallo (10 s). */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "nes.h"
#include "sms.h"
#include "snes.h"
#include "a26.h"
#include "sg.h"
#include "coleco.h"
#include "msx.h"
#include "pce.h"
#include "gb.h"
#include "a78.h"
#include "ws.h"
#include "gba.h"
#include "s32x.h"
#include "lynx.h"
#include "mcd.h"                                                    /* SOMA_716_MEGACD */
#include "ngcd.h"                                                   /* SOMA_715_NEOGEO_CD */
#include "ngp.h"                                                    /* SOMA_713_NGP */                                                   /* SOMA_712_LYNX */                                                   /* SOMA_711_32X */
#include "ng.h"
#include "cpc.h"                                                    /* SOMA_917_PARTIDAS_SEGURAS */
#include "c64.h"
#include "md_core.h"
#include "partitura.h"
#include "partitura_abc.h"
#include "md_rom_prueba.h"

void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);   /* la de verdad esta en md_app.c (con toda la interfaz) */
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam)   /* copia de la de md_app.c */
{
    if (n >= 0x105 && ((c[0x100] == 'S' && c[0x101] == 'E' && c[0x102] == 'G' && c[0x103] == 'A') || (c[0x101] == 'S' && c[0x102] == 'E' && c[0x103] == 'G' && c[0x104] == 'A'))) return 1;
    if (n >= 10 && c[8] == 0xAA && c[9] == 0xBB && tam > 512 && (tam - 512) % 16384 == 0) return 1;
    if (n >= 0x105 && c[0x100] == 'E' && c[0x101] == 'S' && c[0x102] == 'A' && c[0x103] == 'G') return 1;
    return 0;
}

static uint64_t rng = 0x9E3779B97F4A7C15ull;
static long iter_actual = -1;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }
static void alarma(int s) { (void)s; fprintf(stderr, "fuzz_consolas: iteracion %ld: mas de 10 s (bucle sin fin?)\n", iter_actual); _exit(3); }   /* (en barrido: desplazamiento * 8 + caso) */

static uint8_t *muestra, *buf; static uint32_t nmuestra;
static void estropea(uint8_t *b, uint32_t n, uint32_t zona_cab)
{
    int veces = 1 + (int)(rnd() % 8);
    for (int k = 0; k < veces; ++k) {
        uint32_t p = (rnd() % 3 == 0 || !zona_cab) ? (uint32_t)(rnd() % n) : (uint32_t)(rnd() % (zona_cab < n ? zona_cab : n));
        switch (rnd() % 4) {
        case 0: b[p] ^= (uint8_t)(1u << (rnd() % 8)); break;
        case 1: b[p] = (uint8_t)rnd(); break;
        case 2: b[p] = rnd() % 2 ? 0xFF : 0x00; break;
        default: if (p + 4 <= n) { uint32_t x = (uint32_t)rnd(); memcpy(b + p, &x, 4); } break;
        }
    }
}

static struct nes NE; static struct sms SM; static struct snes SN; static struct md MD; static struct a26 AT; static struct sg SGE; static struct coleco CVE; static struct msx MXE; static struct pce PCE_E; static struct gb GBE; static struct a78 A7E; static struct ws WSE; static struct gba GBAE; static struct s32x X32; static struct lynx LXE; static struct ngp NPE; static struct ngcd NCD; static struct mcd MCDE; static struct ng NGE; static struct cpc CPE; static struct c64 C6E; static uint8_t *g_bios; static uint32_t g_nbios;   /* SOMA_692: la Neo Geo, con la BIOS de prueba */
static uint8_t estado_bueno[12 << 20]; static uint32_t nestado;
static int16_t sonido[8192];

static int carga(const char *c, uint8_t *rom, uint32_t n)
{
    if (!strcmp(c, "nes")) { memset(&NE, 0, sizeof NE); return nes_carga(&NE, rom, n, -1); }
    if (!strcmp(c, "sms")) { memset(&SM, 0, sizeof SM); return sms_carga(&SM, rom, n, 0, -1); }
    if (!strcmp(c, "snes")) { memset(&SN, 0, sizeof SN); return snes_carga(&SN, rom, n, -1); }
    if (!strcmp(c, "ng")) { memset(&NGE, 0, sizeof NGE); const uint8_t *pz[NGP_N] = { g_bios, 0, 0, 0 }; uint32_t pt[NGP_N] = { g_nbios, 0, 0, 0 }; int r = ng_carga(&NGE, rom, n, pz, pt, (int)(n & 1)); NGE.destino = NGE.pantalla; ng_son_pon_salida(&NGE.son, 48000); return r; }
    if (!strcmp(c, "mcd")) { int r = mcd_carga(&MCDE, rom, n, (int)(n % 3) - 1); mcd_salida(&MCDE, 48000); return r; }   /* SOMA_716 */
    if (!strcmp(c, "ngcd")) { int r = ngcd_carga(&NCD, rom, n, (int)(n % 3)); ngcd_salida(&NCD, 48000); NCD.ng.destino = NCD.ng.pantalla; return r; }   /* SOMA_715 */
    if (!strcmp(c, "ngp")) { memset(&NPE, 0, sizeof NPE); int r = ngp_carga(&NPE, rom, n, "x.ngc"); ngp_pon_salida(&NPE, 48000); return r; }   /* SOMA_713 */
    if (!strcmp(c, "lynx")) { memset(&LXE, 0, sizeof LXE); int r = lynx_carga(&LXE, rom, n, "x.lnx"); lynx_pon_salida(&LXE, 48000); return r; }   /* SOMA_712 */
    if (!strcmp(c, "32x")) { memset(&X32, 0, sizeof X32); int r = s32x_carga(&X32, rom, n, -1); s32x_pon_salida(&X32, 48000); return r; }   /* SOMA_711 */
    if (!strcmp(c, "gba")) { memset(&GBAE, 0, sizeof GBAE); gba_pon_salida(&GBAE, 48000); int r = gba_carga(&GBAE, rom, n, 0, 0, "x.gba"); GBAE.destino = GBAE.pantalla; return r; }   /* SOMA_710 */
    if (!strcmp(c, "ws")) { memset(&WSE, 0, sizeof WSE); ws_pon_salida(&WSE, 48000); return ws_carga(&WSE, rom, n, (int)(n & 1), "x.ws"); }   /* SOMA_709 */
    if (!strcmp(c, "a78")) { memset(&A7E, 0, sizeof A7E); a78_pon_salida(&A7E, 48000); int r = a78_carga(&A7E, rom, n, (int)(n & 2), "x.a78"); A7E.destino = A7E.pantalla; return r; }   /* SOMA_708 */
    if (!strcmp(c, "gb")) { memset(&GBE, 0, sizeof GBE); gb_pon_salida(&GBE, 48000); int r = gb_carga(&GBE, rom, n, (int)(n & 1), "x.gb"); GBE.destino = GBE.pantalla; return r; }   /* SOMA_707 */
    if (!strcmp(c, "pce")) { memset(&PCE_E, 0, sizeof PCE_E); pce_pon_salida(&PCE_E, 48000); int r = pce_carga(&PCE_E, rom, n, (int)(n & 1), "x.pce"); PCE_E.destino = PCE_E.pantalla; return r; }   /* SOMA_706 */
    if (!strcmp(c, "msx")) { memset(&MXE, 0, sizeof MXE); msx_pon_salida(&MXE, 48000); int r = msx_carga(&MXE, rom, n, g_bios, g_nbios, 0, 0, (int)(n & 2), "x.rom"); MXE.destino = MXE.pantalla; return r; }   /* SOMA_705 */
    if (!strcmp(c, "cv")) { memset(&CVE, 0, sizeof CVE); cv_pon_salida(&CVE, 48000); int r = cv_carga(&CVE, rom, n, g_bios, g_nbios, (int)(n & 2), "x.col"); CVE.destino = CVE.pantalla; return r; }   /* SOMA_704 */
    if (!strcmp(c, "sg")) { memset(&SGE, 0, sizeof SGE); sg_pon_salida(&SGE, 48000); int r = sg_carga(&SGE, rom, n, (int)(n & 2), "x.sg"); SGE.destino = SGE.pantalla; return r; }   /* SOMA_703 */
    if (!strcmp(c, "a26")) { memset(&AT, 0, sizeof AT); a26_pon_salida(&AT, 48000); int r = a26_carga(&AT, rom, n, -1, "x.a26"); AT.destino = AT.pantalla; return r; }
    if (!strcmp(c, "cpc")) { memset(&CPE, 0, sizeof CPE); cpc_pon_salida(&CPE, 48000); int r = cpc_carga(&CPE, rom, n, g_bios, g_nbios, 0, 0, "x.sna"); CPE.destino = CPE.pantalla; return r; }   /* SOMA_917 */
    if (!strcmp(c, "c64")) { memset(&C6E, 0, sizeof C6E); int r = c64_carga(&C6E, rom, n, g_bios, 0, 0, "x.prg"); c64_pon_salida(&C6E, 48000); C6E.destino = C6E.pantalla; return r; }   /* SOMA_917 */
    memset(&MD, 0, sizeof MD); return md_carga(&MD, rom, n, -1);
}
static void cuadros(const char *c, int k)
{
    for (int i = 0; i < k; ++i) {
        if (!strcmp(c, "nes")) { nes_cuadro(&NE); (void)nes_saca(&NE, sonido, 2048); }
        else if (!strcmp(c, "sms")) { sms_cuadro(&SM); (void)sms_saca(&SM, sonido, 2048); }
        else if (!strcmp(c, "snes")) { snes_cuadro(&SN); (void)snes_saca(&SN, sonido, 2048); }
        else if (!strcmp(c, "ng")) { NGE.mandos[0] = (uint16_t)(i * 37); NGE.mandos[1] = (uint16_t)(i * 11); ng_cuadro(&NGE); (void)ng_son_saca(&NGE.son, sonido, 2048); }
        else if (!strcmp(c, "mcd")) { MCDE.md.pad[0].botones = (uint16_t)(i * 37); mcd_cuadro(&MCDE); (void)mcd_saca(&MCDE, sonido, 2048); }
        else if (!strcmp(c, "ngcd")) { NCD.ng.mandos[0] = (uint16_t)(i * 37); NCD.ng.mandos[1] = (uint16_t)(i * 11); ngcd_cuadro(&NCD); (void)ngcd_saca(&NCD, sonido, 2048); }
        else if (!strcmp(c, "ngp")) { NPE.mandos = (uint8_t)(i * 37); ngp_cuadro(&NPE); (void)ngp_saca(&NPE, sonido, 2048); }
        else if (!strcmp(c, "lynx")) { LXE.botones = (uint16_t)(i * 37); lynx_cuadro(&LXE); (void)lynx_saca(&LXE, sonido, 2048); }
        else if (!strcmp(c, "32x")) { X32.md.pad[0].botones = (uint16_t)(i * 37); s32x_cuadro(&X32); (void)s32x_saca(&X32, sonido, 2048); }
        else if (!strcmp(c, "gba")) { GBAE.teclas = (uint16_t)(i * 37); gba_cuadro(&GBAE); (void)gba_saca(&GBAE, sonido, 2048); }
        else if (!strcmp(c, "ws")) { WSE.botones = (uint16_t)(i * 37); ws_cuadro(&WSE); (void)ws_saca(&WSE, sonido, 2048); }
        else if (!strcmp(c, "a78")) { A7E.botones[0] = (uint8_t)(i * 13); A7E.consola = (uint8_t)(i & 7); a78_cuadro(&A7E); (void)a78_saca(&A7E, sonido, 2048); }
        else if (!strcmp(c, "gb")) { GBE.botones = (uint8_t)(i * 13); gb_cuadro(&GBE); (void)gb_saca(&GBE, sonido, 2048); }
        else if (!strcmp(c, "pce")) { PCE_E.botones[0] = (uint8_t)(i * 13); PCE_E.botones[1] = (uint8_t)(i * 7); pce_cuadro(&PCE_E); (void)pce_saca(&PCE_E, sonido, 2048); }
        else if (!strcmp(c, "msx")) { uint8_t k[32]; for (int j = 0; j < 32; j++) k[j] = (uint8_t)(i * 31 + j * 7); MXE.joy[0] = (uint8_t)(i * 13); msx_teclas_pc(&MXE, k); msx_cuadro(&MXE); (void)msx_saca(&MXE, sonido, 2048); }
        else if (!strcmp(c, "cv")) { CVE.botones[0] = (uint8_t)(i * 13); CVE.tecla[0] = (uint8_t)(i & 15); cv_cuadro(&CVE); (void)cv_saca(&CVE, sonido, 2048); }
        else if (!strcmp(c, "sg")) { SGE.botones[0] = (uint8_t)(i * 13); SGE.botones[1] = (uint8_t)(i * 5); sg_cuadro(&SGE); (void)sg_saca(&SGE, sonido, 2048); }
        else if (!strcmp(c, "a26")) { AT.joy[0] = (uint8_t)(i * 7); AT.consola = (uint8_t)(i & 3); a26_cuadro(&AT); (void)a26_saca(&AT, sonido, 2048); }
        else if (!strcmp(c, "cpc")) { cpc_cuadro(&CPE); (void)cpc_saca(&CPE, sonido, 2048); }   /* SOMA_917 */
        else if (!strcmp(c, "c64")) { c64_cuadro(&C6E); (void)c64_saca(&C6E, sonido, 2048); }
        else md_cuadro(&MD);
    }
}
static uint32_t guarda(const char *c, uint8_t *b, uint32_t cap)
{
    if (!strcmp(c, "cpc")) return cpc_estado_guarda(&CPE, b, cap);       /* SOMA_917 */
    if (!strcmp(c, "c64")) return c64_estado_guarda(&C6E, b, cap);
    if (!strcmp(c, "nes")) return nes_estado_guarda(&NE, b, cap);
    if (!strcmp(c, "sms")) return sms_estado_guarda(&SM, b, cap);
    if (!strcmp(c, "snes")) return snes_estado_guarda(&SN, b, cap);
    if (!strcmp(c, "mcd")) return mcd_estado_guarda(&MCDE, b, cap);
    if (!strcmp(c, "ngcd")) return ngcd_estado_guarda(&NCD, b, cap);
    if (!strcmp(c, "ngp")) return ngp_estado_guarda(&NPE, b, cap);
    if (!strcmp(c, "lynx")) return lynx_estado_guarda(&LXE, b, cap);
    if (!strcmp(c, "32x")) return s32x_estado_guarda(&X32, b, cap);
    if (!strcmp(c, "gba")) return gba_estado_guarda(&GBAE, b, cap);
    if (!strcmp(c, "ws")) return ws_estado_guarda(&WSE, b, cap);
    if (!strcmp(c, "a78")) return a78_estado_guarda(&A7E, b, cap);
    if (!strcmp(c, "gb")) return gb_estado_guarda(&GBE, b, cap);
    if (!strcmp(c, "pce")) return pce_estado_guarda(&PCE_E, b, cap);
    if (!strcmp(c, "msx")) return msx_estado_guarda(&MXE, b, cap);
    if (!strcmp(c, "cv")) return cv_estado_guarda(&CVE, b, cap);
    if (!strcmp(c, "sg")) return sg_estado_guarda(&SGE, b, cap);
    if (!strcmp(c, "a26")) return a26_estado_guarda(&AT, b, cap);
    if (!strcmp(c, "ng")) return ng_estado_guarda(&NGE, b, cap);
    return md_estado_guarda(&MD, b, cap);
}
static int carga_estado(const char *c, const uint8_t *b, uint32_t n)
{
    if (!strcmp(c, "cpc")) return cpc_estado_carga(&CPE, b, n);         /* SOMA_917 */
    if (!strcmp(c, "c64")) return c64_estado_carga(&C6E, b, n);
    if (!strcmp(c, "nes")) return nes_estado_carga(&NE, b, n);
    if (!strcmp(c, "sms")) return sms_estado_carga(&SM, b, n);
    if (!strcmp(c, "snes")) return snes_estado_carga(&SN, b, n);
    if (!strcmp(c, "mcd")) return mcd_estado_carga(&MCDE, b, n);
    if (!strcmp(c, "ngcd")) return ngcd_estado_carga(&NCD, b, n);
    if (!strcmp(c, "ngp")) return ngp_estado_carga(&NPE, b, n);
    if (!strcmp(c, "lynx")) return lynx_estado_carga(&LXE, b, n);
    if (!strcmp(c, "32x")) return s32x_estado_carga(&X32, b, n);
    if (!strcmp(c, "gba")) return gba_estado_carga(&GBAE, b, n);
    if (!strcmp(c, "ws")) return ws_estado_carga(&WSE, b, n);
    if (!strcmp(c, "a78")) return a78_estado_carga(&A7E, b, n);
    if (!strcmp(c, "gb")) return gb_estado_carga(&GBE, b, n);
    if (!strcmp(c, "pce")) return pce_estado_carga(&PCE_E, b, n);
    if (!strcmp(c, "msx")) return msx_estado_carga(&MXE, b, n);
    if (!strcmp(c, "cv")) return cv_estado_carga(&CVE, b, n);
    if (!strcmp(c, "sg")) return sg_estado_carga(&SGE, b, n);
    if (!strcmp(c, "a26")) return a26_estado_carga(&AT, b, n);
    if (!strcmp(c, "ng")) return ng_estado_carga(&NGE, b, n);
    return md_estado_carga(&MD, b, n);
}

static const char *ABC[] = {
    "X:1\nT:Escala\nM:4/4\nL:1/8\nQ:1/4=120\nK:C\nCDEF GABc|c2B2 A2G2|FEDC z4|]\n",
    "X:2\nT:Vals\nC:SOMA\nM:3/4\nL:1/4\nK:Gmaj\n|:G2 B|d2 B|c A F|G3:|\nw:la la la\n[1 D2 E|[2 F2 G||\n",
    "X:3\nT:Dos voces\nM:6/8\nL:1/8\nK:Dm\nV:1\nA2d f2a|(3gfe d2^c|\nV:2 clef=bass\nD,2F, A,2D|_B,,2 =B,, A,,3|\n%%comentario\n\"Dm\"d3 \"A7\"^c3|\n",
    "X:4\nT:Acordes y ligaduras\nM:C|\nL:1/16\nK:Ebmin\n[CEG]4 [c_e_g]4- [c_e_g]8|(abc') a/2b/2c'/2|{g}a>b a<b|!fermata!c'8|\n",
};

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "uso: fuzz_consolas_571 <nes|sms|snes|md|a26|ng|abc> ITERACIONES [SEMILLA] [ROM]\n"); return 2; }
    const char *c = argv[1]; long n = atol(argv[2]);
    /* SOMA_917_PARTIDAS_SEGURAS: «barrido[:PASO[:DESDE[:HASTA]]]» en vez de ITERACIONES: en cada PASO bytes de la partida (4 por defecto)
     * se escriben valores extremos (0, -1, 0x80000000, 0x7FFFFFFF, 0x00010000, y el byte 0xFF), se carga con la ROM buena y se
     * juegan 2 cuadros. Encuentra el campo que la carga se cree sin mirar (un indice, un tamano, un puntero). */
    long b_paso = 0, b_desde = 8, b_hasta = -1;
    if (!strncmp(argv[2], "barrido", 7)) { const char *q = argv[2] + 7; b_paso = 4; if (*q == ':') { b_paso = strtol(q + 1, (char **)&q, 0); if (*q == ':') { b_desde = strtol(q + 1, (char **)&q, 0); if (*q == ':') b_hasta = strtol(q + 1, 0, 0); } } if (b_paso < 1) b_paso = 1; n = 0; }
    if (argc > 3) rng ^= (uint64_t)strtoull(argv[3], 0, 0) * 0x2545F4914F6CDD1Dull;
    signal(SIGALRM, alarma);
    if (!strcmp(c, "abc")) {
        static struct pt_part P; static char sal[1 << 18], m[8192];
        for (long i = 0; i < n; ++i) {
            iter_actual = i;
            const char *s = ABC[rnd() % (sizeof ABC / sizeof ABC[0])]; uint32_t ln = (uint32_t)strlen(s);
            memcpy(m, s, ln);
            if (rnd() % 4 == 0) { uint32_t extra = (uint32_t)(rnd() % 2000); for (uint32_t k = 0; k < extra && ln < sizeof m; ++k) { static const char al[] = "ABCDEFGabcdefgz|:[]()^_=,'/2345>-<{}!\"%\nKMLQTVX "; m[ln++] = al[rnd() % (sizeof al - 1)]; } }
            estropea((uint8_t *)m, ln, 0);
            alarm(10);
            memset(&P, 0, sizeof P); struct pt_abc_info inf; memset(&inf, 0, sizeof inf);
            if (pt_de_abc(&P, m, ln, &inf) >= 0) (void)pt_a_abc(&P, sal, sizeof sal);
            pt_libera(&P);
            alarm(0);
        }
        printf("fuzz_consolas_571 abc: %ld iteraciones limpias\n", n);
        return 0;
    }
    if (!strcmp(c, "md")) { nmuestra = sizeof ROM_VDP; muestra = malloc(nmuestra); memcpy(muestra, ROM_VDP, nmuestra); }
    else {
        if (argc < 5) { fprintf(stderr, "falta la ROM de muestra\n"); return 2; }
        FILE *f = fopen(argv[4], "rb"); if (!f) { perror(argv[4]); return 2; }
        fseek(f, 0, SEEK_END); nmuestra = (uint32_t)ftell(f); fseek(f, 0, SEEK_SET);
        muestra = malloc(nmuestra); if (fread(muestra, 1, nmuestra, f) != nmuestra) return 2; fclose(f);
        if (argc > 5) { FILE *g = fopen(argv[5], "rb"); if (!g) { perror(argv[5]); return 2; } g_bios = malloc(0x20000); g_nbios = (uint32_t)fread(g_bios, 1, 0x20000, g); fclose(g); }   /* SOMA_692: la BIOS */
    }
    buf = malloc(nmuestra + 16);
    /* la muestra tal cual: se carga, se juega y se guarda la partida (la semilla de los estados) */
    memcpy(buf, muestra, nmuestra);
    if (carga(c, buf, nmuestra) != 0) { fprintf(stderr, "fuzz_consolas %s: la muestra no se carga\n", c); return 1; }
    cuadros(c, 5);
    nestado = guarda(c, estado_bueno, sizeof estado_bueno);
    if (!nestado) { fprintf(stderr, "fuzz_consolas %s: no se guarda la partida\n", c); return 1; }
    uint32_t cab = !strcmp(c, "nes") ? 16u : !strcmp(c, "md") ? 0x200u : !strcmp(c, "sms") ? nmuestra : nmuestra;   /* sms y snes: la cabecera va al final o en medio */
    static uint8_t est[12 << 20];
    long cargadas = 0, estados = 0;
    if (b_paso) {                                                         /* SOMA_917_PARTIDAS_SEGURAS */
        static const uint32_t V[5] = { 0u, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 0x00010000u };
        long hasta = b_hasta < 0 || b_hasta > (long)nestado ? (long)nestado : b_hasta, casos = 0;
        for (long off = b_desde; off + 4 <= hasta; off += b_paso) {
            for (int v = 0; v < 6; v++) {
                iter_actual = off * 8 + v;
                memcpy(buf, muestra, nmuestra);
                if (carga(c, buf, nmuestra) != 0) { fprintf(stderr, "fuzz_consolas %s: la muestra no se carga\n", c); return 1; }
                memcpy(est, estado_bueno, nestado);
                if (v < 5) memcpy(est + off, &V[v], 4); else est[off] = 0xFF;
                alarm(10);
                if (carga_estado(c, est, nestado) == 0) { estados++; cuadros(c, 2); }
                alarm(0); casos++;
            }
        }
        printf("fuzz_consolas_571 %s barrido: %ld casos limpios en %ld bytes de partida (%ld partidas tocadas que se cargan)\n", c, casos, hasta - b_desde, estados);
        return 0;
    }
    for (long i = 0; i < n; ++i) {
        iter_actual = i;
        alarm(10);
        if (rnd() % 3) {                                   /* una ROM estropeada */
            memcpy(buf, muestra, nmuestra);
            uint32_t tam = rnd() % 8 ? nmuestra : (uint32_t)(rnd() % nmuestra);
            estropea(buf, tam ? tam : 1, cab);
            if (carga(c, buf, tam ? tam : 1) == 0) { cargadas++; cuadros(c, 3); }
        } else {                                           /* una partida estropeada, con la ROM buena */
            memcpy(buf, muestra, nmuestra);
            if (carga(c, buf, nmuestra) == 0) {
                memcpy(est, estado_bueno, nestado);
                uint32_t tam = rnd() % 8 ? nestado : (uint32_t)(rnd() % nestado);
                estropea(est, tam ? tam : 1, 64);
                if (carga_estado(c, est, tam) == 0) { estados++; cuadros(c, 2); }
            }
        }
        alarm(0);
    }
    printf("fuzz_consolas_571 %s: %ld iteraciones limpias (%ld ROM estropeadas que se cargan, %ld partidas estropeadas que se cargan)\n", c, n, cargadas, estados);
    return 0;
}
