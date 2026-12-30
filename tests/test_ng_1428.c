/* SOMA_1428_NEOGEO_LUCHA: los luchadores del juego de lucha son personajes: salen en el arbol, sus cajas de cada dibujo se ven y se mueven en Animaciones (eligiendo
 * el dibujo abajo), y el juego las usa: si a un golpe se le quita la caja, deja de dar. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (int)strlen(t)); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
/* struct Luchador: x 0, vida 16, est 19; cada uno ocupa TAM. Empieza un combate y pega punetazos pegado al otro: devuelve la vida que le queda al otro */
static int pelea(void)
{
    char v[300]; snprintf(v, sizeof v, "%s/salida/variables.txt", t_carp); const char *z = strstr(T(v), "s Luchador "); int tam = z ? atoi(z + 11) : 0; uint32_t q = sim_("quien"); if (!tam) return -1;
    cua(200, 0); cua(5, NG_START); cua(60, 0); cua(5, NG_START); cua(150, 0);
    for (int i = 0; i < 400 && (int16_t)l_(q + (uint32_t)tam + 0, 2) - (int16_t)l_(q, 2) > 44; i++) cua(1, NG_DCHA);
    int v0 = (int16_t)l_(q + (uint32_t)tam + 16, 2); for (int i = 0; i < 12; i++) { cua(3, NG_A); cua(22, 0); }
    return v0 - (int16_t)l_(q + (uint32_t)tam + 16, 2);
}
int main(void)
{
    prepara(); snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/duelo"); CK(!neo_proy_nuevo(&T_ES, "duelo", "lucha", &r_, err_, sizeof err_), "%s", err_);
    { char b[300]; snprintf(b, sizeof b, "%s/personajes/marina.txt", t_carp); CK(strstr(T(b), "golpe 9: 60 18 34 14") && strstr(T(b), "cuadro: 96x96"), "marina es un personaje, con la caja de su punetazo"); }
    CK(hace(), "se monta: %s", err_); int d1 = pelea(); CK(d1 > 0, "el punetazo de Marina da: quita %d", d1);
    /* sin la caja de golpe del dibujo del punetazo, deja de dar: el juego usa las cajas del personaje */
    { char b[300], t[4000]; snprintf(b, sizeof b, "%s/personajes/marina.txt", t_carp); snprintf(t, sizeof t, "%s", T(b)); char *p = strstr(t, "golpe 9: 60 18 34 14"); CK(p != 0, "la linea"); if (p) memcpy(p, "golpe 9: no         ", 20); pon("personajes/marina.txt", t); }
    CK(hace(), "otra vez: %s", err_); int d2 = pelea(); CK(d2 == 0, "sin caja, el punetazo no da: quita %d", d2);
    /* y con la caja mas corta, tampoco llega desde donde antes llegaba... pero pegado si */
    { char b[300], t[4000]; snprintf(b, sizeof b, "%s/personajes/marina.txt", t_carp); snprintf(t, sizeof t, "%s", T(b)); char *p = strstr(t, "golpe 9: no         "); if (p) memcpy(p, "golpe 9: 60 18 34 14", 20); p = strstr(t, "cuerpo: 32 12 32 80"); CK(p != 0, "el cuerpo"); pon("personajes/marina.txt", t);
      snprintf(b, sizeof b, "%s/personajes/roque.txt", t_carp); snprintf(t, sizeof t, "%s", T(b)); p = strstr(t, "cuerpo: 32 12 32 80"); if (p) memcpy(p, "cuerpo: 0 0 1 1    ", 19); pon("personajes/roque.txt", t); }
    CK(hace(), "y otra: %s", err_); int d3 = pelea(); CK(d3 == 0, "a Roque, con la caja en una esquina, el punetazo no le llega: quita %d", d3);
    /* ---- en el estudio: los luchadores estan en el arbol, y en Animaciones se elige un dibujo para ver y mover sus cajas */
    CK(nuevo_proy("lucha") && abre_nodo("personajes/marina.txt") && pulsa(A_PEST, PE_ANIM), "Marina, en Animaciones"); pinta(); foto("180_marina");
    CK(pulsa(A_ACAJA, 2) && g_csolo, "solo este dibujo"); g_tdesp = 9 * 62 - 100; pinta(); int n0 = pers_lee("marina")->np[g_anim]; CK(pulsa(A_ADIBUJO, 9) && g_cver == 9, "se elige el 9, el del punetazo"); pinta(); CK(g_cdib == 9 && pers_lee("marina")->np[g_anim] == n0, "se ve, y no se ha anadido a la animacion: %d pasos", pers_lee("marina")->np[g_anim]); foto("181_punetazo");
    { struct persj *q = pers_lee("marina"); CK(q->hcj[9] == 2 && q->cj[9][4] == 60 && q->cj[9][6] == 34, "con su caja de golpe: %d %d", q->cj[9][4], q->cj[9][6]); int zz = g_azoom, bx = g_aox + 60 * zz, by = g_aoy + 18 * zz; arrastra(bx + 3, by + 3, bx + 3 + 4 * zz, by + 3); CK(strstr(TX("personajes/marina.txt"), "golpe 9: 64 18 34 14\n") != 0, "se mueve: %.30s", strstr(TX("personajes/marina.txt"), "golpe 9")); }
    pasa(8); CK(g_nerr == 0, "y se monta: %s", g_msg); CK(pulsa(A_ACAJA, 2) && !g_csolo && g_cver == -1, "y al dejarlo, los dibujos de abajo vuelven a anadirse");
    printf("%s Neo Geo, la lucha con los editores (1428): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
