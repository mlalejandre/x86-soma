/* SOMA_451_PARTITURAS: el modelo de la partitura (src/apps/partitura.c) en el anfitrion.
 *   - escribir notas, acordes, silencios, puntillos y tresillos; lo que no cabe sigue ligado en el compas siguiente
 *   - los compases siempre llenos (miles de operaciones al azar), el silencio de compas entero
 *   - alteraciones que se dibujan (armadura, accidentales del compas, ligaduras)
 *   - transportar, cambiar el compas (rehace las barras sin cambiar lo que suena), armadura y tempo
 *   - lo que suena: tiempos, ligaduras, repeticiones, dinamica, staccato
 *   - guardar y cargar; MIDI y MusicXML de ida y vuelta (lo que suena es lo mismo); grabar en tiempo real; extraer una parte
 *   - archivos estropeados (al azar): nunca se sale de la memoria (con AddressSanitizer)
 *     cc ... tests/test_partitura_451.c src/apps/partitura.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "partitura.h"

void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t S = 0x2545F4914F6CDD1Dull;
static uint32_t rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (uint32_t)(S >> 11); }

static int llenos(const struct pt_part *P)
{
    for (uint32_t i = 0; i < P->nc; i++) for (int s = 0; s < P->np; s++) {
        uint32_t t = 0; for (int k = 0; k < P->c[i].ne[s]; k++) { t += P->c[i].f[s][k].dur; if (!P->c[i].f[s][k].dur) return 0; }
        if (!P->c[i].ne[s] || t != pt_compas_ticks(&P->c[i])) return 0;
    }
    return 1;
}
static struct pt_fig nota(int fig, int puntos, int midi, int arm)
{
    struct pt_fig f; memset(&f, 0, sizeof f);
    f.fig = (uint8_t)fig; f.puntos = (uint8_t)puntos; f.dur = (uint16_t)pt_dur(fig, puntos, 0);
    if (midi >= 0) { f.nn = 1; pt_respell(&f.n[0], midi, arm); }
    return f;
}
static int pon(struct pt_part *P, int *m, uint32_t *t, int s, struct pt_fig f) { return pt_pon(P, *m, s, *t, &f, m, t); }
/* lo que suena, como texto, para comparar */
static void suena(const struct pt_part *P, char *o, int cap)
{
    static struct pt_evento ev[20000];
    int n = pt_eventos(P, 0, ev, 20000, 0), k = 0; o[0] = 0;
    for (int i = 0; i < n && k < cap - 40; i++) if (ev[i].tipo != 2) k += snprintf(o + k, (size_t)(cap - k), "%u:%c%u/%u ", ev[i].t_ms, ev[i].tipo ? '+' : '-', ev[i].nota, ev[i].canal);
}

static void t_escribir(void)
{
    struct pt_part P; uint8_t pr[1] = { 0 };
    CK(pt_nueva(&P, "Prueba", 1, pr, 4, 4, 0, 120, 4) == 0 && P.nc == 4 && llenos(&P), "partitura nueva: 4 compases de 4/4 llenos");
    CK(P.c[0].ne[0] == 1 && P.c[0].f[0][0].compas_entero && !P.c[0].f[0][0].nn, "cada compas, un silencio de compas entero");
    int m = 0; uint32_t t = 0;
    for (int k = 0; k < 4; k++) pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 60 + 2 * k, 0));
    CK(m == 1 && t == 0 && P.c[0].ne[0] == 4 && llenos(&P), "cuatro negras: el compas se llena y el cursor pasa al siguiente");
    CK(P.c[0].f[0][2].n[0].paso == 2 && P.c[0].f[0][2].n[0].oct == 4, "do re mi fa: la tercera es mi4");
    /* una blanca en el tiempo 2,5: recorta la segunda negra (a corchea) y se come la tercera; lo que queda de la cuarta, silencio */
    struct pt_fig b = nota(PT_FIG_BLANCA, 0, 67, 0); m = 0; t = 720;
    CK(pt_pon(&P, m, 0, t, &b, &m, &t) == 0 && llenos(&P), "una blanca a mitad de tiempo");
    CK(P.c[0].ne[0] == 4 && P.c[0].f[0][1].fig == PT_FIG_CORCHEA && P.c[0].f[0][1].nn == 1 && P.c[0].f[0][2].n[0].paso == 4 && P.c[0].f[0][3].nn == 0 && P.c[0].f[0][3].fig == PT_FIG_CORCHEA,
       "negra, corchea (la segunda recortada), blanca (sol) y silencio de corchea (lo que quedaba de la cuarta) (%d)", P.c[0].ne[0]);
    /* una redonda en el tiempo 3 del compas 2: blanca + blanca ligada en el 3 */
    struct pt_fig r = nota(PT_FIG_REDONDA, 0, 72, 0); m = 1; t = 960;
    CK(pt_pon(&P, m, 0, t, &r, &m, &t) == 0 && llenos(&P) && m == 2 && t == 960, "una redonda que no cabe sigue en el compas siguiente");
    CK(P.c[1].f[0][P.c[1].ne[0] - 1].fig == PT_FIG_BLANCA && P.c[1].f[0][P.c[1].ne[0] - 1].n[0].liga == 1 && P.c[2].f[0][0].fig == PT_FIG_BLANCA && P.c[2].f[0][0].n[0].liga == 0,
       "blanca ligada a blanca");
    /* acorde */
    int i = pt_busca(&P, 0, 0, 0); struct pt_nota mi; pt_respell(&mi, 64, 0); struct pt_nota sol; pt_respell(&sol, 67, 0);
    CK(pt_acorde_anade(&P, 0, 0, i, mi) == 0 && pt_acorde_anade(&P, 0, 0, i, sol) == 0 && P.c[0].f[0][i].nn == 3 && pt_midi(&P.c[0].f[0][i].n[0]) == 60 && pt_midi(&P.c[0].f[0][i].n[2]) == 67, "acorde do-mi-sol, de grave a agudo");
    CK(pt_acorde_anade(&P, 0, 0, i, mi) == 0 && P.c[0].f[0][i].nn == 3, "la misma nota dos veces: una");
    CK(pt_altura(&P, 0, 0, i, 2) == 0 && pt_midi(&P.c[0].f[0][i].n[0]) == 62 && pt_midi(&P.c[0].f[0][i].n[1]) == 66, "subir el acorde un tono (re-fa#-la)");
    CK(P.c[0].f[0][i].n[1].paso == 3 && P.c[0].f[0][i].n[1].alt == 1, "fa# (no solb) en do mayor");
    /* borrar: silencios, y el compas vacio vuelve a ser un silencio de compas */
    for (int k = P.c[2].ne[0] - 1; k >= 0; k--) pt_silencio(&P, 2, 0, k);
    CK(P.c[2].ne[0] == 1 && P.c[2].f[0][0].compas_entero && llenos(&P), "borrar todo un compas: silencio de compas entero");
    /* puntillo y tresillo */
    m = 3; t = 0; pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 1, 65, 0)); pon(&P, &m, &t, 0, nota(PT_FIG_CORCHEA, 0, 64, 0));
    struct pt_fig tr = nota(PT_FIG_CORCHEA, 0, 62, 0); tr.tres = 1; tr.dur = (uint16_t)pt_dur(PT_FIG_CORCHEA, 0, 1);
    for (int k = 0; k < 3; k++) CK(pt_pon(&P, m, 0, t, &tr, &m, &t) == 0, "tresillo %d", k);
    CK(llenos(&P) && m == 3 && t == 1440 && P.c[3].f[0][2].tres && P.c[3].f[0][2].dur == 160, "negra con puntillo, corchea y tresillo de corcheas (%u)", t);
    struct pt_fig tr2 = tr; m = 3; t = 1800;
    CK(pt_pon(&P, m, 0, t, &tr2, 0, 0) != 0, "un tresillo que no cabe en el compas: no");
    pt_libera(&P);
}

static void t_alteraciones(void)
{
    struct pt_part P; uint8_t pr[1] = { 0 };
    pt_nueva(&P, "", 1, pr, 4, 4, 1, 100, 2);                           /* sol mayor */
    int m = 0; uint32_t t = 0;
    pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 66, 1));                    /* fa# (de la armadura) */
    pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 65, 1));                    /* fa natural */
    pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 66, 1));                    /* fa# otra vez */
    pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 65, 1));                    /* fa natural (el becuadro sigue valiendo) */
    CK(pt_alt_visible(&P, 0, 0, 0, 0) == 99, "fa# con la armadura de sol: sin alteracion");
    CK(pt_alt_visible(&P, 0, 0, 1, 0) == 0, "fa natural: becuadro");
    CK(pt_alt_visible(&P, 0, 0, 2, 0) == 1, "fa# despues del becuadro: sostenido");
    CK(pt_alt_visible(&P, 0, 0, 3, 0) == 0, "fa natural otra vez: becuadro");
    struct pt_fig l = nota(PT_FIG_BLANCA, 0, 61, 1); l.n[0].liga = 1; m = 0; t = 960;
    pt_pon(&P, m, 0, t, &l, 0, 0);
    struct pt_fig l2 = nota(PT_FIG_BLANCA, 0, 61, 1); m = 1; t = 0; pt_pon(&P, m, 0, t, &l2, 0, 0);
    CK(pt_alt_visible(&P, 0, 0, 2, 0) == 1 && pt_alt_visible(&P, 1, 0, 0, 0) == 99, "do# ligado de un compas al otro: el segundo sin sostenido");
    pt_libera(&P);
}

static void t_transportar(void)
{
    struct pt_part P, Q; uint8_t pr[2] = { 0, 40 };
    pt_nueva(&P, "", 2, pr, 3, 4, 0, 90, 3);
    int m = 0; uint32_t t = 0;
    const int mel[] = { 60, 62, 64, 65, 67, 69, 71, 72, 70 };
    for (int k = 0; k < 9; k++) pon(&P, &m, &t, 1, nota(PT_FIG_NEGRA, 0, mel[k], 0));
    pt_copia(&Q, &P);
    CK(pt_transporta(&P, 2) == 0 && P.c[0].arm == 2 && pt_midi(&P.c[0].f[1][0].n[0]) == 62 && P.c[2].f[1][2].n[0].paso == 0 && P.c[2].f[1][2].n[0].alt == 0,
       "un tono arriba: re mayor, y el sib pasa a do");
    CK(P.c[0].f[1][2].n[0].paso == 3 && P.c[0].f[1][2].n[0].alt == 1, "el mi pasa a fa#");
    pt_transporta(&P, -2);
    char a[4000], b[4000]; suena(&P, a, sizeof a); suena(&Q, b, sizeof b);
    CK(!strcmp(a, b) && P.c[0].arm == 0, "y de vuelta, igual que antes");
    CK(pt_transporta(&P, -3) == 0 && P.c[0].arm == 3, "tres semitonos abajo: de do a la mayor (tres sostenidos: %d)", P.c[0].arm);
    pt_libera(&P); pt_libera(&Q);
}

static void t_compas(void)
{
    struct pt_part P; uint8_t pr[1] = { 0 };
    pt_nueva(&P, "", 1, pr, 4, 4, 0, 120, 4);
    int m = 0; uint32_t t = 0;
    for (int k = 0; k < 12; k++) pon(&P, &m, &t, 0, nota(k % 3 ? PT_FIG_NEGRA : PT_FIG_CORCHEA, k % 4 == 1, 60 + k, 0));
    char a[8000], b[8000]; suena(&P, a, sizeof a);
    CK(pt_pon_compas(&P, 0, 3, 4) == 0 && llenos(&P), "de 4/4 a 3/4");
    suena(&P, b, sizeof b);
    CK(!strcmp(a, b), "suena exactamente igual (las notas que cruzan la barra, ligadas)\n  %s\n  %s", a, b);
    CK(P.c[0].num == 3 && P.c[1].num == 3 && (P.c[0].marca & 1), "todos en 3/4");
    CK(pt_pon_compas(&P, 1, 6, 8) == 0 && llenos(&P), "desde el segundo, 6/8");
    suena(&P, b, sizeof b);
    CK(!strcmp(a, b), "sigue sonando igual");
    CK(pt_pon_armadura(&P, 2, -2) == 0 && P.c[2].arm == -2 && P.c[1].arm == 0 && P.c[(int)P.nc - 1].arm == -2, "armadura desde el compas 3");
    CK(pt_pon_tempo(&P, 1, 60) == 0 && pt_ms_compas(&P, 2) == pt_ms_compas(&P, 1) + 3000, "tempo 60 desde el compas 2: el 2 (6/8) dura 3 s");
    int nc = (int)P.nc;
    CK(pt_inserta_compases(&P, 1, 2) == 0 && (int)P.nc == nc + 2 && llenos(&P) && P.c[1].ne[0] == 1, "insertar dos compases vacios");
    CK(pt_borra_compases(&P, 1, 2) == 0 && (int)P.nc == nc && llenos(&P), "y borrarlos");
    suena(&P, b, sizeof b);
    pt_libera(&P);
}

static void t_suena(void)
{
    struct pt_part P; uint8_t pr[1] = { 0 }; static struct pt_evento ev[1000];
    pt_nueva(&P, "", 1, pr, 4, 4, 0, 120, 3);                           /* negra = 500 ms */
    int m = 0; uint32_t t = 0;
    struct pt_fig a = nota(PT_FIG_BLANCA, 0, 60, 0); a.n[0].liga = 1; a.din = 2; pon(&P, &m, &t, 0, a);
    pon(&P, &m, &t, 0, nota(PT_FIG_NEGRA, 0, 60, 0));                    /* ligada: suena una sola */
    struct pt_fig st = nota(PT_FIG_NEGRA, 0, 64, 0); st.art = PT_ART_STACCATO | PT_ART_ACENTO; pon(&P, &m, &t, 0, st);
    int n = pt_eventos(&P, 0, ev, 1000, 0);
    CK(n == 5 && ev[0].tipo == 2 && ev[1].tipo == 1 && ev[1].nota == 60 && ev[1].t_ms == 0 && ev[2].tipo == 0 && ev[2].t_ms == 1500, "la blanca ligada a la negra: 1,5 s seguidos (%d eventos, fin %u)", n, n > 2 ? ev[2].t_ms : 0);
    CK(ev[1].vel == 36, "pp: velocidad 36 (%u)", ev[1].vel);
    CK(ev[3].t_ms == 1500 && ev[4].t_ms == 1750 && ev[3].vel == 56, "staccato: la mitad; acento: +20 (%u %u)", ev[4].t_ms, ev[3].vel);
    P.c[1].rep_ini = 1; P.c[2].rep_fin = 2;                              /* |: 2 3 :| */
    m = 1; t = 0; pon(&P, &m, &t, 0, nota(PT_FIG_REDONDA, 0, 67, 0)); pon(&P, &m, &t, 0, nota(PT_FIG_REDONDA, 0, 69, 0));
    n = pt_eventos(&P, 0, ev, 1000, 0);
    int sol = 0, la = 0; uint32_t ult = 0; for (int i = 0; i < n; i++) { if (ev[i].tipo == 1 && ev[i].nota == 67) sol++; if (ev[i].tipo == 1 && ev[i].nota == 69) la++; if (ev[i].t_ms > ult) ult = ev[i].t_ms; }
    CK(sol == 2 && la == 2 && ult == 10000, "la repeticion: los compases 2 y 3 dos veces (10 s en total: %u)", ult);
    uint16_t cm[1000]; n = pt_eventos(&P, 1, ev, 1000, cm);
    CK(n > 0 && ev[1].t_ms == 0 && ev[1].nota == 67 && cm[1] == 1, "desde el compas 2");
    pt_libera(&P);
}

static void t_archivos(void)
{
    struct pt_part P, Q; uint8_t pr[3] = { 0, 33, 128 };
    memset(&Q, 0, sizeof Q);   /* SOMA_467_GITHUB: pt_carga sustituye la partitura (libera la que hay): Q tiene que empezar vacia */
    pt_nueva(&P, "Mi canci\303\263n", 3, pr, 4, 4, -1, 96, 6);
    strcpy(P.autor, "Ana");
    int m = 0; uint32_t t = 0;
    for (int k = 0; k < 20; k++) { struct pt_fig f = nota(k % 5 == 4 ? PT_FIG_BLANCA : PT_FIG_NEGRA, k % 7 == 3, 55 + (int)(rnd() % 20), -1); if (k == 0) { strcpy(f.letra, "Hola"); strcpy(f.cifra, "F"); f.din = 5; } if (k == 6) f.n[0].liga = 1; pon(&P, &m, &t, 0, f); }
    m = 0; t = 0; for (int k = 0; k < 8; k++) pon(&P, &m, &t, 1, nota(PT_FIG_BLANCA, 0, 41 + k, -1));
    m = 0; t = 0; for (int k = 0; k < 16; k++) pon(&P, &m, &t, 2, nota(PT_FIG_NEGRA, 0, k % 2 ? 38 : 36, 0));
    P.c[2].rep_ini = 1; P.c[3].rep_fin = 2; pt_pon_tempo(&P, 4, 132);
    static char b1[200000], b2[200000];
    int n1 = pt_guarda(&P, b1, sizeof b1);
    CK(n1 > 0 && pt_carga(&Q, b1, (uint32_t)n1) == 0, "guardar y cargar");
    int n2 = pt_guarda(&Q, b2, sizeof b2);
    CK(n1 == n2 && !memcmp(b1, b2, (size_t)n1), "lo cargado se guarda igual");
    CK(!strcmp(Q.titulo, "Mi canci\303\263n") && !strcmp(Q.autor, "Ana") && !strcmp(Q.c[0].f[0][0].letra, "Hola") && !strcmp(Q.c[0].f[0][0].cifra, "F") && Q.p[2].perc, "con titulo, autor, letra, cifrado y percusion");
    pt_libera(&Q);
    char a[20000], b[20000]; suena(&P, a, sizeof a);
    static uint8_t mid[100000];
    int nm = pt_a_midi(&P, mid, sizeof mid);
    CK(nm > 100 && !memcmp(mid, "MThd", 4), "MIDI: %d bytes", nm);
    CK(pt_de_midi(&Q, mid, (uint32_t)nm, PT_FIG_SEMICORCHEA) == 0, "MIDI importado");
    suena(&Q, b, sizeof b);
    { int d = 0; while (a[d] && a[d] == b[d]) d++; int d0 = d > 60 ? d - 60 : 0;
      CK(Q.np == 3 && Q.p[1].programa == 33 && Q.p[2].perc && !strcmp(a, b), "lo que suena, igual tras ir y volver por MIDI\n  %.200s\n  %.200s", a + d0, b + d0); }
    pt_libera(&Q);
    static char xml[400000];
    int nx = pt_a_musicxml(&P, xml, sizeof xml);
    CK(nx > 1000 && strstr(xml, "<score-partwise") && strstr(xml, "<fifths>-1</fifths>") && strstr(xml, "<lyric") && strstr(xml, "<repeat direction=\"backward\""), "MusicXML: %d bytes", nx);
    CK(pt_de_musicxml(&Q, xml, (uint32_t)nx) == 0, "MusicXML importado");
    suena(&Q, b, sizeof b);
    { int d = 0; while (a[d] && a[d] == b[d]) d++; int d0 = d > 60 ? d - 60 : 0;
      CK(Q.np == 3 && !strcmp(Q.titulo, "Mi canci\303\263n") && !strcmp(a, b), "lo que suena, igual tras ir y volver por MusicXML\n  %.200s\n  %.200s", a + d0, b + d0); }
    CK(!strcmp(Q.c[0].f[0][0].letra, "Hola") && Q.c[3].rep_fin == 2 && Q.c[2].rep_ini, "con la letra y las repeticiones (%s %d %d)", Q.c[0].f[0][0].letra, Q.c[3].rep_fin, Q.c[2].rep_ini);
    pt_libera(&Q);
    CK(pt_extrae(&Q, &P, 1) == 0 && Q.np == 1 && Q.p[0].programa == 33 && Q.nc == P.nc && llenos(&Q) && strstr(Q.titulo, "Bajo"), "extraer la parte del bajo: %s", Q.titulo);
    pt_libera(&Q);
    /* estropeados: nunca se sale de la memoria */
    for (int it = 0; it < 3000; it++) {
        static char z[200000]; memcpy(z, b1, (size_t)n1); int nz = n1;
        for (int k = 0; k < 1 + (int)(rnd() % 8); k++) z[rnd() % (uint32_t)nz] = (char)(rnd() % 3 ? '0' + rnd() % 10 : rnd());
        if (rnd() % 4 == 0) nz = (int)(rnd() % (uint32_t)nz);
        if (pt_carga(&Q, z, (uint32_t)nz) == 0) { CK(llenos(&Q), "un archivo cambiado que se acepta, valido"); pt_libera(&Q); }
        static uint8_t zm[100000]; memcpy(zm, mid, (size_t)nm); int nzm = nm;
        for (int k = 0; k < 1 + (int)(rnd() % 6); k++) zm[rnd() % (uint32_t)nzm] = (uint8_t)rnd();
        if (pt_de_midi(&Q, zm, (uint32_t)(rnd() % 3 ? nzm : (int)(rnd() % (uint32_t)nzm)), PT_FIG_CORCHEA) == 0) { CK(llenos(&Q), "un MIDI cambiado, valido"); pt_libera(&Q); }
        if (it % 10 == 0) {
            static char zx[400000]; memcpy(zx, xml, (size_t)nx); int nzx = nx;
            for (int k = 0; k < 1 + (int)(rnd() % 10); k++) zx[rnd() % (uint32_t)nzx] = (char)("<>/\" 0123456789"[rnd() % 15]);
            if (pt_de_musicxml(&Q, zx, (uint32_t)nzx) == 0) { CK(llenos(&Q), "un MusicXML cambiado, valido"); pt_libera(&Q); }
        }
    }
    pt_libera(&P);
}

static void t_graba(void)
{
    struct pt_part P; uint8_t pr[1] = { 0 };
    pt_nueva(&P, "", 1, pr, 4, 4, 0, 120, 2);                           /* negra = 500 ms */
    struct pt_toque t[6] = { { 10, 480, 60, 90 }, { 495, 980, 62, 90 }, { 1010, 1240, 64, 90 }, { 1250, 1490, 65, 90 }, { 1500, 2490, 67, 90 }, { 1505, 2480, 71, 80 } };
    CK(pt_graba(&P, 0, 0, t, 6, PT_FIG_CORCHEA) == 0 && llenos(&P), "grabar: a la rejilla de corcheas");
    const struct pt_compas *c = &P.c[0];
    CK(c->ne[0] == 5 && c->f[0][0].fig == PT_FIG_NEGRA && c->f[0][2].fig == PT_FIG_CORCHEA && c->f[0][4].fig == PT_FIG_NEGRA && c->f[0][4].nn == 2 && c->f[0][4].n[0].liga && P.c[1].f[0][0].nn == 2 && P.c[1].f[0][0].dur == 480,
       "negra, negra, corchea, corchea y el acorde de blanca en el cuarto tiempo: negra ligada a negra en el compas 2 (%d)", c->ne[0]);
    pt_libera(&P);
}

static void t_azar(void)
{
    struct pt_part P; uint8_t pr[2] = { 0, 24 };
    pt_nueva(&P, "", 2, pr, 4, 4, 0, 100, 8);
    int bien = 1;
    for (int it = 0; it < 20000 && bien; it++) {
        int op = (int)(rnd() % 12), m = (int)(rnd() % P.nc), s = (int)(rnd() % P.np);
        uint32_t L = pt_compas_ticks(&P.c[m]), t = (rnd() % L) / 30 * 30;
        switch (op) {
        case 0: case 1: case 2: case 3: { int fig = 1 + (int)(rnd() % 6), pu = (int)(rnd() % 3); if (fig + pu > 6) pu = 0; struct pt_fig f = nota(fig, pu, 40 + (int)(rnd() % 50), P.c[m].arm); if (rnd() % 5 == 0) f.nn = 0; if (rnd() % 7 == 0) { f.tres = 1; f.puntos = 0; f.dur = (uint16_t)pt_dur(fig, 0, 1); } if (rnd() % 6 == 0 && f.nn) f.n[0].liga = 1; pt_pon(&P, m, s, t, &f, 0, 0); break; }
        case 4: { int i = (int)(rnd() % P.c[m].ne[s]); pt_silencio(&P, m, s, i); break; }
        case 5: { int i = (int)(rnd() % P.c[m].ne[s]); if (P.c[m].f[s][i].nn) { struct pt_nota x; pt_respell(&x, 40 + (int)(rnd() % 50), 0); pt_acorde_anade(&P, m, s, i, x); } break; }
        case 6: { int i = (int)(rnd() % P.c[m].ne[s]); pt_altura(&P, m, s, i, (int)(rnd() % 7) - 3); break; }
        case 7: if (P.nc < 60) pt_inserta_compases(&P, m, 1 + (int)(rnd() % 2)); break;
        case 8: if (P.nc > 4) pt_borra_compases(&P, m, 1); break;
        case 9: if (rnd() % 20 == 0) { static const int D[4] = { 2, 4, 8, 4 }; pt_pon_compas(&P, m, 1 + (int)(rnd() % 7), D[rnd() % 4]); } break;
        case 10: if (rnd() % 10 == 0) pt_transporta(&P, (int)(rnd() % 9) - 4); break;
        default: pt_pon_armadura(&P, m, (int)(rnd() % 15) - 7); break;
        }
        if (!llenos(&P)) { bien = 0; printf("  tras la operacion %d (%d) el compas no esta lleno\n", it, op); }
        if (P.nc > 400) { pt_borra_compases(&P, 50, (int)P.nc - 60); }
    }
    CK(bien, "20000 operaciones al azar: todos los compases llenos y exactos");
    static struct pt_evento ev[100000]; int n = pt_eventos(&P, 0, ev, 100000, 0);
    int ok = n >= 0; for (int i = 1; i < n; i++) if (ev[i].t_ms < ev[i - 1].t_ms) ok = 0;
    CK(ok, "lo que suena, en orden (%d eventos)", n);
    int on = 0; for (int i = 0; i < n; i++) { if (ev[i].tipo == 1) on++; if (ev[i].tipo == 0) on--; }
    CK(on == 0, "cada nota que empieza, acaba (%d)", on);
    pt_libera(&P);
}

static void t_varios(void)
{
    struct pt_nota n; int c, tr;
    pt_respell(&n, 64, 0); CK(pt_tab(&n, &c, &tr) == 0 && c == 4 && tr == 2, "mi4 escrito en guitarra (suena mi3): cuarta cuerda, traste 2 (%d %d)", c, tr);
    pt_respell(&n, 52, 0); CK(pt_tab(&n, &c, &tr) == 0 && c == 6 && tr == 0, "mi3 escrito: sexta al aire");
    pt_respell(&n, 60, 0); CK(pt_pos(PT_SOL, &n) == -2 && pt_pos(PT_FA, &n) == 10, "do central: primera linea adicional abajo en clave de sol, arriba en clave de fa");
    pt_respell(&n, 61, -3); CK(n.paso == 1 && n.alt == -1, "en mi bemol mayor, el 61 es reb");
    pt_respell(&n, 61, 2); CK(n.paso == 0 && n.alt == 1, "en re mayor, do#");
    pt_respell(&n, 59, -6); CK(n.paso == 0 && n.alt == -1 && n.oct == 4 && pt_midi(&n) == 59, "en solb mayor, el 59 es dob4 (%d %d %d)", n.paso, n.alt, n.oct);
    CK(pt_dur(PT_FIG_NEGRA, 1, 0) == 720 && pt_dur(PT_FIG_CORCHEA, 0, 1) == 160 && pt_dur(PT_FIG_BLANCA, 2, 0) == 1680, "duraciones");
    CK(pt_programa_clave(33) == PT_FA && pt_programa_clave(25) == PT_SOL8 && pt_programa_clave(73) == PT_SOL, "claves de los instrumentos");
}

int main(void)
{
    t_escribir(); t_alteraciones(); t_transportar(); t_compas(); t_suena(); t_archivos(); t_graba(); t_azar(); t_varios();
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
