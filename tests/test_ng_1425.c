/* SOMA_1425_NEOGEO_CAJAS: las cajas de cada dibujo (por donde le dan y por donde pega, que cambian con la animacion), los personajes de mas de 15 colores
 * (una paleta por casilla de 16x16, hasta ocho), la cola de paletas sin perder ninguna, y lo que ocupa un actor, que el explorador se lo pregunta al motor */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t rom_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->p[(d++ ^ 1) & 0xFFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (int)strlen(t)); }
static void png(const char *rel, const uint32_t *px, int w, int h) { size_t cap = (size_t)(w * h) * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(w, h)); size_t k = png_encode_rgb(px, w, h, o, cap, wk); char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, o, (int)k); free(o); free(wk); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
static const char *inf(void) { char b[300]; snprintf(b, sizeof b, "%s/salida/informe.txt", t_carp); return T(b); }
static uint32_t TAM, ACT;
static uint32_t actor(int tipo) { for (uint32_t i = 0; i < 40; i++) { uint32_t a = ACT + i * TAM; if (l_(a, 1) && (int)l_(a + 1, 1) == tipo) return a; } return 0; }
#define MAG 0x00FF00FFu
/* el arco: dos dibujos de 32x32; en el primero cada casilla de 16x16 tiene diez colores suyos (cuarenta en total); el segundo repite los de la primera casilla */
static uint32_t arco_px[64 * 32];
static uint32_t color(int casilla, int k) { return 0xFF000000u | (uint32_t)(40 + casilla * 56) << 16 | (uint32_t)(16 + k * 24) << 8 | (uint32_t)(248 - k * 16 - casilla * 8); }
static void arco(void) { for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) { int c = x < 32 ? (x / 16) * 2 + y / 16 : 0, k = ((x & 15) + (y & 15) * 3) % 10; arco_px[y * 64 + x] = (x & 15) == 15 && (y & 15) < 4 ? MAG : color(c, k); } }
static char niv_[8000];
static void nivel(const char *objetos) { char m[4000]; int k = 0; for (int y = 0; y < 14; y++) { for (int x = 0; x < 24; x++) k += snprintf(m + k, sizeof m - (size_t)k, y >= 12 ? " 1 " : " . "); m[k++] = '\n'; } m[k] = 0; snprintf(niv_, sizeof niv_, "titulo: Prueba\ncasillas: graficos/suelo.png\ntipos: 1-5=solido\nmapa: 24x14\n%s%s", m, objetos); pon("niveles/campo.txt", niv_); }
static uint32_t liso[96 * 32];
#define HEROE "imagen: graficos/heroe.png\ncuadro: 32x32\ncomportamiento: jugador\nvelocidad: 2\nsalto: 6\nvida: 3\ncadencia: 30\ncuerpo: 9 4 14 28\ngolpe: 24 12 8 8\nanim quieto: 0*120 1*6\nanim anda: 2*6 3*6 2*6 4*6\nanim salta: 4*8\nanim ataca: 5*10 6*10\nanim herido: 6*8\nanim muere: 6*20 7*60 una\n"
#define PROY "nombre: Cajas\nnumero: 8001\ngenero: plataformas\ncodigo: codigo/principal.ns\npersonajes: heroe %s\nniveles: campo\n"
int main(void)
{
    prepara(); snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/cajas"); CK(!neo_proy_nuevo(&T_ES, "cajas", "plataformas", &r_, err_, sizeof err_), "%s", err_);
    pon("salida/prueba.txt", "vivo\nnivel campo\n"); char b[900];
    /* ---- varias paletas: el arco se ve con sus cuarenta colores, del derecho y en espejo */
    arco(); png("graficos/arco.png", arco_px, 64, 32); pon("personajes/arco.txt", "imagen: graficos/arco.png\ncuadro: 32x32\ncomportamiento: decorado\nanim quieto: 0*30 1*30\n");
    snprintf(b, sizeof b, PROY, "arco"); pon("proyecto.txt", b); pon("personajes/heroe.txt", HEROE); nivel("objeto heroe 32 160\nobjeto arco 96 96\n");
    CK(hace(), "con el arco: %s", err_); CK(strstr(inf(), "arco.png tiene 40 colores: usa 4 paletas") != 0, "lo dice el informe: %s", strstr(inf(), "arco") ? strstr(inf(), "arco") : inf());
    cua(300, 0); TAM = l_(sim_("_robot_tam"), 2); ACT = sim_("actores"); CK(TAM == 50, "un actor ocupa %u", TAM); uint32_t a = actor(1); CK(a != 0, "el arco esta"); if (!a || TAM != 50) return 1; CK(l_(sim_("perdidos"), 2) < 3, "sin perder cuadros");
    { int cam = (int16_t)l_(sim_("cam_x"), 2), cy = (int16_t)l_(sim_("cam_y"), 2), mal = 0, hay = 0; uint32_t ve[40], de[40]; int nv = 0;
      while (l_(a + 4, 1) != 0 || l_(a + 5, 1) < 3) cua(1, 0);              /* en su primer dibujo */
      for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { uint32_t s = arco_px[y * 64 + x], p = N->pantalla[(96 - cy + y) * 320 + 96 - cam + x] & 0xFFFFFF; if (s == MAG) continue; hay++; int k = 0; while (k < nv && de[k] != s) k++; if (k == nv) { if (nv < 40) { de[nv] = s; ve[nv++] = p; } } else if (ve[k] != p) mal++; }
      int rep = 0; for (int i = 0; i < nv; i++) for (int j = i + 1; j < nv; j++) rep += ve[i] == ve[j];
      CK(hay > 900 && nv == 40 && !mal && !rep, "los cuarenta colores, cada uno el suyo: %d puntos, %d colores, %d cambiados, %d repetidos", hay, nv, mal, rep);
      N->ram[(a + 2) & 0xFFFF] = 1; cua(4, 0); while (l_(a + 4, 1) != 0 || l_(a + 5, 1) < 3) cua(1, 0); mal = 0;
      for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { uint32_t s = arco_px[y * 64 + 31 - x], p = N->pantalla[(96 - cy + y) * 320 + 96 - cam + x] & 0xFFFFFF; if (s == MAG) continue; int k = 0; while (k < nv && de[k] != s) k++; mal += k == nv || ve[k] != p; }
      if (mal && getenv("VER")) { printf("espejo=%u\n", l_(a + 2, 1)); for (int q = 1; q < 40; q++) if ((N->vram[0x8200 + q] & 0x3F) && N->vram[0x8400 + q] >> 7 < 320) printf("s%d x=%d y=%d: %04X %04X %04X %04X\n", q, N->vram[0x8400 + q] >> 7, 496 - (N->vram[0x8200 + q] >> 7), N->vram[q * 64], N->vram[q * 64 + 1], N->vram[q * 64 + 2], N->vram[q * 64 + 3]); for (int y = 0; y < 32; y += 4) { for (int x = 0; x < 32; x++) { uint32_t p = N->pantalla[(96 - cy + y) * 320 + 96 - cam + x] & 0xFFFFFF; int k = 0; while (k < nv && ve[k] != p) k++; printf("%c", k == nv ? '.' : 'A' + k); } printf("   "); for (int x = 0; x < 32; x++) { uint32_t q = arco_px[y * 64 + 31 - x]; int k = 0; while (k < nv && de[k] != q) k++; printf("%c", k == nv ? '.' : 'A' + k); } printf("\n"); } }
      CK(!mal, "y en espejo, cada casilla con su paleta: %d mal", mal);
      while (l_(a + 4, 1) != 1 || l_(a + 5, 1) < 3) cua(1, 0); mal = 0;       /* el segundo dibujo: todo con la paleta de la primera casilla */
      for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { uint32_t s = arco_px[y * 64 + 32 + 31 - x], p = N->pantalla[(96 - cy + y) * 320 + 96 - cam + x] & 0xFFFFFF; if (s == MAG) continue; int k = 0; while (k < nv && de[k] != s) k++; mal += k == nv || ve[k] != p; }
      CK(!mal, "el segundo dibujo: %d mal", mal); }
    /* ---- las cajas de cada dibujo: el heroe pega solo en el segundo dibujo de su ataque */
    for (int i = 0; i < 96 * 32; i++) liso[i] = 0xFF2060C0u; png("graficos/poste.png", liso, 16, 32); png("graficos/guardia.png", liso, 96, 32);
#define POSTE "imagen: graficos/poste.png\ncuadro: 16x32\ncomportamiento: torreta\nvida: 9\ndano: 0\ncuerpo: 0 0 16 32\nanim quieto: 0*60\n"
    pon("personajes/poste.txt", POSTE); pon("personajes/heroe.txt", HEROE "golpe 5: no\ngolpe 6: 24 12 8 8\n"); snprintf(b, sizeof b, PROY, "poste"); pon("proyecto.txt", b); nivel("objeto heroe 32 160\nobjeto poste 58 160\n");
    CK(hace(), "con el poste: %s", err_); cua(300, 0); uint32_t h = actor(0), p = actor(1); CK(h && p && l_(h + 24, 1) == 3 && l_(p + 24, 1) == 9, "el heroe y el poste, enteros: %u %u", l_(h + 24, 1), l_(p + 24, 1)); if (!h || !p) return 1;
    { int antes = 0, en0 = 0, en1 = 0, v0 = (int)l_(p + 24, 1); cua(1, NG_B); for (int i = 0; i < 40; i++) { int an = (int)l_(h + 3, 1), cq = (int)l_(h + 4, 1), v = (int)l_(p + 24, 1); if (v < v0) { if (an == 4 && cq == 1) en1++; else if (an == 4) en0++; else antes++; v0 = v; } cua(1, 0); }
      CK(en1 == 1 && !en0 && !antes && l_(p + 24, 1) == 8, "le da en el dibujo que tiene golpe, y no en el otro: %d %d %d, vida %u", en1, en0, antes, l_(p + 24, 1));
      CK(rom_(l_(h + 38, 4) + 6, 1) == 0 || l_(h + 3, 1) != 4, "la caja que lleva el actor"); CK(l_(h + 24, 1) == 3, "y el poste, que no hace dano, no le quita vida al tocarlo"); }
    /* al poste solo se le puede dar en el pie: el golpe, que va mas alto, no le llega */
    pon("personajes/poste.txt", POSTE "cuerpo 0: 0 28 16 4\n"); CK(hace(), "el poste, con su caja: %s", err_); cua(300, 0); h = actor(0); p = actor(1); CK(h && p, "otra vez"); cua(1, NG_B); cua(45, 0); CK(l_(p + 24, 1) == 9, "no le da: %u", l_(p + 24, 1));
    CK(rom_(l_(p + 38, 4), 4) == 0x001C1004, "su caja es la del dibujo: %08X", rom_(l_(p + 38, 4), 4)); CK(rom_(l_(h + 38, 4), 4) == 0x09040E1C, "y la del heroe, la de siempre: %08X", rom_(l_(h + 38, 4), 4));
    /* un enemigo que pega con su caja de golpe: solo en el dibujo que la tiene, y mirando hacia el jugador */
    pon("personajes/guardia.txt", "imagen: graficos/guardia.png\ncuadro: 32x32\ncomportamiento: torreta\nvida: 5\ndano: 1\ncadencia: 60\ncuerpo: 12 0 16 32\nanim quieto: 0*60\nanim ataca: 1*12 2*12\ngolpe 2: 16 8 40 8\n");
    snprintf(b, sizeof b, PROY, "guardia"); pon("proyecto.txt", b); nivel("objeto heroe 40 160\nobjeto guardia 72 160\n"); CK(hace(), "con el guardia: %s", err_); cua(200, 0); h = actor(0); uint32_t g = actor(1); CK(h && g, "el guardia"); if (!h || !g) return 1;
    { int en2 = 0, otro = 0, v0 = (int)l_(h + 24, 1); for (int i = 0; i < 400 && l_(h + 24, 1) > 0 && l_(h + 3, 1) != 6; i++) { int v = (int)l_(h + 24, 1); if (getenv("VER") && (i % 6 == 0 || v < v0)) printf("g: x=%d anim=%u cuadro=%u espejo=%u caja=%06X ka=%u | h: x=%d vida=%u inm=%u\n", (int16_t)l_(g + 8, 2), l_(g + 3, 1), l_(g + 4, 1), l_(g + 2, 1), l_(g + 38, 4), l_(g + 46, 1), (int16_t)l_(h + 8, 2), l_(h + 24, 1), l_(h + 6, 1)); if (v < v0) { v0 = v; if (l_(g + 3, 1) == 4 && l_(g + 4, 1) == 1 && l_(g + 2, 1) == 1) en2++; else otro++; } cua(1, 0); }
      CK(en2 >= 1 && !otro, "pega en su segundo dibujo, vuelto hacia el heroe: %d bien, %d fuera de sitio, vida %u", en2, otro, l_(h + 24, 1)); }
    /* lo que no se entiende, se dice */
    pon("personajes/guardia.txt", "imagen: graficos/guardia.png\ncuadro: 32x32\ncomportamiento: torreta\nanim quieto: 0*60\ncuerpo 1: 3 4\n"); CK(!hace() && strstr(err_, "cuatro n") && strstr(err_, "guardia"), "una caja mal escrita: %s", err_);
    pon("personajes/guardia.txt", "imagen: graficos/guardia.png\ncuadro: 32x32\ncomportamiento: torreta\nanim quieto: 0*60\ncuerpo 1: 3 4 200 40\ngolpe 2: no\ngolpe 1: 0 0 255 255\n"); CK(hace(), "y bien escritas, hasta 255: %s", err_);
    /* ---- cien paletas puestas en un cuadro: no se pierde ninguna (antes, a partir de la 64) */
    { static char cod[1400]; snprintf(cod, sizeof cod, "import motor\ntabla: u16[100][16]\nhecho: u16\ndef principal():\n    for i in range(100):\n        for j in range(16):\n            tabla[i][j] = i * 16 + j + 1\n    pon_paletas(100, &tabla[0][0], 100)\n    hecho = 1\n    while True: espera_cuadro()\n");
      snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/cien"); int x = neo_proy_nuevo(&T_ES, "cien", "vacio", &r_, err_, sizeof err_); pon("codigo/principal.ns", cod); if (!x) x = neo_proy_hace(5, &T_ES, &r_, err_, sizeof err_); CK(!x, "cien paletas: %s", err_); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); CK(!x && t_carga(ne), "se carga");
      cua(40, 0); int mal = 0; for (int i = 0; i < 100; i++) for (int j = 0; j < 16; j++) mal += N->pal[0][(100 + i) * 16 + j] != (uint16_t)(i * 16 + j + 1); CK(l_(sim_("hecho"), 2) == 1 && !mal, "las cien: %d colores mal", mal); }
    /* ---- el editor de dibujo cuenta las paletas igual que el montaje */
    { uint32_t *px0 = g_px; int w0 = g_pw, h0 = g_ph; static uint32_t q[64 * 32]; for (int i = 0; i < 64 * 32; i++) q[i] = arco_px[i] == MAG ? 0 : arco_px[i]; g_px = q; g_pw = 64; g_ph = 32; CK(pix_paletas() == 4, "el arco pide cuatro: %d", pix_paletas());
      for (int i = 0; i < 16; i++) q[i] = 0xFF000000u | (uint32_t)(i * 9 + 3); CK(pix_paletas() == 0, "una casilla con mas de 15 colores no cabe: %d", pix_paletas()); g_px = px0; g_pw = w0; g_ph = h0; }
    /* ---- en el estudio: en Animaciones, con "Solo este dibujo", la caja que se mueve es la del dibujo que se ve */
    CK(nuevo_proy("plataformas") && abre_nodo("personajes/heroe.txt") && pulsa(A_PEST, PE_ANIM), "las animaciones"); (void)pulsa(A_ANIM, 4); pinta(); struct persj *q = pers_lee("heroe"); CK(q && q->np[4] == 1 && q->p[4][0].d == 5, "el ataque del heroe: el dibujo 5");
    CK(pulsa(A_ACAJA, 2) && g_csolo && g_apara, "solo este dibujo: se para en el"); pinta(); CK(g_cdib == 5, "se ve el 5: %d", g_cdib); foto("90_cajas_dibujo"); q = pers_lee("heroe");
    { int zz = g_azoom, bx = g_aox + q->g[0] * zz, by = g_aoy + q->g[1] * zz; arrastra(bx + 3, by + 3, bx + 3 - 4 * zz, by + 3 + 2 * zz); const char *t = TX("personajes/heroe.txt"); CK(strstr(t, "golpe 5: 20 14 8 8\n") && strstr(t, "golpe: 24 12 8 8\n"), "el golpe del dibujo 5, y el de los demas sigue igual: %.40s", strstr(t, "golpe 5") ? strstr(t, "golpe 5") : "no esta"); }
    pinta(); q = pers_lee("heroe"); CK(q->hcj[5] == 2 && q->cj[5][4] == 20 && q->cj[5][6] == 8, "leido"); CK(zona_de(A_ACAJA, 3) >= 0, "se puede volver a las de todos"); q = pers_lee("heroe");
    { int zz = g_azoom, bx = g_aox + q->c[0] * zz, by = g_aoy + q->c[1] * zz; arrastra(bx + 6, by + 40, bx + 6 + 3 * zz, by + 40); const char *t = TX("personajes/heroe.txt"); CK(strstr(t, "cuerpo 5: 12 4 14 28\n") && strstr(t, "cuerpo: 9 4 14 28\n"), "y su cuerpo: %.40s", strstr(t, "cuerpo 5") ? strstr(t, "cuerpo 5") : "no esta"); }
    CK(pulsa(A_ACAJA, 1) && strstr(TX("personajes/heroe.txt"), "golpe 5: no\n"), "sin golpe en este dibujo"); pinta(); CK(zona_de(A_ACAJA, 0) >= 0 && pulsa(A_ACAJA, 0) && strstr(TX("personajes/heroe.txt"), "golpe 5: 24 12 8 8\n"), "y otra vez con el: %.30s", strstr(TX("personajes/heroe.txt"), "golpe 5")); foto("91_cajas_suyas");
    pasa(8); CK(g_nerr == 0, "y el juego se monta con ellas: %s", g_msg);
    CK(pulsa(A_ACAJA, 3) && !strstr(TX("personajes/heroe.txt"), "golpe 5") && !strstr(TX("personajes/heroe.txt"), "cuerpo 5"), "como los demas: se quitan las dos"); CK(pulsa(A_ACAJA, 2) && !g_csolo, "y se deja de mover solo las de un dibujo");
    pinta(); q = pers_lee("heroe"); { int zz = g_azoom, bx = g_aox + q->c[0] * zz, by = g_aoy + q->c[1] * zz; arrastra(bx + 6, by + 40, bx + 6 + 1 * zz, by + 40); CK(strstr(TX("personajes/heroe.txt"), "cuerpo: 10 4 14 28\n") && !strstr(TX("personajes/heroe.txt"), "cuerpo 5"), "ahora se mueve la de todos"); }
    printf("%s Neo Geo, cajas por dibujo y varias paletas (1425): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
