/* SOMA_451_PARTITURAS: el modelo de una partitura (como Encore o MuseScore), sin pantalla ni sonido: lo prueba
 * tests/test_partitura_451.c en el anfitrion.
 *
 * Una partitura es una lista de compases; cada compas lleva, para cada pentagrama, sus figuras (notas, acordes y silencios) una
 * detras de otra, y siempre esta LLENO: al escribir una figura se quita lo que habia en ese hueco y lo que sobra se rellena con
 * silencios (como el modo de escritura de MuseScore). Una figura que no cabe en lo que queda del compas sigue en el siguiente,
 * ligada. El tiempo va en "ticks": 480 por negra.
 *
 * Alturas: nombre (do..si), alteracion (-2..2) y octava (do central = do4 = MIDI 60). La armadura y las alteraciones accidentales
 * de cada compas deciden que alteraciones se dibujan (pt_alt_visible). */
#ifndef SOMA_PARTITURA_H
#define SOMA_PARTITURA_H
#include <stdint.h>

#define PT_TPQ      480                 /* ticks por negra */
#define PT_REDONDA  (4 * PT_TPQ)
#define PT_MAXP     8                   /* pentagramas */
#define PT_MAXN     6                   /* notas de un acorde */
#define PT_MAXC     2000                /* compases */

enum { PT_SOL = 0, PT_FA, PT_DO3, PT_PERC, PT_SOL8 };            /* claves (PT_SOL8: de sol que suena una octava abajo: guitarra) */
enum { PT_FIG_REDONDA = 0, PT_FIG_BLANCA, PT_FIG_NEGRA, PT_FIG_CORCHEA, PT_FIG_SEMICORCHEA, PT_FIG_FUSA, PT_FIG_SEMIFUSA };
enum { PT_ART_STACCATO = 1, PT_ART_ACENTO = 2, PT_ART_TENUTO = 4, PT_ART_CALDERON = 8 };
#define PT_DIN_N 9                      /* 0 ninguna, 1 ppp, 2 pp, 3 p, 4 mp, 5 mf, 6 f, 7 ff, 8 fff */

struct pt_nota {
    uint8_t paso;                       /* 0 = do .. 6 = si */
    int8_t alt;                         /* -2 doble bemol .. 2 doble sostenido */
    int8_t oct;                         /* octava (do4 = do central) */
    uint8_t liga;                       /* ligada con la misma nota de la figura siguiente */
};
struct pt_fig {
    uint16_t dur;                       /* ticks que dura */
    uint8_t fig, puntos, tres;          /* como se escribe: figura, puntillos (0-2), tresillo (3 en el tiempo de 2) */
    uint8_t nn;                         /* notas (0 = silencio) */
    struct pt_nota n[PT_MAXN];          /* de grave a agudo */
    uint8_t din, art;                   /* dinamica (0 ninguna) y articulaciones (PT_ART_*) */
    uint8_t compas_entero;              /* silencio de compas entero */
    char letra[16];                     /* letra de la cancion bajo la nota */
    char cifra[12];                     /* cifrado de acordes encima (C, Am7, F#m...) */
};
struct pt_compas {
    uint8_t num, den;                   /* compas vigente (4/4...) */
    int8_t arm;                         /* armadura: -7 (7 bemoles) .. 7 (7 sostenidos) */
    uint16_t tempo;                     /* negras por minuto */
    uint8_t marca;                      /* aqui cambia: 1 compas, 2 armadura, 4 tempo */
    uint8_t rep_ini, rep_fin;           /* barra de repeticion al principio / al final (rep_fin = veces que se toca en total, 2 normal) */
    uint8_t doble;                      /* doble barra al final */
    uint16_t ne[PT_MAXP], cap[PT_MAXP];
    struct pt_fig *f[PT_MAXP];
};
struct pt_penta {
    char nombre[24];
    uint8_t clave, programa, volumen, pan; /* programa General MIDI (0 = piano); volumen y pan 0..127 */
    int8_t transp;                      /* instrumento transpositor: semitonos que suena respecto a lo escrito (clarinete en si b: -2) */
    uint8_t tab;                        /* con tablatura de guitarra debajo */
    uint8_t perc;                       /* percusion (canal 10) */
};
struct pt_part {
    char titulo[64], autor[48];
    uint8_t np;                         /* pentagramas */
    struct pt_penta p[PT_MAXP];
    uint32_t nc, capc;
    struct pt_compas *c;
    uint8_t cps;                        /* compases por sistema (0 = los que quepan) */
    uint32_t ver;                       /* sube con cada cambio */
};

/* --- crear, liberar, copiar --- */
int  pt_nueva(struct pt_part *P, const char *titulo, int np, const uint8_t *programas, int num, int den, int arm, int tempo, int compases);
void pt_libera(struct pt_part *P);
int  pt_copia(struct pt_part *dst, const struct pt_part *src);
int  pt_extrae(struct pt_part *dst, const struct pt_part *src, int s);   /* una parte: solo el pentagrama s */
uint32_t pt_compas_ticks(const struct pt_compas *c);
uint32_t pt_dur(int fig, int puntos, int tres);
int  pt_midi(const struct pt_nota *n);                                 /* 0..127 */
int  pt_programa_clave(int programa);                                  /* la clave que le va a un instrumento */
const char *pt_instrumento(int programa);
int  pt_bat_sonido(int escrita);                                       /* percusion: nota escrita -> sonido General MIDI (fa4 bombo, do5 caja...) */
int  pt_bat_escrita(int sonido);                              /* nombre en castellano */

/* --- escribir (siempre deja los compases llenos) --- */
/* pone una figura en el compas m, pentagrama s, a partir del tick t (de ese compas); si no cabe sigue en los siguientes, ligada
 * (y anade compases al final si hace falta). Devuelve la posicion donde acaba (m, t) o -1. */
int  pt_pon(struct pt_part *P, int m, int s, uint32_t t, const struct pt_fig *f, int *m_fin, uint32_t *t_fin);
int  pt_silencio(struct pt_part *P, int m, int s, int i);              /* la figura i pasa a silencio */
int  pt_busca(const struct pt_part *P, int m, int s, uint32_t t);       /* la figura que suena en el tick t (o -1) */
uint32_t pt_inicio(const struct pt_part *P, int m, int s, int i);       /* tick donde empieza la figura i */
int  pt_acorde_anade(struct pt_part *P, int m, int s, int i, struct pt_nota n);   /* una nota mas al acorde */
int  pt_altura(struct pt_part *P, int m, int s, int i, int semitonos);  /* sube o baja el acorde entero */
int  pt_respell(struct pt_nota *n, int midi, int arm);                  /* escribe una altura MIDI con la armadura */
int  pt_inserta_compases(struct pt_part *P, int m, int n);              /* n compases vacios delante de m */
int  pt_borra_compases(struct pt_part *P, int m, int n);
int  pt_pon_compas(struct pt_part *P, int m, int num, int den);         /* nuevo compas desde m (rehace las barras y liga lo que cruza) */
int  pt_pon_armadura(struct pt_part *P, int m, int arm);
int  pt_pon_tempo(struct pt_part *P, int m, int tempo);
int  pt_transporta(struct pt_part *P, int semitonos);                   /* todo, con la armadura */
int  pt_anade_penta(struct pt_part *P, int programa);
int  pt_quita_penta(struct pt_part *P, int s);

/* --- dibujar --- */
int  pt_pos(int clave, const struct pt_nota *n);                       /* posicion en el pentagrama: 0 = linea de abajo, 8 = la de arriba (de 1 en 1: linea, espacio) */
int  pt_alt_visible(const struct pt_part *P, int m, int s, int i, int k);   /* la alteracion que hay que dibujar delante (99 = ninguna) */
int  pt_tab(const struct pt_nota *n, int *cuerda, int *traste);       /* guitarra en afinacion normal */

/* --- sonar --- */
struct pt_evento { uint32_t t_ms; uint8_t tipo, canal, nota, vel; };  /* tipo: 1 = empieza, 0 = acaba, 2 = programa (nota = programa) */
/* las notas de toda la partitura en orden de tiempo, con las repeticiones, las ligaduras y la dinamica; desde el compas m0.
 * Devuelve cuantos (o -1 si no caben). Si comp != 0, comp[k] = compas al que pertenece cada evento. */
int  pt_eventos(const struct pt_part *P, int m0, struct pt_evento *ev, int cap, uint16_t *comp);
uint32_t pt_ms_compas(const struct pt_part *P, int m);                   /* donde empieza el compas m (sin repeticiones) */
int  pt_recorrido(const struct pt_part *P, int m0, uint16_t *orden, int cap);   /* los compases en el orden en que suenan (con las repeticiones) */

/* --- archivos --- */
/* SOMA_467_GITHUB: pt_carga, pt_de_midi y pt_de_musicxml SUSTITUYEN la partitura de P (liberan la que tenga): P tiene que estar
   vacia (a ceros) o tener una partitura; nunca sin inicializar. */
int  pt_guarda(const struct pt_part *P, char *b, uint32_t cap);        /* texto "SOMA-PARTITURA 1"; bytes o -1 */
int  pt_carga(struct pt_part *P, const char *b, uint32_t n);           /* 0 bien */
int  pt_a_midi(const struct pt_part *P, uint8_t *b, uint32_t cap);      /* MIDI estandar (tipo 1); bytes o -1 */
int  pt_de_midi(struct pt_part *P, const uint8_t *b, uint32_t n, int cuantiza);   /* importa (cuantiza: figura mas corta, PT_FIG_*) */
int  pt_a_musicxml(const struct pt_part *P, char *b, uint32_t cap);    /* MusicXML 3.1 (para MuseScore, Finale, Sibelius...) */
int  pt_de_musicxml(struct pt_part *P, const char *b, uint32_t n);

/* --- grabar en tiempo real --- */
struct pt_toque { uint32_t on_ms, off_ms; uint8_t nota, vel; };
/* convierte lo tocado (con el metronomo a tempo desde el compas m) en figuras del pentagrama s, ajustadas a la figura mas corta q */
int  pt_graba(struct pt_part *P, int s, int m, const struct pt_toque *t, int n, int q);
#endif
