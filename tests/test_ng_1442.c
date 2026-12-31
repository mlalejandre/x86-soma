/* SOMA_1442_NEOGEO_PISADAS: un sonido en un cuadro de una animacion ("4*6+paso"): ponerlo con el raton, que suene cada vez que sale ese cuadro y ni una mas, otro nombre al efecto,
 * quitarlo, y lo que se dice cuando esta mal. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static void pon(const char *r, const char *t) { texto_pon(r, t, (uint32_t)strlen(t), 0); }
static int monta_(void) { vuelca(1); monta(M_JUGAR); (void)espera_monta(); return !g_nerr; }
/* cuantas veces empieza a sonar un canal sencillo en esos cuadros: "marca" es seco y suena solo ahi */
static int veces(int cuadros) { int n = 0, a = 1; for (int i = 0; i < cuadros; i++) { pasa(1); int v = 0; for (int c = 0; c < 3; c++) v |= N->son.reg[0][8 + c] & 15; if (v && !a) n++; a = v != 0; } return n; }
static const char *H = "personajes/heroe.txt";
static void linea_(const char *clave, const char *v) { dt_pon(H, clave, v); }
static int empieza_partida(void) { int va = 0; CK(monta_(), "se monta: %s", g_err_t[0]); { char no[96]; ruta_de(no, sizeof no, "niveles", g_lni.n[0]); (void)abre_nodo(no); } CK(pulsa(A_JUGAR_NIVEL, 0), "este nivel"); (void)espera_monta(); pasa(90); va = J.jugando; foto("282_jugando"); g_foco_juego = 1; return va; }

int main(void)
{
    prepara(); CK(nuevo_proy("plataformas"), "nuevo"); { char *t = malloc(strlen(TX("sonido/efectos.txt")) + 100); snprintf(t, strlen(TX("sonido/efectos.txt")) + 100, "%smarca: ssg golpe vol 15 c5*2\n", TX("sonido/efectos.txt")); pon("sonido/efectos.txt", t); free(t); }
    /* un nivel llano, sin nada ni nadie, y sin musica */
    { char no[96]; ruta_de(no, sizeof no, "niveles", g_lni.n[0]); dt_pon(no, "musica", 0); const char *t = TX(no); char *o = malloc(strlen(t) + 1); size_t k = 0; for (const char *p = t; *p; ) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) + 1 : strlen(p); const char *s = p; while (*s == ' ') s++; if (strncmp(s, "objeto ", 7) || strstr(s, "heroe")) if (strncmp(s, "zona ", 5)) { memcpy(o + k, p, l); k += l; } p += l; } o[k] = 0; pon(no, o); free(o); }
    /* con el raton: la animacion de andar, el segundo dibujo, y el altavoz */
    CK(abre_nodo(H), "el heroe"); if (g_pest != PE_ANIM) elige_pest(PE_ANIM, 0); CK(pulsa(A_ANIM, 1), "anda"); CK(pulsa(A_APASO, 1), "el segundo paso"); (void)neo_est_mouse(5, 5, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); CK(pulsa(A_ASON, 0) && g_pop.si, "el altavoz"); foto("280_menu"); int q = pop_de("marca"); CK(q >= 0 && pulsa(A_POP, q), "marca"); CK(strstr(TX(H), "\nanim anda: 2*6 3*6+marca 2*6 4*6\n") != 0, "%s", TX(H)); foto("281_puesto");
    CK(g_paso == 1 && pulsa(A_AMAS, 1) && strstr(TX(H), "2*6 3*7+marca 2*6"), "al cambiar lo que dura, sigue"); CK(pulsa(A_AMAS, -1), "como estaba"); { struct persj *p = pers_lee("heroe"); CK(p->nsn == 1 && p->p[1][1].s == 1 && !p->p[1][0].s, "leido"); }
    /* suena una vez en cada vuelta de 24 cuadros */
    CK(empieza_partida(), "jugando"); CK(strstr(P("salida/datos.ns"), "_ps_heroe: const u8[] = [0,0,0,S_MARCA,0,0,") && strstr(P("salida/datos.ns"), "sones=_ps_heroe"), "la tabla"); CK(veces(60) == 0, "quieto, nada"); t_boton = NG_DCHA; g_foco_juego = 1; int n = 0; for (int i = 0; i < 1; i++) n = veces(96); t_boton = 0; CK(n >= 3 && n <= 5, "andando, en cuatro vueltas: %d", n);
    /* en el ultimo cuadro de una que no se repite, una sola vez */
    linea_("anim quieto", "0*10 1*6+marca una"); CK(empieza_partida(), "jugando"); g_foco_juego = 1; (void)veces(30); n = veces(200); CK(n == 0, "se queda en el ultimo sin volver a sonar: %d", n); t_boton = NG_DCHA; (void)veces(4); t_boton = 0; n = veces(120); CK(n == 1, "y al volver a pararse, una vez: %d", n);
    linea_("anim quieto", "0*10 1*10+marca"); CK(empieza_partida(), "jugando"); g_foco_juego = 1; n = veces(200); CK(n == 10, "si se repite, en cada vuelta: %d", n); linea_("anim quieto", "0*120 1*6");
    /* otro nombre, y fuera */
    dt_pon(H, "suena salta", "marca"); { char no[96]; ruta_de(no, sizeof no, "niveles", g_lni.n[1]); char *t = malloc(strlen(TX(no)) + 100); snprintf(t, strlen(TX(no)) + 100, "zona 40 40 32 32: sonido marca; musica no\n%s", TX(no)); pon(no, t); free(t);
      CK(abre_nodo("sonido/efectos.txt"), "los efectos"); int k = -1; for (int i = 0; i < g_nef; i++) if (igual(g_ef[i].n, "marca")) k = i; CK(k >= 0 && pulsa(A_ESEL, k), "marca"); efe_nombre("marca", "pisada"); CK(strstr(TX(H), "3*6+pisada 2*6") && strstr(TX(H), "suena salta: pisada") && strstr(TX(no), "sonido pisada; musica no"), "cambiado en todas partes: %s", TX(H)); CK(monta_(), "y se monta: %s", g_err_t[0]);
      CK(pulsa(A_EOP, 3), "quitarlo"); CK(strstr(TX(H), "\nanim anda: 2*6 3*6 2*6 4*6\n") && !strstr(TX(H), "pisada"), "tambien de la animacion: %s", TX(H)); for (int i = 0; i < 4 && !strstr(TX(H), "pisada"); i++) { t_ms += 2000; ctrl(26); } }
    /* lo que esta mal */
    static const char *const M[][2] = { { "0*8+nohay", "efecto que se llame nohay" }, { "0*8+", "detr\303\241s del +" }, { "0*8 + marca", "esto sobra" } };
    for (int i = 0; i < 3; i++) { linea_("anim quieto", M[i][0]); (void)monta_(); int v = 0; for (int k = 0; k < g_nerr; k++) v |= strstr(g_err_t[k], M[i][1]) != 0; CK(v, "%d: %s", i, g_err_t[0]); } linea_("anim quieto", "0*8"); CK(monta_(), "y bien: %s", g_err_t[0]);
    { char *e = malloc(strlen(TX("sonido/efectos.txt")) + 100); snprintf(e, strlen(TX("sonido/efectos.txt")) + 100, "%sun_golpe_muy_largo: ssg golpe c5*2\n", TX("sonido/efectos.txt")); pon("sonido/efectos.txt", e); free(e); char t[1500], *o = t; o += snprintf(o, 20, "0*3"); for (int i = 0; i < 40; i++) o += snprintf(o, 40, " %d*%d+un_golpe_muy_largo", i % 8, 5 + i); linea_("anim otra", t); struct persj *p = pers_lee("heroe"); CK(p->np[7] == 41 && p->nsn == 2 && p->p[7][40].t == 44 && p->p[7][40].s, "una larga, entera: %d", p->np[7]); CK(monta_(), "y se monta: %s", g_err_t[0]); const char *z = strstr(P("salida/datos.ns"), "_ps_heroe: "); int k = 0; for (const char *y = z; z && *y && *y != '\n'; y++) k += !strncmp(y, "S_UN_GOLPE", 10); CK(k == 40, "los cuarenta: %d", k); }
    printf("%s Neo Geo, sonidos en las animaciones (1442): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
