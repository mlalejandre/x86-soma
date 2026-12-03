/* SOMA_463_PARTITURA_IA: la notacion ABC (leerla tal como la escribe un modelo de lenguaje, con sus manias, y escribirla), la IA
 * que compone (con un modelo falso: la ronda de correccion, los compases y el tempo pedidos) y la ruta del orbe.
 *   ./build/tests/test_partitura_abc_463 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "partitura.h"
#include "partitura_abc.h"
#include "partitura_ia.h"
#include "agent_ruta.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t timer_get_uptime_ms(void) { return 0; }
struct tcb; typedef void (*thread_func_t)(void *);
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; f(a); return (struct tcb *)1; }   /* en el acto */

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct pt_part P; static struct pt_abc_info I;
static int lee(const char *abc) { pt_libera(&P); memset(&P, 0, sizeof P); return pt_de_abc(&P, abc, (uint32_t)strlen(abc), &I); }
/* la figura k del pentagrama s (contando desde el principio) */
static struct pt_fig *fig(int s, int k)
{
    for (uint32_t m = 0; m < P.nc; m++) { if (k < P.c[m].ne[s]) return &P.c[m].f[s][k]; k -= P.c[m].ne[s]; }
    return 0;
}
static int nfig(int s) { int n = 0; for (uint32_t m = 0; m < P.nc; m++) n += P.c[m].ne[s]; return n; }
static int midi(int s, int k, int j) { struct pt_fig *f = fig(s, k); return f && j < f->nn ? pt_midi(&f->n[j]) : -1; }
static int dur(int s, int k) { struct pt_fig *f = fig(s, k); return f ? f->dur : -1; }
static int compases_bien(void) { for (uint32_t m = 0; m < P.nc; m++) for (int s = 0; s < P.np; s++) { uint32_t t = 0; for (int i = 0; i < P.c[m].ne[s]; i++) t += P.c[m].f[s][i].dur; if (t != pt_compas_ticks(&P.c[m])) return 0; } return 1; }

/* ---------------------------------------------------------------- modelo falso */
static const char *g_resp[4]; static int g_nresp, g_llamadas; static char g_ult_pet[8192];
static int falso(const char *sis, const char *pet, char *r, uint32_t cap)
{
    (void)sis; snprintf(g_ult_pet, sizeof g_ult_pet, "%s", pet);
    if (g_llamadas >= g_nresp) { snprintf(r, cap, "sin respuesta"); g_llamadas++; return 0; }
    snprintf(r, cap, "%s", g_resp[g_llamadas++]); return 1;
}

static const char *VALS =
    "X:1\nT:Vals de la ma\303\261ana\nC:IA de SOMA\nM:3/4\nL:1/8\nQ:1/4=132\nK:C\n"
    "\"C\"E2 G2 c2 | \"G7\"B4 A2 | \"F\"A2 c2 f2 | \"C\"e4 d2 |\n"
    "\"C\"c2 e2 g2 | \"Dm\"f2 e2 d2 | \"G7\"B3 c d2 | \"C\"c6 |]\n"
    "NOTA: Un vals luminoso en do mayor.\n";

int main(void)
{
    /* --- una melodia corriente --- */
    CK(lee(VALS) == 0 && I.voces == 1 && I.compases == 8 && I.malos == 0, "vals: r, %d voces, %d compases, %d malos", I.voces, I.compases, I.malos);
    CK(P.nc == 8 && P.c[0].num == 3 && P.c[0].den == 4 && P.c[0].arm == 0 && P.c[0].tempo == 132, "3/4, do mayor, 132 (%u %d/%d %d %d)", P.nc, P.c[0].num, P.c[0].den, P.c[0].arm, P.c[0].tempo);
    CK(!strcmp(P.titulo, "Vals de la ma\303\261ana") && !strcmp(P.autor, "IA de SOMA"), "titulo y autor: %s / %s", P.titulo, P.autor);
    CK(midi(0, 0, 0) == 64 && midi(0, 2, 0) == 72 && dur(0, 0) == 480 && dur(0, 3) == 960, "E2 = mi4 negra, c = do5, B4 blanca (%d %d %d %d)", midi(0, 0, 0), midi(0, 2, 0), dur(0, 0), dur(0, 3));
    CK(!strcmp(fig(0, 0)->cifra, "C") && !strcmp(fig(0, 3)->cifra, "G7"), "cifrado: %s %s", fig(0, 0)->cifra, fig(0, 3)->cifra);
    CK(P.c[7].doble && compases_bien(), "barra final y compases exactos");
    CK(fig(0, nfig(0) - 1)->dur == 1440 && fig(0, nfig(0) - 1)->puntos == 1, "c6 = blanca con puntillo");

    /* --- lo que escribe un modelo: prosa, vallas de codigo, la NOTA, Q con palabra --- */
    const char *charla =
        "\302\241Claro! Aqu\303\255 tienes una melod\303\255a allegro en do mayor:\n\n```abc\n"
        "X:1\nT:Allegro\nM:3/4\nL:1/8\nQ:\"Allegro\"\nK:C\nC2 E2 G2 | c4 G2 | E2 G2 c2 | C6 |]\n```\n\n"
        "Espero que te guste. Cada comp\303\241s tiene seis corcheas.\nNOTA: Una melod\303\255a sencilla.\n";
    const char *ini = pt_abc_busca(charla);
    CK(ini && ini[0] == 'X', "busca la cabecera dentro de la charla");
    CK(lee(ini) == 0 && I.compases == 4 && I.malos == 0 && P.c[0].tempo == 132, "se para en la valla: %d compases, %d malos, tempo %d", I.compases, I.malos, P.c[0].tempo);
    CK(pt_abc_busca("T:Sin X\nM:4/4\nK:G\nGABc|") != 0, "sin X: empieza en T:");
    CK(pt_abc_busca("Hola, no tengo musica") == 0, "sin ABC");
    CK(lee("X:1\nT:Prosa\nM:2/4\nL:1/8\nK:C\nCDEF | GABc |\nEsta es la primera frase, que sube por la escala.\nc2 G2 | C4 |]\n") == 0 && I.compases == 4 && I.malos == 0, "una linea de prosa entre la musica no cuenta (%d compases, %d malos)", I.compases, I.malos);

    /* --- armaduras y modos --- */
    struct { const char *k; int a; } K[] = { { "C", 0 }, { "G", 1 }, { "D", 2 }, { "F", -1 }, { "Bb", -2 }, { "Eb", -3 }, { "Am", 0 }, { "Em", 1 }, { "Dm", -1 },
        { "F#m", 3 }, { "C#", 7 }, { "Cb", -7 }, { "D dor", 0 }, { "G mix", 0 }, { "E phr", 0 }, { "F lyd", 0 }, { "A minor", 0 }, { "Bbmaj", -2 }, { "none", 0 }, { "Q", 99 } };
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) CK(pt_abc_armadura(K[i].k) == K[i].a, "K:%s -> %d (%d)", K[i].k, K[i].a, pt_abc_armadura(K[i].k));
    CK(lee("X:1\nM:4/4\nL:1/4\nK:Bb\nB d f b | B4 |]\n") == 0 && P.c[0].arm == -2 && fig(0, 0)->n[0].alt == -1, "K:Bb: el si es bemol (arm %d, alt %d)", P.c[0].arm, fig(0, 0)->n[0].alt);

    /* --- alturas, alteraciones (que duran hasta la barra), figuras --- */
    CK(lee("X:1\nM:4/4\nL:1/4\nK:C\nC, C c c' | ^F F =F _B | F B2 z |]\n") == 0 && I.malos == 0, "alturas: %d malos", I.malos);
    CK(midi(0, 0, 0) == 48 && midi(0, 1, 0) == 60 && midi(0, 2, 0) == 72 && midi(0, 3, 0) == 84, "C, C c c' = 48 60 72 84 (%d %d %d %d)", midi(0, 0, 0), midi(0, 1, 0), midi(0, 2, 0), midi(0, 3, 0));
    CK(midi(0, 4, 0) == 66 && midi(0, 5, 0) == 66 && midi(0, 6, 0) == 65 && midi(0, 7, 0) == 70, "^F F =F _B = 66 66 65 70 (%d %d %d %d)", midi(0, 4, 0), midi(0, 5, 0), midi(0, 6, 0), midi(0, 7, 0));
    CK(midi(0, 8, 0) == 65 && midi(0, 9, 0) == 71, "tras la barra se olvidan (%d %d)", midi(0, 8, 0), midi(0, 9, 0));
    CK(fig(0, 10)->nn == 0 && dur(0, 10) == 480, "z: silencio de negra");
    CK(lee("X:1\nM:4/4\nL:1/16\nK:C\nC16 | C8 C4 C2 C C | C/ C/ C3 C4 C8 |]\n") == 0 && I.malos == 0, "L:1/16 y C/ (%d malos)", I.malos);
    CK(dur(0, 0) == 1920 && dur(0, 3) == 240 && dur(0, 4) == 120 && dur(0, 6) == 60 && dur(0, 8) == 360, "redonda, corchea, semicorchea, fusa, semicorchea con puntillo (%d %d %d %d %d)", dur(0, 0), dur(0, 3), dur(0, 4), dur(0, 6), dur(0, 8));
    CK(lee("X:1\nM:4/4\nL:1/8\nK:C\nC5 D3 | E/2 E/4 E/4 F3 G4 |]\n") == 0 && I.malos == 0 && compases_bien(), "C5 se parte en figuras ligadas (%d malos)", I.malos);
    CK(fig(0, 0)->n[0].liga == 1 && dur(0, 0) + dur(0, 1) == 1200, "C5 = blanca + corchea ligadas (%d+%d, liga %d)", dur(0, 0), dur(0, 1), fig(0, 0)->n[0].liga);

    /* --- acordes, ligaduras, ritmo con puntillo, tresillos, decoraciones --- */
    CK(lee("X:1\nM:4/4\nL:1/8\nK:C\n[CEG]2 [CEG]2- [CEG]4 | A>B c<d (3efg a2 | !f!.c2 !p!Hc2 !>!c2 \"Am\"!fermata!c2 |]\n") == 0 && I.malos == 0, "acordes...: %d malos", I.malos);
    CK(fig(0, 0)->nn == 3 && midi(0, 0, 2) == 67 && fig(0, 1)->n[0].liga && fig(0, 1)->n[2].liga && !fig(0, 2)->n[0].liga, "acorde de do y ligado al siguiente");
    CK(dur(0, 3) == 360 && dur(0, 4) == 120 && dur(0, 5) == 120 && dur(0, 6) == 360, "A>B c<d (%d %d %d %d)", dur(0, 3), dur(0, 4), dur(0, 5), dur(0, 6));
    CK(fig(0, 7)->tres && dur(0, 7) == 160 && fig(0, 9)->tres, "(3efg: tresillo de corcheas (%d %d)", fig(0, 7)->tres, dur(0, 7));
    CK(fig(0, 11)->din && fig(0, 11)->art & PT_ART_STACCATO, "!f! y staccato");
    CK(fig(0, 12)->art & PT_ART_CALDERON && fig(0, 13)->art & PT_ART_ACENTO && fig(0, 14)->art & PT_ART_CALDERON && !strcmp(fig(0, 14)->cifra, "Am"), "H, !>!, !fermata! y cifrado");
    CK(lee("X:1\nM:3/4\nL:1/8\nK:G\n{g}A2 {/ag}B2 ~c2 | d6 |]\n") == 0 && I.malos == 0 && nfig(0) == 4, "las notas de adorno no cuentan (%d figuras)", nfig(0));

    /* --- repeticiones, finales, compas y tonalidad que cambian, silencios de varios compases --- */
    CK(lee("X:1\nM:4/4\nL:1/4\nK:C\n|: C D E F | G4 :|[1 c4 :|[2 C4 |] [M:3/4] [K:G] G A B | Z2 | [Q:1/4=60] d3 |]\n") == 0 && I.malos == 0, "cambios: %d malos (%s)", I.malos, I.error);
    CK(P.c[0].rep_ini && P.c[1].rep_fin == 2 && P.c[3].doble, "repeticion y doble barra (%d %d %d)", P.c[0].rep_ini, P.c[1].rep_fin, P.c[3].doble);
    CK(P.nc == 8 && P.c[4].num == 3 && (P.c[4].marca & 1) && P.c[4].arm == 1 && (P.c[4].marca & 2), "3/4 y sol mayor desde el compas 5 (%u, %d/%d arm %d)", P.nc, P.c[4].num, P.c[4].den, P.c[4].arm);
    CK(fig(0, nfig(0) - 2)->compas_entero && P.c[7].tempo == 60 && P.c[6].tempo == 100, "Z2 son dos compases de silencio; Q:60 en el ultimo (%d %d)", P.c[6].tempo, P.c[7].tempo);

    /* --- varias voces: claves, instrumentos, letra, anacrusa --- */
    const char *dos =
        "X:1\nT:Minueto\nM:3/4\nL:1/8\nQ:\"Allegretto\"\nK:G\n"
        "V:1 clef=treble name=\"Flauta\"\n%%MIDI program 73\nV:2 clef=bass name=\"Bajo\"\n%%MIDI program 42\n"
        "V:1\n|: d2 | g2 a2 b2 | (3abc' d'2 c'2 | b2 ^c2 d2- | d4 :|\nw: Sol la si do re mi fa sol la\n"
        "V:2\n|: z2 | G,4 D,2 | [G,B,D]4 z2 | G,2 A,2 B,2 | G,4 :|\n";
    CK(lee(dos) == 0 && I.voces == 2 && P.np == 2 && I.malos == 0, "dos voces: %d voces, %d malos", I.voces, I.malos);
    CK(P.p[0].clave == PT_SOL && P.p[1].clave == PT_FA && P.p[0].programa == 73 && P.p[1].programa == 42 && !strcmp(P.p[0].nombre, "Flauta"), "claves, programas y nombre (%d %d %d %d %s)", P.p[0].clave, P.p[1].clave, P.p[0].programa, P.p[1].programa, P.p[0].nombre);
    CK(I.anacrusa && P.nc == 5 && compases_bien(), "anacrusa (%d, %u compases)", I.anacrusa, P.nc);
    CK(P.c[0].f[0][0].nn == 0 && P.c[0].f[0][P.c[0].ne[0] - 1].nn == 1 && pt_midi(&P.c[0].f[0][P.c[0].ne[0] - 1].n[0]) == 74, "la anacrusa va a la derecha: silencio y luego re5");
    CK(!strcmp(fig(0, 1)->letra, "Sol"), "letra: '%s'", fig(0, 1) ? fig(0, 1)->letra : "?");
    CK(P.c[0].tempo == 116, "Q:\"Allegretto\" = 116 (%d)", P.c[0].tempo);
    CK(lee("X:1\nM:4/4\nL:1/8\nK:C\n%%MIDI channel 10\nV:1 clef=perc\nF2 c2 F2 c2 | F2 c2 F2 c2 |]\n") == 0 && P.p[0].perc, "bateria por el canal 10");

    /* --- compases que no cuadran: se dicen y se rellenan --- */
    CK(lee("X:1\nM:3/4\nL:1/8\nK:C\nC2 E2 G2 | c2 G2 | E2 G2 c2 E2 | C6 |]\n") == 0, "se lee aunque haya errores");
    CK(I.malos == 2 && I.malo_m[0] == 1 && I.malo_tiene[0] == 960 && I.malo_debe[0] == 1440 && I.malo_m[1] == 2 && I.malo_tiene[1] == 1920, "dos compases malos: %d (%d %u/%u, %d %u)", I.malos, I.malo_m[0], I.malo_tiene[0], I.malo_debe[0], I.malo_m[1], I.malo_tiene[1]);
    CK(compases_bien() && P.nc == 4, "y en el pentagrama quedan exactos (%u)", P.nc);
    CK(lee("Hola") != 0 && lee("X:1\nM:4/4\nK:C\n") != 0, "sin notas: error");

    /* --- ida y vuelta: pt_a_abc y otra vez pt_de_abc --- */
    const char *ej[] = { VALS, dos, "X:1\nM:6/8\nL:1/8\nQ:3/8=60\nK:Eb\n\"Eb\"G2 B c2 B | _A3 F3 | (3EFG E2 z z | [E,G,B,]6 |]\n" };
    for (int e = 0; e < 3; e++) {
        CK(lee(ej[e]) == 0, "ejemplo %d", e);
        int nf0 = nfig(0), m0[64], d0[64]; for (int k = 0; k < nf0 && k < 64; k++) { m0[k] = midi(0, k, 0); d0[k] = dur(0, k); }
        uint32_t nc0 = P.nc; int ar0 = P.c[0].arm, te0 = P.c[0].tempo, np0 = P.np;
        static char b[65536]; int n = pt_a_abc(&P, b, sizeof b);
        CK(n > 0, "exporta %d", e);
        CK(lee(b) == 0 && I.malos == 0, "relee %d (%d malos)\n%s", e, I.malos, b);
        int igual = nfig(0) == nf0 && P.nc == nc0 && P.c[0].arm == ar0 && P.c[0].tempo == te0 && P.np == np0;
        for (int k = 0; igual && k < nf0 && k < 64; k++) igual = midi(0, k, 0) == m0[k] && dur(0, k) == d0[k];
        CK(igual, "ida y vuelta %d igual\n%s", e, b);
    }
    CK(lee(VALS) == 0, "vals"); { static char b[8192]; pt_a_abc(&P, b, sizeof b); CK(strstr(b, "M:3/4") && strstr(b, "K:C") && strstr(b, "\"G7\"") && strstr(b, "|]"), "el ABC exportado se entiende:\n%s", b); }
    { static char b[16]; CK(pt_a_abc(&P, b, sizeof b) < 0, "no cabe: error"); }

    /* --- a lo bruto (con ASan): cortado, mutado, basura --- */
    {
        static char b[4096]; uint32_t sem = 463; int vivos = 0;
        size_t L = strlen(dos);
        for (int it = 0; it < 4000; it++) {
            memcpy(b, dos, L + 1);
            int cambios = 1 + it % 7;
            for (int c = 0; c < cambios; c++) { sem = sem * 1103515245u + 12345u; size_t p = (sem >> 8) % L; sem = sem * 1103515245u + 12345u; b[p] = (char)(" |:[]()^_=,'/<>-zZxX0123456789ABCDEFGabcdefgK\"!{}%\nVwM\377"[(sem >> 8) % 52]); }
            if (it % 5 == 0) b[(sem >> 4) % L] = 0;
            struct pt_part Q; struct pt_abc_info J;
            if (pt_de_abc(&Q, b, (uint32_t)strlen(b), &J) == 0) {
                vivos++;
                static char o[65536]; pt_a_abc(&Q, o, sizeof o);
                for (uint32_t m = 0; m < Q.nc; m++) for (int s = 0; s < Q.np; s++) { uint32_t t = 0; for (int i = 0; i < Q.c[m].ne[s]; i++) t += Q.c[m].f[s][i].dur; if (t != pt_compas_ticks(&Q.c[m])) { fails++; printf("FALLO: compas %u inexacto tras mutar\n%s\n", m, b); m = Q.nc; break; } }
                pt_libera(&Q);
            }
        }
        CK(vivos > 1000, "la mayoria de mutaciones se leen (%d)", vivos);
    }

    /* --- lo que pide la persona --- */
    CK(pt_ia_compases_pedidos("crea una melod\303\255a allegro en do mayor con un comp\303\241s de 3 por 4 y doce compases") == 12, "doce compases (%d)", pt_ia_compases_pedidos("crea una melod\303\255a allegro en do mayor con un comp\303\241s de 3 por 4 y doce compases"));
    CK(pt_ia_compases_pedidos("un vals de 16 compases") == 16 && pt_ia_compases_pedidos("Diecis\303\251is compases") == 16 && pt_ia_compases_pedidos("treinta y dos compases, por favor") == 32, "16, diecis\303\251is, treinta y dos");
    CK(pt_ia_compases_pedidos("una melod\303\255a en 3/4") == 0 && pt_ia_compases_pedidos("con un comp\303\241s de 3 por 4") == 0, "'un compas de 3 por 4' no es un numero de compases (%d)", pt_ia_compases_pedidos("con un comp\303\241s de 3 por 4"));
    CK(pt_ia_tempo_pedido("una melod\303\255a ALLEGRO") == 132 && pt_ia_tempo_pedido("algo allegretto") == 116 && pt_ia_tempo_pedido("un adagio triste") == 66 && pt_ia_tempo_pedido("nada") == 0, "tempos");

    /* --- la IA: bien a la primera --- */
    pt_ia_modelo = falso;
    char txt[600];
    g_resp[0] = VALS; g_nresp = 1; g_llamadas = 0;
    struct pt_part Q;
    CK(pt_ia_compone("comp\303\263n un vals en do mayor de ocho compases", 0, &Q, txt, sizeof txt) == 0 && g_llamadas == 1, "compone a la primera (%d llamadas: %s)", g_llamadas, txt);
    CK(Q.nc == 8 && strstr(txt, "8 compases en 3/4") && strstr(txt, "Un vals luminoso") && strstr(g_ult_pet, "Exactamente 8 compases"), "texto: %s", txt);
    pt_libera(&Q);

    /* --- la IA: se equivoca, se le dice exactamente que, y lo arregla --- */
    const char *mal = "X:1\nT:Allegro\nM:3/4\nL:1/8\nK:C\nC2 E2 G2 | c2 G2 | E2 G2 c2 | C6 |]\nNOTA: Primera version.\n";
    const char *bien = "Perdona, aqu\303\255 est\303\241 corregida:\nX:1\nT:Allegro\nM:3/4\nL:1/8\nK:C\nC2 E2 G2 | c2 G2 E2 | E2 G2 c2 | C6 |\nC2 E2 G2 | c2 G2 E2 | D2 F2 B,2 | C6 |\nC2 E2 G2 | c2 G2 E2 | D2 F2 B,2 | C6 |]\nNOTA: Corregida.\n";
    g_resp[0] = mal; g_resp[1] = bien; g_nresp = 2; g_llamadas = 0;
    CK(pt_ia_compone("crea una melod\303\255a allegro en do mayor con un comp\303\241s de 3 por 4 y doce compases y que se escriba en el pentagrama", 0, &Q, txt, sizeof txt) == 0 && g_llamadas == 2, "dos rondas (%d: %s)", g_llamadas, txt);
    CK(strstr(g_ult_pet, "El compas 2 suma 4 corcheas y debe sumar 6") && strstr(g_ult_pet, "Tiene 4 compases y se pidieron 12"), "la correccion dice lo que falla:\n%s", g_ult_pet);
    CK(Q.nc == 12 && Q.c[0].tempo == 132 && !strstr(txt, "Ojo") && strstr(txt, "Corregida"), "se queda con la buena; tempo de 'allegro' (%u %d: %s)", Q.nc, Q.c[0].tempo, txt);
    pt_libera(&Q);

    /* --- la IA: la correccion es peor: se queda la primera (ajustada) y se avisa --- */
    g_resp[0] = mal; g_resp[1] = "No s\303\251 hacerlo."; g_nresp = 2; g_llamadas = 0;
    CK(pt_ia_compone("una melod\303\255a de cuatro compases en 3/4", 0, &Q, txt, sizeof txt) == 0 && Q.nc == 4 && strstr(txt, "Ojo: 1 comp\303\241s no cuadraba"), "primera ajustada y aviso (%s)", txt);
    pt_libera(&Q);
    /* --- sin modelo, sin musica --- */
    g_resp[0] = "Lo siento, no puedo."; g_resp[1] = "Tampoco."; g_nresp = 2; g_llamadas = 0;
    CK(pt_ia_compone("una melod\303\255a", 0, &Q, txt, sizeof txt) != 0 && strstr(txt, "no ha escrito m\303\272sica"), "sin musica: %s", txt);
    g_nresp = 0; g_llamadas = 0;
    CK(pt_ia_compone("una melod\303\255a", 0, &Q, txt, sizeof txt) != 0 && strstr(txt, "no ha contestado"), "el modelo falla: %s", txt);
    /* --- un cambio sobre la que hay: se le pasa en ABC --- */
    g_resp[0] = VALS; g_nresp = 1; g_llamadas = 0;
    CK(pt_ia_compone("a\303\261ade un bajo", "X:1\nM:3/4\nK:C\nC6|]\n", &Q, txt, sizeof txt) == 0 && strstr(g_ult_pet, "La partitura que hay ahora") && strstr(g_ult_pet, "C6|]"), "manda la actual");
    pt_libera(&Q);
    /* --- en un hilo (aqui, en el acto) --- */
    g_resp[0] = VALS; g_nresp = 1; g_llamadas = 0;
    CK(partitura_ia_pide("un vals", 0) == 0 && partitura_ia_estado() == PT_IA_LISTA && partitura_ia_toma(&Q, txt, sizeof txt) == 0 && Q.nc == 8 && partitura_ia_estado() == PT_IA_LIBRE, "pide / toma (%s)", txt);
    pt_libera(&Q);
    g_nresp = 0;
    CK(partitura_ia_pide("un vals", 0) == 0 && partitura_ia_estado() == PT_IA_FALLO && partitura_ia_toma(&Q, txt, sizeof txt) != 0 && txt[0], "pide / fallo");

    /* --- la ruta del orbe --- */
    const char *si[] = { "crea una melod\303\255a allegro en do mayor con un comp\303\241s de 3 por 4 y doce compases y que se escriba en el pentagrama",
        "comp\303\263nme un vals para piano", "hazme una partitura de una marcha", "escribe una melod\303\255a triste en la menor", "genera un minueto en sol mayor",
        "inv\303\251ntate una nana para mi hija", "quiero una pieza para flauta de diecis\303\251is compases", "crea un canon a dos voces", 0 };
    const char *no[] = { "escribe la letra de una canci\303\263n de amor", "pon m\303\272sica de los Beatles", "crea un documento sobre la historia de la m\303\272sica",
        "busca partituras de Bach en internet", "qu\303\251 es una melod\303\255a", "escribe un poema sobre el mar", "haz una hoja de c\303\241lculo con los gastos",
        "dibuja un pentagrama", "explica qu\303\251 es un comp\303\241s de 3 por 4", "abre youtube y pon un vals", "crea un informe en Word sobre las sonatas", 0 };
    for (int i = 0; si[i]; i++) CK(ar_partitura(si[i]) == 1, "deberia componer: %s", si[i]);
    for (int i = 0; no[i]; i++) CK(ar_partitura(no[i]) == 0, "no deberia componer: %s", no[i]);

    pt_libera(&P);
    printf("test_partitura_abc_463: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
