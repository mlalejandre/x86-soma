/* SOMA_726_JUGADOR: "el jugador", el agente que lanza videojuegos. Entiende lo que se le pide con palabras normales ("quiero jugar al
 * Sonic de Mega Drive", "pon el ultimo juego", "sorprendeme con algo de Neo Geo", "que juegos tengo de Game Boy", "guarda la partida",
 * "hazme un juego de Mega Drive de naves", "de que va Chrono Trigger") y lo hace Consolas (md_app.c: md_app_jugador). Esta parte es pura: de la frase saca que se
 * quiere, de que consola y que titulo, y puntua lo parecido que es un titulo a lo que se ha dicho (con faltas, sin acentos, con los
 * numeros dichos con letra). Se prueba en el anfitrion: tests/test_jugador_726.c. */
#ifndef SOMA_JUGADOR_H
#define SOMA_JUGADOR_H
#include <stdint.h>

enum {
    JUG_NADA = 0,       /* no es de juegos: que siga el agente de siempre */
    JUG_JUEGA,          /* jugar a un titulo (o a una consola, si no hay titulo) */
    JUG_QUIZA,          /* "pon sonic", "abre tetris": solo si es un juego que la persona tiene */
    JUG_ULTIMO,         /* "el ultimo juego", "sigue con mi partida" */
    JUG_AZAR,           /* "sorprendeme", "un juego cualquiera de Neo Geo" */
    JUG_LISTA,          /* "que juegos tengo (de Mega Drive)" */
    JUG_BIBLIO,         /* "abre la juegoteca" / "quiero jugar" sin mas */
    JUG_PARA,           /* "cierra el juego" */
    JUG_PAUSA,          /* "pausa el juego" */
    JUG_REANUDA,        /* "quita la pausa" */
    JUG_GUARDA,         /* "guarda la partida (en la ranura 2)" */
    JUG_CARGA,          /* "carga la partida" */
    JUG_CREA,           /* "hazme un juego de Mega Drive de naves" (al Programador, en Python de Mega Drive) */
    JUG_INFO            /* SOMA_730_SINOPSIS: "de que va el Sonic de Mega Drive", "hablame de Metroid": su ficha y su sinopsis */
};

#define JUG_TIT_MAX 96
struct jug_pet {
    int que;
    int consola;                 /* JT_* de juegoteca.h, o -1 */
    int ranura;                  /* para guardar y cargar: 0-9, o -1 (la de siempre) */
    int seguir;                  /* "sigue con mi partida de X": jugar y cargar donde se dejo */
    int grande;                  /* SOMA_729: "en pantalla completa", "en grande": la ventana, maximizada */
    char titulo[JUG_TIT_MAX];    /* lo que queda: el titulo, normalizado (minusculas, sin acentos, numeros en cifras) */
};

/* que se pide. Devuelve p->que */
int  jug_entiende(const char *frase, struct jug_pet *p);
/* minusculas, sin acentos ni signos, palabras separadas por un espacio; los numeros dichos con letra ("dos") y los romanos
 * (II-V, como hace jt_normaliza con los titulos) en cifras */
void jug_normaliza(const char *s, char *o, uint32_t cap);
/* lo parecido que es un titulo (ya normalizado con jt_normaliza o jug_normaliza) a lo pedido: 0 (nada) a 1000 (igual). Toda palabra
 * pedida tiene que estar (igual, al principio de otra, con una letra cambiada o juntando dos); un numero, exactamente. Se prefiere el
 * titulo que no tiene de mas: "sonic" da mas a "sonic the hedgehog" que a "sonic the hedgehog 2" */
int  jug_puntua(const char *pedido, const char *titulo);
#define JUG_VALE 500             /* desde aqui, es ese juego */
#define JUG_SEGURO 760           /* desde aqui, aunque no se haya dicho "jugar" (JUG_QUIZA) */
/* la consola nombrada en un texto normalizado ("mega drive", "la game boy advance"...): JT_*, o -1 */
int  jug_consola(const char *norm);
/* lo mismo que jug_puntua con un titulo sin normalizar, y tambien con su titulo principal (sin el subtitulo de tras " - " o ": ") */
int  jug_titulo(const char *pedido, const char *titulo);
/* cuantos titulos del catalogo empiezan por el principal de este: la raiz de una saga puntua antes que un titulo raro */
int  jug_raiz(const char *titulo);
/* el juego del catalogo que mas se parece a lo pedido (normalizado), en una consola o en todas (-1): indice, o -1 si ninguno llega a
 * JUG_VALE. Con empate, la raiz de la saga y luego el mas antiguo */
int  jug_busca(int consola, const char *pedido, int *puntos);
/* 1 si la frase habla de jugar a un videojuego ("jugar", "partida", "juego"): sin eso, un titulo que no se encuentra no es asunto del jugador */
int  jug_quiere_jugar(const char *frase);
#endif
