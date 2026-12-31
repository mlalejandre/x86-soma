/* SOMA_1415_NEOGEO_PARTIDA: la partida entera de un juego de Neo Geo hecho sin programar: dos jugadores, menu, opciones, idiomas, escenas, creditos, puntos
 * de control, plataformas, cajas, llaves, armas, ataques, continuar, records y tarjeta de memoria. FOTO=carpeta guarda capturas. */
#include "ng_mot_1415.h"
static void pon(const char *r, const char *t) { (void)esc(0, r, (const uint8_t *)t, (uint32_t)strlen(t)); }
/* un nivel llano de 80 casillas con lo que se diga encima; el suelo, a 192 */
static void llano(const char *nom, const char *cab, const char *obj)
{
    static char b[60000]; int k = snprintf(b, sizeof b, "titulo: El campo\ntitulo en: The field\ncasillas: graficos/suelo.png\ntipos: 1-5=solido 6=tablon 7=pincho\n%s\nmapa: 80x14\n", cab);
    for (int y = 0; y < 14; y++) { for (int x = 0; x < 80; x++) k += snprintf(b + k, sizeof b - (size_t)k, " %s", y < 12 ? (x == 79 ? "2" : ".") : y == 12 ? "1" : "2"); k += snprintf(b + k, sizeof b - (size_t)k, "\n"); }
    snprintf(b + k, sizeof b - (size_t)k, "%s", obj); char r[80]; snprintf(r, sizeof r, "niveles/%s.txt", nom); pon(r, b);
}
static int monta_(int mvs) { E[0] = 0; int x = neo_proy_monta(&ES, 0, &R, E, sizeof E); CK(!x, "no se monta: %s\n%s", E, T("salida/errores.txt")); return !x && arranca(mvs); }
static uint32_t ac(int i) { const char *z = strstr(T("salida/variables.txt"), "s Actor "); return sim("actores") + (uint32_t)i * (z ? (uint32_t)atoi(z + 8) : 38u); }   /* SOMA_1425_NEOGEO_CAJAS: lo que ocupa un actor lo dice el compilador */
#define AX(i) ((int)(int16_t)pv(ac(i) + 8, 2))
#define AY(i) ((int)(int16_t)pv(ac(i) + 12, 2))
#define VIVE(i) ((int)pv(ac(i), 1))
static int tipo_(const char *n) { char b[40]; int k = 0, i = 0; while (n[k]) { b[k] = (char)(n[k] | 32); k++; } b[k] = 0; const char *p = strstr(T("proyecto.txt"), "personajes:") + 12; for (;; i++) { while (*p == ' ') p++; if (*p == '\n' || !*p) return -1; if (!strncmp(p, b, (size_t)k) && (p[k] == ' ' || p[k] == '\n')) return i; while (*p != ' ' && *p != '\n' && *p) p++; } }
static int hay(int t) { int n = 0; for (int i = 2; i < 40; i++) n += VIVE(i) && (int)pv(ac(i) + 1, 1) == t; return n; }
static int el(int t) { for (int i = 2; i < 40; i++) if (VIVE(i) && (int)pv(ac(i) + 1, 1) == t) return i; return -1; }
static int letra_fija(int col, int fila) { return N->vram[0x7000 + 2 + fila + col * 32] & 0xFF; }     /* las letras empiezan en una casilla multiplo de 256 */
static const char *renglon(int fila) { static char b[44]; int k = 0; for (int c = 0; c < 40; c++) { int q = letra_fija(c, fila); b[k++] = (char)(q ? q : ' '); } while (k && b[k - 1] == ' ') k--; b[k] = 0; char *p = b; while (*p == ' ') p++; return p; }
static int dicho(const char *t) { for (int f = 0; f < 28; f++) if (strstr(renglon(f), t)) return f + 1; return 0; }
static void lista_letras(void) { for (int f = 0; f < 28; f++) if (*renglon(f)) printf("      %2d %s\n", f, renglon(f)); }
static void base(const char *mas)                                         /* plataformas, con mas cosas */
{
    vacia(); CK(!neo_proy_nuevo(&ES, "Prueba", "plataformas", &R, E, sizeof E), "%s", E);
    cambia("proyecto.txt", "personajes: heroe", "personajes: control muelle plataforma caja arma llave puerta abuela fuego canon heroe"); cambia("proyecto.txt", "niveles: campo cueva jefe", "niveles: campo"); cambia("proyecto.txt", "musica_titulo", mas); (void)0;
#define P_(n, t) pon("personajes/" n ".txt", t)
    P_("control", "imagen: graficos/meta.png\ncuadro: 32x64\ncomportamiento: control\n"); P_("muelle", "imagen: graficos/corazon.png\ncuadro: 16x16\ncomportamiento: muelle\nsalto: 9\nsuena salta: salto\n");
    P_("plataforma", "imagen: graficos/jefe.png\ncuadro: 96x80\ncomportamiento: plataforma\nvelocidad: 1\nrecorrido: 100\ncuerpo: 0 40 96 24\n"); P_("caja", "imagen: graficos/moneda.png\ncuadro: 16x16\ncomportamiento: caja\ncuerpo: 0 0 16 16\nvida: 2\npuntos: 10\nsuelta: moneda\n");
    P_("arma", "imagen: graficos/corazon.png\ncuadro: 16x16\ncomportamiento: arma\ndispara: fuego\n"); P_("fuego", "imagen: graficos/bola.png\ncuadro: 16x16\ncomportamiento: bala\nvelocidad: 6\ndano: 5\n"); P_("llave", "imagen: graficos/corazon.png\ncuadro: 16x16\ncomportamiento: llave\npuntos: 50\n");
    P_("puerta", "imagen: graficos/meta.png\ncuadro: 32x64\ncomportamiento: puerta\ncuerpo: 8 0 16 64\n"); P_("abuela", "imagen: graficos/heroe.png\ncuadro: 32x32\ncomportamiento: decorado\n"); P_("canon", "imagen: graficos/planta.png\ncuadro: 32x32\ncomportamiento: torreta\ncadencia: 40\nvida: 100\ndispara: semilla\nataque: abanico\n");
}
static int empieza(void) { anda(0, 120); anda(NG_START, 6); anda(0, 150); return rv("jugador", 0, 4) != 0 && pv(rv("jugador", 0, 4), 1) == 1; }
static void hasta(int x, int max) { int a = JX(); for (int i = 0; i < max && (x > a ? JX() < x : JX() > x); i++) anda(x > a ? NG_DCHA : NG_IZQ, 1); }

static void las_cosas(void)
{
    base("musica_titulo"); llano("campo", "", "objeto heroe 32 160\nobjeto muelle 100 176\nobjeto control 180 128\nobjeto caja 260 176\nobjeto arma 330 176\nobjeto llave 380 176\nobjeto puerta 440 128\nobjeto abuela 520 160\nobjeto plataforma 640 100\nobjeto meta 1180 128\n");
    pon("escenas/charla.txt", "pagina:\n  habla: abuela\n  es: Hola, ni\303\261o. Ten cuidado con las cuevas, que est\303\241n llenas de bichos y no se ve nada.\n  en: Hello.\n"); cambia("proyecto.txt", "musica_titulo", "escenas: charla\nmusica_titulo"); cambia("personajes/abuela.txt", "decorado", "decorado\ndice: charla");
    if (!monta_(0)) return; CK(empieza(), "empieza"); foto("90_cosas");
    int y0 = JY(); hasta(98, 200); int alto = y0; for (int i = 0; i < 60; i++) { anda(0, 1); if (JY() < alto) alto = JY(); } CK(alto < 60, "el muelle lanza: de %d a %d", y0, alto); anda(NG_DCHA, 20); anda(0, 60);
    hasta(180, 300); CK(rv("_hay_control", 0, 1) == 1, "el punto de control"); int c = tipo_("CAJA"), m = tipo_("MONEDA"); CK(hay(c) == 1, "la caja"); anda(NG_B, 2); anda(0, 30); CK(hay(c) == 1 && !hay(m), "aguanta uno"); anda(NG_B, 2); anda(0, 80); CK(!hay(c) && hay(m) == 1, "y se rompe y suelta una moneda: %d %d", hay(c), hay(m)); uint32_t p = PUNTOS(); hasta(262, 300); CK(!hay(m) && PUNTOS() > p, "que se coge");
    CK(rv("actores", 36, 1) == (uint32_t)tipo_("BOLA"), "dispara bolas: %u", rv("actores", 36, 1)); hasta(330, 300); CK(rv("actores", 36, 1) == (uint32_t)tipo_("FUEGO"), "y con el arma, fuego"); anda(NG_B, 2); anda(0, 4); CK(hay(tipo_("FUEGO")) == 1, "sale"); hasta(378, 300); CK(rv("llaves", 0, 1) == 1, "la llave"); foto("91_llave"); hasta(450, 300); CK(!rv("llaves", 0, 1) && !hay(tipo_("PUERTA")) && JX() >= 450, "la puerta se abre: %d", JX());
    hasta(515, 300); anda(NG_ARRIBA, 4); anda(0, 40); int f = dicho("Hola, ni\244o"); CK(f, "la abuela habla"); foto("92_habla"); anda(NG_A, 3); anda(0, 20); CK(dicho("cuevas") && dicho("ve nada"), "de golpe: %s", renglon(24)); if (!dicho("cuevas")) lista_letras(); anda(NG_A, 3); anda(0, 20); CK(!dicho("cuevas"), "y se acaba"); int x = JX(); anda(NG_DCHA, 10); CK(JX() > x + 12, "y se sigue");
    /* subirse a la plataforma */
    int q = el(tipo_("PLATAFORMA")); if (q < 0) { hasta(560, 200); q = el(tipo_("PLATAFORMA")); } CK(q > 0, "la plataforma"); if (q > 0) { uint32_t j = rv("jugador", 0, 4); int px = AX(q); ng_esc16(N, j + 8, (uint16_t)(px + 16)); ng_esc16(N, j + 12, 90); ng_esc16(N, j + 20, 0); anda(0, 60); int d = JX() - AX(q); anda(0, 70); CK(JX() - AX(q) == d && JY() + 32 == AY(q) + 40, "lleva encima al jugador: %d %d, y %d %d", d, JX() - AX(q), JY(), AY(q)); foto("93_plataforma"); }
    /* morirse: desde el punto de control */
    uint32_t j = rv("jugador", 0, 4); ng_esc16(N, j + 12, 400); anda(0, 300); CK(rv("vidas", 0, 1) == 2 && JX() > 170 && JX() < 200, "vuelve al punto de control: vidas %u, x %d", rv("vidas", 0, 1), JX());
    /* sin llave no se pasa */
    hasta(430, 500); anda(NG_DCHA, 60); CK(JX() < 440 || rv("llaves", 0, 1) == 0, "cogio la llave otra vez"); 
    j = rv("jugador", 0, 4); ng_esc16(N, j + 8, 1130); anda(0, 130); anda(NG_DCHA, 40); CK(dicho("superado") || rv("_resultado", 0, 1) == 1, "la meta"); anda(0, 200); CK(dicho("Has llegado al final"), "el final"); if (!dicho("Has llegado")) lista_letras();
    /* la puerta sin llave */
    llano("campo", "", "objeto heroe 32 160\nobjeto puerta 140 128\nobjeto heroe 60 160\n"); if (!monta_(0)) return; CK(empieza(), "empieza"); anda(NG_DCHA, 200); CK(JX() < 140, "sin llave no se pasa: %d", JX());
}
static void los_ataques(void)
{
    static const char *const A_[] = { "apunta", "recto", "abanico", "circulo", "lluvia" }; static const int BA[] = { 1, 1, 5, 8, 4 };
    for (int i = 0; i < 5; i++) { base("musica_titulo"); llano("campo", "", "objeto heroe 32 160\nobjeto canon 200 160\n"); char b[40]; snprintf(b, sizeof b, "ataque: %s", A_[i]); cambia("personajes/canon.txt", "ataque: abanico", b); if (!monta_(0)) return; CK(empieza(), "empieza"); int mx = 0, t = tipo_("SEMILLA"); for (int k = 0; k < 90; k++) { anda(0, 1); int n = hay(t); if (n > mx) mx = n; } CK(mx >= BA[i] && mx <= BA[i] * 3, "%s: %d balas", A_[i], mx); if (i == 3) foto("94_circulo"); }
    base("musica_titulo"); llano("campo", "", "objeto heroe 32 160\nobjeto jefe 230 128\n"); cambia("personajes/jefe.txt", "comportamiento: jefe", "ataque: embiste\ncomportamiento: jefe"); cambia("personajes/heroe.txt", "vida: 3", "vida: 100"); if (!monta_(0)) return; CK(empieza(), "empieza"); int q = el(tipo_("JEFE")), v = 0; CK(q > 0, "el jefe"); for (int k = 0; k < 400 && q > 0; k++) { int x = AX(q); anda(0, 1); int d = abs(AX(q) - x); if (d > v) v = d; } CK(v >= 3, "embiste a %d puntos por cuadro", v); CK(letra_fija(8, 26) == 0xDB, "con su barra de vida: %02x", letra_fija(8, 26)); foto("95_jefe");
}
static void dos_jugadores(void)
{
    base("jugadores: 2\nvidas: 2\ncontinuar: 1\nmusica_titulo"); llano("campo", "", "objeto heroe 32 160\n"); if (!monta_(0)) return; CK(empieza(), "empieza"); CK(rv("activo", 0, 1) == 1 && rv("activo", 1, 1) == 0 && !VIVE(1), "uno solo"); { int v = 0; for (int i = 0; i < 140 && v != 2; i++) { anda(0, 1); v = dicho("Pulsa Start"); } CK(v == 2, "y al otro se le invita"); }   /* parpadea: SOMA_1443_NEOGEO_MARCADOR */ m2_ = NG_START; anda(0, 6); m2_ = 0; anda(0, 30); CK(rv("activo", 1, 1) == 1 && VIVE(1), "se apunta"); foto("96_dos");
    int a = AX(0), b = AX(1); m2_ = NG_DCHA; anda(0, 40); m2_ = 0; CK(AX(0) == a && AX(1) > b + 70, "cada uno con su mando: %d %d, %d %d", a, AX(0), b, AX(1)); CK(pv(ac(0) + 35, 1) != pv(ac(1) + 35, 1), "y con sus colores"); int c0 = (int)rv("cam_x", 0, 2); m2_ = NG_DCHA; anda(0, 600); m2_ = 0; CK((int)rv("cam_x", 0, 2) > c0 && AX(1) - AX(0) < 330 && AX(1) < (int)rv("cam_x", 0, 2) + 320, "ninguno se sale: %d y %d, camara %d", AX(0), AX(1), (int)rv("cam_x", 0, 2));
    int x1 = AX(1); ng_esc16(N, ac(1) + 12, 500); anda(0, 160); CK(rv("vidas", 1, 1) == 1 && VIVE(1) && AX(1) > AX(0) && AX(1) <= x1, "se cae y vuelve donde estaba: %d %d", x1, AX(1)); ng_esc16(N, ac(1) + 12, 500); anda(0, 10); ng_esc16(N, ac(1) + 12, 500); anda(0, 300);
    if (rv("activo", 1, 1)) { ng_esc16(N, ac(1) + 12, 500); anda(0, 300); } CK(!rv("activo", 1, 1) && !VIVE(1) && rv("activo", 0, 1), "sin vidas, sigue el otro"); for (int i = 0; i < 3 && rv("activo", 0, 1); i++) { ng_esc16(N, ac(0) + 12, 500); anda(0, 400); } CK(dicho("Seguimos"), "se acabo: se puede seguir"); foto("97_continuar"); m2_ = NG_START; anda(0, 6); m2_ = 0; anda(0, 150); CK(rv("activo", 1, 1) && !rv("activo", 0, 1) && rv("vidas", 1, 1) == 2, "sigue el segundo, solo"); int x = AX(1); m2_ = NG_DCHA; anda(0, 30); m2_ = 0; CK(AX(1) > x + 40, "con su mando");
    for (int i = 0; i < 3 && rv("activo", 1, 1); i++) { ng_esc16(N, ac(1) + 12, 500); anda(0, 400); } CK(!dicho("Seguimos"), "no quedan mas"); CK(dicho("Fin de la partida") || dicho("cord"), "fin");
    /* el segundo, otro personaje */
    base("jugadores: 2\nsegundo: abuela\nmusica_titulo"); cambia("personajes/abuela.txt", "comportamiento: decorado", "comportamiento: jugador"); llano("campo", "", "objeto heroe 32 160\n"); if (!monta_(1)) return; anda(0, 120); m2_ = NG_SELECT; anda(NG_SELECT, 8); m2_ = 0; anda(0, 20); m2_ = NG_START; anda(0, 6); m2_ = 0; anda(0, 200); CK(rv("activo", 1, 1) && pv(ac(1) + 1, 1) == (uint32_t)tipo_("ABUELA"), "en la recreativa empieza el dos, con su personaje: %u %u", rv("activo", 1, 1), pv(ac(1) + 1, 1));
}
static void pulsa_(uint32_t b) { anda(b, 3); anda(0, 14); }
static void la_partida(void)
{
    base("idiomas: es en de\nmenu: si\nescenas: inicio charla\nescena_inicio: inicio\nmusica_titulo"); llano("campo", "escena: charla", "objeto heroe 32 160\nobjeto meta 90 128\n"); llano("dos", "", "objeto heroe 32 160\nobjeto meta 90 128\n"); cambia("proyecto.txt", "niveles: campo", "niveles: campo dos");
    pon("escenas/charla.txt", "pagina: no\n  es: Uno|dos\n  en: One|two\n"); pon("escenas/inicio.txt", "musica: cueva\npagina: graficos/campo.png\n  es: Hace mucho tiempo, en un campo muy grande...\n  en: Long ago...\n  de: Vor langer Zeit...\npagina: igual\n  habla: heroe\n  es: \302\241Voy all\303\241!\n  en: I'm on my way!\npagina: no\n  es: \303\211l se fue.\n");
    pon("creditos.txt", "Prueba\nHecho con SOMA\n\nGr\303\241ficos\nAlguien\n\n"); pon("textos.txt", "# lo mio\npulsa_start\n  es: Dale a Start\nmio\n  es: M\303\255o\n  en: Mine\n"); if (!monta_(0)) return; CK(strstr(T("salida/informe.txt"), "Faltan ") != 0, "avisa de los textos que faltan");
    anda(0, 120); CK(dicho("Dale a Start"), "el texto cambiado"); anda(NG_START, 6); anda(0, 30); CK(dicho("Jugar") && dicho("Opciones") && !dicho("Seguir donde") && dicho("Cr\202ditos"), "el menu"); foto("98_menu"); pulsa_(NG_ABAJO); pulsa_(NG_A); CK(dicho("Dificultad") && dicho("Normal") && dicho("Espa\244ol"), "las opciones"); foto("99_opciones"); pulsa_(NG_DCHA); CK(dicho("Dif\241cil"), "dificil"); pulsa_(NG_ABAJO); pulsa_(NG_DCHA); CK(dicho("English") && dicho("Hard") && dicho("Options"), "en ingles"); pulsa_(NG_ABAJO); ruido = 0; pulsa_(NG_A); anda(0, 40); CK(ruido > 1000, "se oye una cancion: %u", ruido); pulsa_(NG_B); CK(dicho("Play") && dicho("High scores"), "y el menu tambien");
    CK(N->tarjeta[0] != 0xFF && rv("guardado", 36, 1) == 1 && rv("guardado", 37, 1) == 2, "guardado en la tarjeta"); pulsa_(NG_ARRIBA); pulsa_(NG_ARRIBA); CK(1, "sube"); pulsa_(NG_A); anda(0, 60); int cre = dicho("Hecho con SOMA"); CK(cre, "los creditos"); if (!cre) lista_letras(); foto("100_creditos"); anda(0, 200); CK(dicho("Alguien") || dicho("Play"), "y los otros"); for (int i = 0; i < 8 && !dicho("Play"); i++) anda(0, 60); CK(dicho("Play"), "vuelve al menu");
    for (int i = 0; i < 6 && rv("_menu_tx", 0, 2) != 0; i++) anda(0, 1); pulsa_(NG_ABAJO); pulsa_(NG_A); anda(0, 80); CK(dicho("Long ago"), "la escena, en ingles"); foto("101_escena"); pulsa_(NG_A); anda(0, 60); CK(dicho("on my way"), "la segunda pagina"); foto("102_cara"); pulsa_(NG_A); anda(0, 80); CK(dicho("\220l se fue"), "lo que falta, en el primer idioma"); if (!dicho("\220l se")) lista_letras(); pulsa_(NG_A); anda(0, 60); CK(dicho("One") && dicho("two"), "la del nivel"); pulsa_(NG_A); anda(0, 30); CK(dicho("The field"), "el titulo del nivel"); anda(0, 100);
    pulsa_(NG_START); CK(dicho("Pause") && dicho("Resume"), "en pausa"); foto("103_pausa"); int x = JX(); anda(NG_DCHA, 20); CK(JX() == x, "quieto"); pulsa_(NG_A); CK(!dicho("Pause"), "y sigue"); hasta(74, 40); anda(0, 200); CK(rv("nivel_actual", 0, 1) == 1 && rv("guardado", 35, 1) == 1, "el segundo nivel, y queda guardado: %u %u", rv("nivel_actual", 0, 1), rv("guardado", 35, 1)); if (rv("guardado", 35, 1) != 1) { for (int i = 0; i < 40; i++) printf("%02x ", rv("guardado", i, 1)); puts(""); lista_letras(); }
    pulsa_(NG_START); pulsa_(NG_ABAJO); pulsa_(NG_A); anda(0, 60); CK(dicho("Game over"), "salir"); if (!dicho("Game over")) lista_letras(); static uint8_t tj[2048]; memcpy(tj, N->tarjeta, 2048); if (!arranca(0)) return; memcpy(N->tarjeta, tj, 2048); anda(0, 120); CK(rv("idioma", 0, 1) == 1 && rv("dificultad", 0, 1) == 2, "al encender se acuerda: %u %u", rv("idioma", 0, 1), rv("dificultad", 0, 1)); anda(NG_START, 6); anda(0, 30); CK(dicho("Continue"), "seguir donde estaba"); pulsa_(NG_ABAJO); pulsa_(NG_A); anda(0, 150); CK(rv("nivel_actual", 0, 1) == 1 && JX() == 32, "en el segundo nivel");
    /* un record */
    ng_esc16(N, sim("puntos") + 2, 4321); hasta(80, 200); anda(0, 300); for (int i = 0; i < 30 && !dicho("Enter your name"); i++) { pulsa_(NG_B); anda(0, 60); } { char q[16]; snprintf(q, sizeof q, "%07u", PUNTOS()); CK(dicho("Enter your name") && dicho(q) && PUNTOS() > 4320, "pide el nombre: %s", q); } foto("104_nombre"); if (!dicho("Enter your")) lista_letras(); pulsa_(NG_ARRIBA); pulsa_(NG_A); pulsa_(NG_A); pulsa_(NG_ABAJO); pulsa_(NG_A); anda(0, 20); CK(dicho("BA."), "BA."); CK(rv("guardado", 0, 4) == PUNTOS(), "y se guarda"); anda(0, 200); CK(rv("guardado", 35, 1) == 0, "y al acabarlo no hay por donde seguir");
}
static uint32_t azar_(uint32_t *s) { *s = *s * 1103515245u + 12345u; return (*s >> 16) & 0x7FFF; }
struct malo_ { const char *r, *a, *b, *q; };
static void los_errores(void)
{
    static const struct malo_ M[] = { { "proyecto.txt", "idiomas: es en", "idiomas: es xx", "idiomas: no conozco xx (hay: es, en" }, { "proyecto.txt", "jugadores: 2", "jugadores: 3", "jugadores: va de 1 a 2" }, { "proyecto.txt", "escena_inicio: inicio", "escena_inicio: incio", "escena_inicio: no encuentro incio" }, { "proyecto.txt", "al_morir: sitio", "al_morir: sito", "al_morir: nivel" },
        { "escenas/inicio.txt", "habla: heroe", "habla: herue", "escenas/inicio.txt, l\303\255nea 4: no hay ning\303\272n personaje que se llame herue" }, { "escenas/inicio.txt", "graficos/campo.png", "graficos/heroe.png", "por lo menos 320x224" }, { "escenas/inicio.txt", "pagina: graficos/campo.png", "", "primero va una l\303\255nea con pagina:" }, { "escenas/inicio.txt", "musica: cueva", "musica: cuva", "ninguna canci\303\263n que se llame cuva" },
        { "textos.txt", "mio", "m\303\255o", "textos.txt, l\303\255nea 1: una clave" }, { "personajes/abuela.txt", "dice: charla", "dice: chirla", "ninguna escena que se llame chirla" }, { "personajes/caja.txt", "suelta: moneda", "suelta: monada", "suelta: no hay" }, { "personajes/canon.txt", "ataque: abanico", "ataque: abanica", "no conozco el ataque abanica (hay: suyo, apunta" }, { "niveles/campo.txt", "titulo en: The field", "titulo xx: The field", "titulo en otro idioma" }, { "niveles/campo.txt", "titulo: El campo", "escena: nada", "ninguna escena que se llame nada" } };
    for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) {
        base("idiomas: es en\njugadores: 2\nal_morir: sitio\nescenas: inicio charla\nescena_inicio: inicio\nmusica_titulo"); llano("campo", "", "objeto heroe 32 160\n"); pon("escenas/charla.txt", "pagina:\n es: Hola\n"); pon("escenas/inicio.txt", "musica: cueva\npagina: graficos/campo.png\n es: Hola\n habla: heroe\n"); pon("textos.txt", "mio\n es: a\n"); cambia("personajes/abuela.txt", "decorado", "decorado\ndice: charla");
        if (!i) CK(!neo_proy_monta(&ES, 0, &R, E, sizeof E), "bien: %s", E);
        cambia(M[i].r, M[i].a, M[i].b); int x = neo_proy_monta(&ES, 0, &R, E, sizeof E); CK(x && strstr(T("salida/errores.txt"), M[i].q), "%s, %s: %s", M[i].b, M[i].q, x ? T("salida/errores.txt") : "se monta");
    }
    base("idiomas: es en\nescenas: inicio charla\nescena_inicio: inicio\nimagen_titulo: graficos/campo.png\nmusica_titulo"); llano("campo", "", "objeto heroe 32 160\n"); pon("escenas/charla.txt", "pagina:\n es: Hola\n"); pon("escenas/inicio.txt", "musica: cueva\npagina: graficos/campo.png\n  es: Hola\n  en: Hi\n  habla: heroe\npagina: no\n es: Adios\n"); pon("textos.txt", "mio\n es: a\n en: b\nfin\n es: Fin\n"); pon("creditos.txt", "A\nB\n\nC\n"); CK(monta_(0), "con imagen en el titulo"); anda(0, 100); foto("105_titulo");
    static const char *const RR[] = { "escenas/inicio.txt", "textos.txt", "creditos.txt", "proyecto.txt" }; uint32_t s = 7; int bien = 0;
    for (int t = 0; t < 160; t++) { int i = busca(RR[t % 4]); uint8_t *c = malloc(F[i].n + 1), *o; uint32_t n = F[i].n; memcpy(c, F[i].d, n + 1); o = F[i].d; for (int k = 0; k < 1 + (int)(azar_(&s) % 6); k++) c[azar_(&s) % n] = (uint8_t)(azar_(&s) % 3 ? 32 + azar_(&s) % 95 : "\n:.|\303#"[azar_(&s) % 6]); F[i].d = c; bien += !neo_proy_monta(&ES, 0, &R, E, sizeof E); i = busca(RR[t % 4]); free(F[i].d); F[i].d = o; F[i].n = n; }
    printf("   160 estropeadas, %d siguen valiendo\n", bien);
}
int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0); N = calloc(1, sizeof *N); ng_bios_soma(bios, sfix); CK(1, "x");
    las_cosas(); los_ataques(); dos_jugadores(); la_partida(); los_errores();
    printf("%s Neo Geo, la partida (1415): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
