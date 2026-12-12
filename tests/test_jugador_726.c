/* SOMA_726_JUGADOR: el agente que lanza videojuegos, la parte pura (src/agent/jugador.c): que se pide, de que consola, que titulo, y
 * lo parecido que es cada titulo de la Juegoteca a lo pedido. ./test_jugador_726 */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "soma_test.h"
#include "jugador.h"
#include "juegoteca.h"

static struct jug_pet P;
static int pide(const char *f) { return jug_entiende(f, &P); }
static int pt(const char *q, const char *t) { char a[200], b[200]; jug_normaliza(q, a, sizeof a); jt_normaliza(t, b, sizeof b); return jug_puntua(a, b); }
static int mejor(int consola, const char *q, int *puntos) { char a[200]; jug_normaliza(q, a, sizeof a); return jug_busca(consola, a, puntos); }
static const char *tit(int i) { return i >= 0 ? jt_juego(i)->titulo : "(ninguno)"; }

int main(void)
{
    /* ---- que se pide */
    CHECK(pide("Quiero jugar al Sonic de Mega Drive") == JUG_JUEGA && P.consola == JT_MD && !strcmp(P.titulo, "sonic"));
    CHECK(pide("¿Podemos jugar a Street Fighter II en la Super Nintendo?") == JUG_JUEGA && P.consola == JT_SNES && !strcmp(P.titulo, "street fighter 2"));
    CHECK(pide("me apetece echar una partida al Tetris de la Game Boy") == JUG_JUEGA && P.consola == JT_GB && !strcmp(P.titulo, "tetris"));
    CHECK(pide("SOMA, jugar a Metal Slug de Neo Geo, por favor") == JUG_JUEGA && P.consola == JT_NG && !strcmp(P.titulo, "metal slug"));
    CHECK(pide("vamos a jugar al mario land dos") == JUG_JUEGA && P.consola < 0 && !strcmp(P.titulo, "mario land 2"));
    CHECK(pide("pon el zelda de game boy advance") == JUG_JUEGA && P.consola == JT_GBA && !strcmp(P.titulo, "zelda"));
    CHECK(pide("pon el zelda de game boy color") == JUG_JUEGA && P.consola == JT_GBC);
    CHECK(pide("abre el juego Pac-Man") == JUG_JUEGA && !strcmp(P.titulo, "pac man"));
    CHECK(pide("pon tetris") == JUG_QUIZA && !strcmp(P.titulo, "tetris"));          /* solo si lo tienes */
    CHECK(pide("abre el documento informe") == JUG_NADA);
    CHECK(pide("pon musica de los beatles") == JUG_NADA);
    CHECK(pide("abre la calculadora") == JUG_NADA);
    CHECK(pide("quien juega hoy el partido") == JUG_NADA);
    CHECK(pide("que tiempo hace en Madrid") == JUG_NADA);
    CHECK(pide("pon el ultimo juego") == JUG_ULTIMO);
    CHECK(pide("sigue con mi partida") == JUG_ULTIMO);
    CHECK(pide("quiero seguir jugando") == JUG_ULTIMO);
    CHECK(pide("sigue mi partida de sonic") == JUG_JUEGA && P.seguir && !strcmp(P.titulo, "sonic"));
    CHECK(pide("sorpréndeme") == JUG_AZAR && P.consola < 0);
    CHECK(pide("ponme algo de neo geo") == JUG_AZAR && P.consola == JT_NG);
    CHECK(pide("ponme un juego") == JUG_AZAR);
    CHECK(pide("quiero jugar") == JUG_BIBLIO);
    CHECK(pide("quiero jugar a la Neo Geo") == JUG_JUEGA && P.consola == JT_NG && !P.titulo[0]);
    CHECK(pide("abre la juegoteca") == JUG_BIBLIO);
    CHECK(pide("¿qué juegos tengo de Game Boy?") == JUG_LISTA && P.consola == JT_GB);
    CHECK(pide("dime mis juegos") == JUG_LISTA);
    CHECK(pide("cierra el juego") == JUG_PARA);
    CHECK(pide("sal del emulador") == JUG_PARA);
    CHECK(pide("pausa el juego") == JUG_PAUSA);
    CHECK(pide("quita la pausa") == JUG_REANUDA);
    CHECK(pide("guarda la partida") == JUG_GUARDA && P.ranura < 0);
    CHECK(pide("guarda la partida en la ranura 3") == JUG_GUARDA && P.ranura == 3);
    CHECK(pide("carga la partida de la ranura dos") == JUG_CARGA && P.ranura == 2);
    CHECK(pide("hazme un juego de Mega Drive de naves que disparan") == JUG_CREA && P.consola == JT_MD);
    CHECK(pide("hazme un juego de naves") == JUG_NADA);                        /* sin consola: el Programador de siempre */
    CHECK(pide("crea un juego de snake en python") == JUG_NADA);
    CHECK(pide("jugar al Sonic de la megadrive") == JUG_JUEGA && P.consola == JT_MD && !strcmp(P.titulo, "sonic"));
    CHECK(pide("juega a Bomberman en la PC Engine") == JUG_JUEGA && P.consola == JT_PCE && !strcmp(P.titulo, "bomberman"));
    CHECK(pide("pon el sonic de la sega genesis") == JUG_JUEGA && P.consola == JT_MD);
    CHECK(pide("pon un juego de atari 2600") == JUG_JUEGA && P.consola == JT_A26 && !P.titulo[0]);

    /* SOMA_729: en pantalla completa */
    CHECK(pide("quiero jugar al Sonic de Mega Drive en pantalla completa") == JUG_JUEGA && P.grande && P.consola == JT_MD && !strcmp(P.titulo, "sonic"));
    CHECK(pide("pon el ultimo juego a toda pantalla") == JUG_ULTIMO && P.grande);
    CHECK(pide("juega al tetris de game boy en grande") == JUG_JUEGA && P.grande && !strcmp(P.titulo, "tetris"));
    CHECK(pide("quiero jugar al Sonic de Mega Drive") == JUG_JUEGA && !P.grande);

    /* ---- puntuar */
    CHECK(pt("sonic", "Sonic The Hedgehog") > pt("sonic", "Sonic The Hedgehog 2"));
    CHECK(pt("sonic 2", "Sonic The Hedgehog 2") >= JUG_VALE && pt("sonic 2", "Sonic The Hedgehog") == 0);
    CHECK(pt("sonik", "Sonic The Hedgehog") >= JUG_VALE);                       /* con una falta */
    CHECK(pt("megaman 2", "Mega Man 2") >= JUG_SEGURO);                          /* juntas */
    CHECK(pt("spider man", "Spiderman") >= JUG_SEGURO);
    CHECK(pt("street fighter dos", "Street Fighter II") >= JUG_SEGURO);           /* "dos" y "II" */
    CHECK(pt("tetris", "Tetris") == 1000);
    CHECK(pt("zelda", "Super Mario World") == 0);
    CHECK(pt("mario land 2", "Super Mario Land") == 0);
    CHECK(pt("sonic y knuckles", "Sonic & Knuckles") >= JUG_SEGURO);
    CHECK(pt("sonic 1", "Sonic The Hedgehog") >= JUG_VALE);

    /* ---- contra el catalogo de verdad */
    int p, i;
    i = mejor(JT_MD, "sonic", &p); printf("   sonic (MD) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && !strcasecmp(jt_juego(i)->titulo, "Sonic The Hedgehog") && p >= JUG_VALE);
    i = mejor(JT_MD, "sonic 2", &p); printf("   sonic 2 (MD) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && strcasestr(jt_juego(i)->titulo, "Sonic The Hedgehog 2"));
    i = mejor(JT_GB, "mario land 2", &p); printf("   mario land 2 (GB) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && strstr(jt_juego(i)->titulo, "Mario Land 2"));
    i = mejor(-1, "street fighter 2", &p); printf("   street fighter 2 -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && strstr(jt_juego(i)->titulo, "Street Fighter II"));
    i = mejor(JT_NG, "metal slug", &p); printf("   metal slug (NG) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && !strcmp(jt_juego(i)->titulo, "Metal Slug"));
    i = mejor(JT_GBA, "zelda", &p); printf("   zelda (GBA) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && strstr(jt_juego(i)->titulo, "Zelda"));
    i = mejor(JT_SNES, "zelda", &p); printf("   zelda (SNES) -> %s (%d)\n", tit(i), p);
    CHECK(i >= 0 && strstr(jt_juego(i)->titulo, "Zelda"));
    i = mejor(-1, "tetris", &p); printf("   tetris -> %s (%s, %d)\n", tit(i), i >= 0 ? jt_consola(jt_juego(i)->consola)->nombre : "", p);
    CHECK(i >= 0 && p >= JUG_SEGURO);
    /* ---- SOMA_730_SINOPSIS: "de que va X" */
    CHECK(pide("¿De qué va el Sonic de Mega Drive?") == JUG_INFO && P.consola == JT_MD && !strcmp(P.titulo, "sonic"));
    CHECK(pide("háblame de Chrono Trigger") == JUG_INFO && !strcmp(P.titulo, "chrono trigger"));
    CHECK(pide("cuéntame algo del Metroid de NES") == JUG_INFO && P.consola == JT_NES && !strcmp(P.titulo, "metroid"));
    CHECK(pide("qué sabes de Golden Sun") == JUG_INFO && !strcmp(P.titulo, "golden sun"));
    CHECK(pide("¿qué es el juego Ecco the Dolphin?") == JUG_INFO && !strcmp(P.titulo, "ecco the dolphin"));
    CHECK(pide("enséñame la ficha de Streets of Rage 2") == JUG_INFO && !strcmp(P.titulo, "streets of rage 2"));
    CHECK(pide("ficha de Streets of Rage 2") == JUG_INFO && !strcmp(P.titulo, "streets of rage 2"));
    CHECK(pide("qué es TCP") == JUG_NADA);                                      /* sin "juego" ni consola, "que es" no es mio */
    CHECK(pide("de qué va la película Matrix") == JUG_NADA);
    CHECK(pide("cuéntame un chiste") == JUG_NADA);
    CHECK(pide("quiero jugar al Sonic") == JUG_JUEGA);                          /* jugar sigue siendo jugar */
    /* el resumen del catalogo: siempre escribe algo, y bien formado */
    { char rs[600]; int sin = 0, mal = 0;
      for (int k = 0; k < jt_n(); k++) {
          const struct jt_juego *j = jt_juego(k);
          uint32_t n = jt_resumen(j, rs, sizeof rs);
          if (j->sinopsis[0]) continue;
          sin++;
          if (n < 20 || rs[n - 1] != '.' || !strstr(rs, j->titulo) || !strstr(rs, jt_consola(j->consola)->nombre)) { if (mal++ < 3) printf("   resumen raro: %s\n", rs); }
      }
      printf("   %d juegos sin sinopsis escrita llevan el resumen del catalogo\n", sin);
      CHECK(sin > 0 && !mal); }
    { int i2 = mejor(JT_MD, "sonic", &p); char rs[600]; jt_resumen(jt_juego(i2), rs, sizeof rs); printf("   %s\n", rs);
      CHECK(strstr(rs, "Sonic The Hedgehog es un juego de plataformas para Mega Drive") != 0 || strstr(rs, "Sonic the Hedgehog es un juego de plataformas para Mega Drive") != 0); }
    TEST_MAIN_END("jugador_726");
}
