/* SOMA_1427_NEOGEO_ZONAS: las zonas de un nivel: al entrar el jugador pasa algo (una escena, otra musica, aparece alguien, la camara se queda quieta, se va a otro
 * nivel o a otro sitio, un punto de control, dano, o se avisa al codigo), una vez o cada vez; lo que se escribe mal se dice; y el editor de niveles las pone,
 * las mueve, las cambia y las quita. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (int)strlen(t)); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
static uint32_t TAM, ACT;
static int cuantos(int tipo) { int n = 0; for (uint32_t i = 0; i < 40; i++) { uint32_t a = ACT + i * TAM; n += l_(a, 1) && (int)l_(a + 1, 1) == tipo; } return n; }
static char niv_[9000];
static void nivel(const char *nom, const char *zonas) { char m[4000]; int k = 0; for (int y = 0; y < 14; y++) { for (int x = 0; x < 40; x++) k += snprintf(m + k, sizeof m - (size_t)k, y >= 12 ? " 1 " : " . "); m[k++] = '\n'; } m[k] = 0; snprintf(niv_, sizeof niv_, "titulo: Prueba\ncasillas: graficos/suelo.png\ntipos: 1-5=solido\nmapa: 40x14\n%sobjeto heroe 32 160\n%s", m, zonas); char r[80]; snprintf(r, sizeof r, "niveles/%s.txt", nom); pon(r, niv_); }
#define COD "import juego\navisos: u8\nultimo: u8\ndef mi_zona(n: u8):\n    avisos += 1\n    ultimo = n\n\ndef principal():\n    al_zona = mi_zona\n    juego_completo()\n"
int main(void)
{
    prepara(); snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/zonas"); CK(!neo_proy_nuevo(&T_ES, "zonas", "plataformas", &r_, err_, sizeof err_), "%s", err_);
    pon("salida/prueba.txt", "vivo\nnivel campo\n"); pon("codigo/principal.ns", COD);
    /* ---- andando hacia la derecha: un aviso al codigo, alguien que aparece y la camara quieta, y una zona que devuelve al principio cada vez */
    nivel("campo", "zona 96 0 16 224: sonido salto; avisa 7\nzona 160 0 16 224: aparece baboso 300 100; camara quieta\nzona 250 0 16 224 siempre: lleva 32 160\n");
    CK(hace(), "con zonas: %s", err_); cua(200, 0); TAM = l_(sim_("_robot_tam"), 2); ACT = sim_("actores"); uint32_t h = ACT, av = sim_("avisos"); CK(l_(h, 1) && (int16_t)l_(h + 8, 2) == 32 && !l_(av, 1) && cuantos(2) == 0, "al empezar, nada: x %d", (int16_t)l_(h + 8, 2));
    { int t1 = -1, t2 = -1, t3 = -1, x1 = 0, x2 = 0; for (int i = 0; i < 200 && t3 < 0; i++) { cua(1, NG_DCHA); int x = (int16_t)l_(h + 8, 2); if (t1 < 0 && l_(av, 1)) { t1 = i; x1 = x; } if (t2 < 0 && cuantos(2)) { t2 = i; x2 = x; } if (t2 >= 0 && t3 < 0 && x < x2 - 50) t3 = i; }
      CK(t1 >= 0 && x1 + 23 >= 96 && x1 + 9 <= 112 + 2 && l_(av, 1) == 1 && l_(sim_("ultimo"), 1) == 7, "avisa al entrar: en x %d, %u veces, con el %u", x1, l_(av, 1), l_(sim_("ultimo"), 1));
      CK(t2 > t1 && cuantos(2) == 1 && l_(sim_("_cam_quieta"), 1) == 1, "aparece uno, y la camara se queda: %d babosos", cuantos(2)); CK(t3 > t2 && (int16_t)l_(h + 8, 2) < 60, "y la tercera lo lleva al principio: x %d", (int16_t)l_(h + 8, 2)); }
    { int cam = (int16_t)l_(sim_("cam_x"), 2); for (int i = 0; i < 160; i++) cua(1, NG_DCHA); CK(l_(av, 1) == 1 && cuantos(2) <= 1, "las de una vez no se repiten: %u avisos", l_(av, 1)); CK((int16_t)l_(sim_("cam_x"), 2) == cam, "la camara no se ha movido: %d", (int16_t)l_(sim_("cam_x"), 2)); CK((int16_t)l_(h + 8, 2) < 200, "y la de siempre lo ha vuelto a llevar: x %d", (int16_t)l_(h + 8, 2)); }
    /* ---- un punto de control con dano, y a otro nivel */
    nivel("campo", "zona 96 0 16 224: guarda; dano 1\nzona 200 0 16 224: nivel jefe\n"); CK(hace(), "otras: %s", err_); cua(200, 0);
    for (int i = 0; i < 60 && !l_(sim_("_hay_control"), 1); i++) cua(1, NG_DCHA); CK(l_(sim_("_hay_control"), 1) == 1 && (int16_t)l_(sim_("_control_x"), 2) == 96 + 8 - 16 && l_(h + 24, 1) == 2, "guarda y quita una vida: control en %d, vida %u", (int16_t)l_(sim_("_control_x"), 2), l_(h + 24, 1));
    { int i = 0; for (; i < 300 && l_(sim_("nivel_actual"), 1) == 0; i++) cua(1, NG_DCHA); CK(l_(sim_("nivel_actual"), 1) == 2 && i < 200, "y pasa al nivel del jefe, sin esperar: %u, en %d cuadros", l_(sim_("nivel_actual"), 1), i); }
    /* ---- lo que se escribe mal, se dice */
    nivel("campo", "zona 96 0 16: avisa 1\n"); CK(!hace() && strstr(err_, "zona lleva x, y, ancho y alto"), "sin un numero: %s", err_);
    nivel("campo", "zona 96 0 16 224: baila\n"); CK(!hace() && strstr(err_, "no puede pasar baila"), "una accion que no hay: %s", err_);
    nivel("campo", "zona 96 0 16 224: escena nada\n"); CK(!hace() && strstr(err_, "ninguna escena que se llame nada"), "una escena que no hay: %s", err_);
    nivel("campo", "zona 96 0 16 224: aparece baboso\n"); CK(!hace() && strstr(err_, "aparece lleva el personaje y d"), "aparece sin sitio: %s", err_);
    nivel("campo", "zona 96 0 16 224 a veces: avisa 1\n"); CK(!hace() && strstr(err_, "siempre"), "ni una vez ni siempre: %s", err_);
    nivel("campo", "zona 96 0 16 224:\n"); CK(hace(), "una vacia no impide jugar: %s", err_); { char b[300]; snprintf(b, sizeof b, "%s/salida/informe.txt", t_carp); CK(strstr(T(b), "una zona en la que no pasa nada") != 0, "y el informe lo dice"); }
    nivel("campo", "zona 96 0 16 224 una vez: musica no; mata\n"); CK(hace(), "y bien escritas: %s", err_); cua(200, 0); for (int i = 0; i < 60; i++) cua(1, NG_DCHA); CK(l_(ACT + 3, 1) == 6 || !l_(ACT, 1) || l_(sim_("vidas"), 1) < 3, "mata");
    /* ---- una escena al pasar: el nivel se queda parado detras hasta que se acaba de leer */
    snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/zav"); CK(!neo_proy_nuevo(&T_ES, "zav", "aventura", &r_, err_, sizeof err_), "%s", err_); pon("salida/prueba.txt", "vivo\nnivel playa\n");
    { char r[200]; snprintf(r, sizeof r, "%s/niveles/playa.txt", t_carp); static char b[60000]; snprintf(b, sizeof b, "%szona 80 0 16 2000: escena cartel\n", T(r)); pon("niveles/playa.txt", b); }
    CK(hace(), "la playa con su zona: %s", err_); cua(240, 0); ACT = sim_("actores"); h = ACT; int x0 = (int16_t)l_(h + 8, 2); CK(l_(h, 1) && x0 < 60, "nora: %d", x0);
    { int letras0 = 0; for (int i = 0; i < 40 * 32; i++) letras0 += (N->vram[0x7000 + i] & 0xFF) > 32; int i = 0, xa = x0; for (; i < 120; i++) { cua(1, NG_DCHA); int x = (int16_t)l_(h + 8, 2); if (i > 20 && x == xa) break; xa = x; }
      cua(40, NG_DCHA); int letras = 0; for (int k = 0; k < 40 * 32; k++) letras += (N->vram[0x7000 + k] & 0xFF) > 32; CK(i < 120 && (int16_t)l_(h + 8, 2) == xa && letras > letras0 + 10, "se para a leer: x %d, %d letras mas", xa, letras - letras0);
      int q = 0; for (; q < 60 && (int16_t)l_(h + 8, 2) == xa; q++) { cua(3, NG_A); cua(12, NG_DCHA); } CK(q < 60 && (int16_t)l_(h + 8, 2) > xa, "y al acabar, sigue: %d pulsaciones", q);
      xa = (int16_t)l_(h + 8, 2); cua(30, NG_IZQ); cua(60, NG_DCHA); CK((int16_t)l_(h + 8, 2) > xa, "y no la vuelve a contar"); }
    /* ---- en el editor de niveles */
    CK(nuevo_proy("aventura") && abre_nodo("niveles/playa.txt") && pulsa(A_PEST, PE_MAPA), "el mapa de la playa"); pinta(); CK(pulsa(A_HMAPA, HM_ZONA) && g_hm == HM_ZONA, "la herramienta de zonas"); pinta(); foto("170_zonas");
    { struct niv *n = niv_lee("playa"); CK(n && n->nz == 0, "aun no hay ninguna"); int z = g_zoom, x0 = g_red.x + (160 - g_cx) * z / 4 + 3, y0 = g_red.y + (96 - g_cy) * z / 4 + 3, x1 = g_red.x + (200 - g_cx) * z / 4, y1 = g_red.y + (150 - g_cy) * z / 4;
      arrastra(x0, y0, x1, y1); n = niv_lee("playa"); CK(n && n->nz == 1 && n->z[0].x == 160 && n->z[0].y == 96 && n->z[0].w == 48 && n->z[0].h == 64 && g_zsel == 0, "marcada: %d %d %d %d", n->z[0].x, n->z[0].y, n->z[0].w, n->z[0].h); CK(g_pop.si && g_pop.n >= 10, "y pregunta que pasa: %d cosas", g_pop.n); pinta(); foto("171_que_pasa"); }
    { int k = -1; for (int i = 0; i < g_pop.n; i++) if (!strncmp(g_pop.it[i], "Contar una escena", 17)) k = i; CK(k >= 0 && pulsa(A_POP, k) && g_pop.si && g_zfase == 1, "una escena: cual"); k = -1; for (int i = 0; i < g_pop.n; i++) if (!strcmp(g_pop.it[i], "cartel")) k = i; CK(k >= 0 && pulsa(A_POP, k) && !g_pop.si, "el cartel"); CK(strstr(TX("niveles/playa.txt"), "zona 160 96 48 64: escena cartel\n") != 0, "escrita: %.50s", strstr(TX("niveles/playa.txt"), "zona ") ? strstr(TX("niveles/playa.txt"), "zona ") : "no"); }
    pinta(); CK(pulsa(A_ZONA, 0) && g_pop.si, "otra cosa mas"); { int k = -1; for (int i = 0; i < g_pop.n; i++) if (!strncmp(g_pop.it[i], "Que aparezca alguien", 20)) k = i; (void)pulsa(A_POP, k); k = -1; for (int i = 0; i < g_pop.n; i++) if (!strcmp(g_pop.it[i], "cangrejo")) k = i; CK(k >= 0 && pulsa(A_POP, k) && g_zdest, "que aparezca un cangrejo: donde"); pinta(); foto("172_donde");
      int z = g_zoom; (void)neo_est_click(g_red.x + (300 - g_cx) * z / 4, g_red.y + (120 - g_cy) * z / 4, 0, 0, (uint32_t)t_w, (uint32_t)t_h); (void)neo_est_mouse(g_red.x + 5, g_red.y + 5, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); const char *t = strstr(TX("niveles/playa.txt"), "zona "); CK(!g_zdest && t && strstr(t, "escena cartel; aparece cangrejo ") && niv_lee("playa")->nz == 1, "puesto donde se pulsa: %.70s", t ? t : "no"); }
    CK(pulsa(A_ZONA, 2) && strstr(TX("niveles/playa.txt"), "zona 160 96 48 64 siempre: escena cartel"), "cada vez"); CK(pulsa(A_ZONA, 1) && strstr(TX("niveles/playa.txt"), "zona 160 96 48 64: escena cartel"), "y otra vez una sola"); pinta(); foto("173_puesta");
    { int z = g_zoom, x0 = g_red.x + (170 - g_cx) * z / 4, y0 = g_red.y + (120 - g_cy) * z / 4; arrastra(x0, y0, x0 + 32 * z / 4, y0); struct niv *n = niv_lee("playa"); CK(n->z[0].x == 192 && n->z[0].y == 96 && strstr(TX("niveles/playa.txt"), "zona 192 96 48 64: escena cartel"), "se mueve arrastrando: %d", n->z[0].x);
      int cx = g_red.x + (192 + 48 - g_cx) * z / 4 - 1, cy = g_red.y + (96 + 64 - g_cy) * z / 4 - 1; arrastra(cx, cy, cx + 16 * z / 4, cy + 16 * z / 4); n = niv_lee("playa"); CK(n->z[0].w == 64 && n->z[0].h == 80, "y se estira por la esquina: %dx%d", n->z[0].w, n->z[0].h); }
    pinta(); CK(pulsa(A_ZONA, 100) && strstr(TX("niveles/playa.txt"), "zona 192 96 64 80: aparece cangrejo "), "se quita una de las cosas que pasan"); pasa(8); CK(g_nerr == 0, "y el juego se monta: %s", g_msg);
    CK(pulsa(A_DES, 0) && strstr(TX("niveles/playa.txt"), "escena cartel; aparece"), "deshacer la devuelve"); pinta();
    (void)neo_est_key('v'); pinta(); CK(g_hm == HM_COSAS, "con otra herramienta"); { int z = g_zoom; int no0 = niv_lee("playa")->no; (void)neo_est_key('h'); arrastra(g_red.x + (200 - g_cx) * z / 4, g_red.y + (120 - g_cy) * z / 4, g_red.x + (200 - g_cx) * z / 4 + 2, g_red.y + (120 - g_cy) * z / 4); CK(niv_lee("playa")->nz == 1 && niv_lee("playa")->no == no0, "las zonas no estorban"); }
    (void)neo_est_key('z'); pinta(); g_zsel = 0; CK(g_hm == HM_ZONA && pulsa(A_ZONA, 3) && !strstr(TX("niveles/playa.txt"), "zona ") && niv_lee("playa")->nz == 0, "y se quita entera");
    { char r[60]; snprintf(r, sizeof r, "niveles/playa.txt"); struct fich *f = fi(r); static char b[60000]; snprintf(b, sizeof b, "%szona 1 2 3\nzona 32 32 16 16: guarda\n", (const char *)f->d); fi_pon(r, (uint8_t *)strdup(b), (uint32_t)strlen(b), 0); pinta(); struct niv *n = niv_lee("playa"); CK(n->nz == 1, "una mal escrita a mano no se lee"); g_zsel = 0; (void)pulsa(A_ZONA, 2); CK(strstr(TX(r), "zona 1 2 3\n") && strstr(TX(r), "zona 32 32 16 16 siempre: guarda\n"), "pero tampoco se pierde al guardar"); }
    printf("%s Neo Geo, las zonas (1427): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
