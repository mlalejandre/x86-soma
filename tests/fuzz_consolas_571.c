/* fuzz_consolas_571.c: SOMA_571_FUZZ_ARCHIVOS: fuzzer de lo que llega de fuera a las Consolas y a Partituras, con ASan y UBSan:
 *   - ROM de NES, Master System, Super Nintendo y Mega Drive: cabecera y codigo estropeados, se cargan y se juegan 3 cuadros;
 *   - partidas guardadas (estados) estropeadas de las cuatro, que se cargan y se juegan 2 cuadros;
 *   - partituras ABC (lo que escribe un modelo o trae un archivo .abc) estropeadas: se leen y se vuelven a escribir.
 *     fuzz_consolas_571 <nes|sms|snes|md|abc> ITERACIONES [SEMILLA] [ROM de muestra]     (md y abc: muestra incluida)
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
static void alarma(int s) { (void)s; fprintf(stderr, "fuzz_consolas: iteracion %ld: mas de 10 s (bucle sin fin?)\n", iter_actual); _exit(3); }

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

static struct nes NE; static struct sms SM; static struct snes SN; static struct md MD;
static uint8_t estado_bueno[4 << 20]; static uint32_t nestado;
static int16_t sonido[8192];

static int carga(const char *c, uint8_t *rom, uint32_t n)
{
    if (!strcmp(c, "nes")) { memset(&NE, 0, sizeof NE); return nes_carga(&NE, rom, n, -1); }
    if (!strcmp(c, "sms")) { memset(&SM, 0, sizeof SM); return sms_carga(&SM, rom, n, 0, -1); }
    if (!strcmp(c, "snes")) { memset(&SN, 0, sizeof SN); return snes_carga(&SN, rom, n, -1); }
    memset(&MD, 0, sizeof MD); return md_carga(&MD, rom, n, -1);
}
static void cuadros(const char *c, int k)
{
    for (int i = 0; i < k; ++i) {
        if (!strcmp(c, "nes")) { nes_cuadro(&NE); (void)nes_saca(&NE, sonido, 2048); }
        else if (!strcmp(c, "sms")) { sms_cuadro(&SM); (void)sms_saca(&SM, sonido, 2048); }
        else if (!strcmp(c, "snes")) { snes_cuadro(&SN); (void)snes_saca(&SN, sonido, 2048); }
        else md_cuadro(&MD);
    }
}
static uint32_t guarda(const char *c, uint8_t *b, uint32_t cap)
{
    if (!strcmp(c, "nes")) return nes_estado_guarda(&NE, b, cap);
    if (!strcmp(c, "sms")) return sms_estado_guarda(&SM, b, cap);
    if (!strcmp(c, "snes")) return snes_estado_guarda(&SN, b, cap);
    return md_estado_guarda(&MD, b, cap);
}
static int carga_estado(const char *c, const uint8_t *b, uint32_t n)
{
    if (!strcmp(c, "nes")) return nes_estado_carga(&NE, b, n);
    if (!strcmp(c, "sms")) return sms_estado_carga(&SM, b, n);
    if (!strcmp(c, "snes")) return snes_estado_carga(&SN, b, n);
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
    if (argc < 3) { fprintf(stderr, "uso: fuzz_consolas_571 <nes|sms|snes|md|abc> ITERACIONES [SEMILLA] [ROM]\n"); return 2; }
    const char *c = argv[1]; long n = atol(argv[2]);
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
    }
    buf = malloc(nmuestra + 16);
    /* la muestra tal cual: se carga, se juega y se guarda la partida (la semilla de los estados) */
    memcpy(buf, muestra, nmuestra);
    if (carga(c, buf, nmuestra) != 0) { fprintf(stderr, "fuzz_consolas %s: la muestra no se carga\n", c); return 1; }
    cuadros(c, 5);
    nestado = guarda(c, estado_bueno, sizeof estado_bueno);
    if (!nestado) { fprintf(stderr, "fuzz_consolas %s: no se guarda la partida\n", c); return 1; }
    uint32_t cab = !strcmp(c, "nes") ? 16u : !strcmp(c, "md") ? 0x200u : !strcmp(c, "sms") ? nmuestra : nmuestra;   /* sms y snes: la cabecera va al final o en medio */
    static uint8_t est[4 << 20];
    long cargadas = 0, estados = 0;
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
