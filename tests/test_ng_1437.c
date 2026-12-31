/* SOMA_1437_NEOGEO_GOLPES: los golpes de los luchadores se hacen y se cambian en el estudio (pestana Golpes) y el motor de lucha los usa: boton, direcciones, dano, cajas,
 * encadenar, lanzar, cubrirse, tumbar. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (int)strlen(t)); }
static void cambia(const char *rel, const char *de, const char *a) { char b[300]; static char o[9000]; snprintf(b, sizeof b, "%s/%s", t_carp, rel); const char *t = T(b), *p = strstr(t, de); CK(p != 0, "en %s no esta: %s", rel, de); if (!p) return; snprintf(o, sizeof o, "%.*s%s%s", (int)(p - t), t, a, p + strlen(de)); pon(rel, o); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
static const char *informe(void) { char b[300]; snprintf(b, sizeof b, "%s/salida/informe.txt", t_carp); return T(b); }
/* struct Luchador: x 0, y 4, vida 16, est 19, golpe 21, combo despues */
static uint32_t Q; static int tam;
static int X(int i) { return (int16_t)l_(Q + (uint32_t)(i * tam), 2); }
static int V(int i) { return (int16_t)l_(Q + (uint32_t)(i * tam) + 16, 2); }
static int E(int i) { return (int)l_(Q + (uint32_t)(i * tam) + 19, 1); }
static int G(int i) { return (int)l_(Q + (uint32_t)(i * tam) + 21, 1); }
enum { LIBRE, SALTA, AGACHA, PEGA, HERIDO, CUBRE, VUELA, TIRADO };
static void entrenar(void) { char v[300]; snprintf(v, sizeof v, "%s/salida/variables.txt", t_carp); const char *z = strstr(T(v), "s Luchador "); tam = z ? atoi(z + 11) : 0; Q = sim_("quien"); CK(tam > 40, "lo que ocupa: %d", tam); cua(200, 0); }
static void recoloca(void) { cua(4, 0); cua(4, NG_START); cua(70, 0); }
static void foto_ng(const char *n) { const char *d = getenv("FOTO"); if (!d) return; char b[300]; snprintf(b, sizeof b, "%s/%s.ppm", d, n); FILE *f = fopen(b, "wb"); if (!f) return; fprintf(f, "P6 320 224 255\n"); for (int i = 0; i < 320 * 224; i++) { uint32_t p = N->pantalla[i]; fputc((int)(p >> 16 & 255), f); fputc((int)(p >> 8 & 255), f); fputc((int)(p & 255), f); } fclose(f); }
static void cerca(int d) { for (int i = 0; i < 300 && X(1) - X(0) > d; i++) cua(1, NG_DCHA); cua(8, 0); }
int main(void)
{
    prepara(); snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/duelo"); CK(!neo_proy_nuevo(&T_ES, "duelo", "lucha", &r_, err_, sizeof err_), "%s", err_);
    { char b[300]; snprintf(b, sizeof b, "%s/salida", t_carp); vfs_unid_mkdir(b); } pon("salida/prueba.txt", "vivo\nentrena marina\n");
    CK(hace(), "se monta: %s", err_); CK(!strstr(informe(), "no pega") && !strstr(informe(), "no sale nunca"), "los golpes de la plantilla estan bien"); entrenar();
    CK(X(0) < X(1) && V(0) == 96 && V(1) == 96, "a entrenar: %d %d, %d %d", X(0), X(1), V(0), V(1)); foto_ng("200_entrena");
    /* de lejos no llega; de cerca, si; y quita lo que dice su ficha */
    cua(3, NG_A); cua(30, 0); CK(V(1) == 96, "de lejos, el punetazo no llega"); cerca(56); cua(2, NG_A); CK(E(0) == PEGA && G(0) == 0, "punetazo: %d %d", E(0), G(0)); cua(8, 0); CK(V(1) == 90 && E(1) == HERIDO, "quita 6: %d", V(1));
    /* encadenar: punetazo, patada y ola, cada uno cortando el anterior */
    recoloca(); cerca(52); cua(2, NG_A); cua(4, 0); int a = V(1); cua(2, NG_B); CK(a == 90 && E(0) == PEGA && G(0) == 1, "del punetazo a la patada, sin acabarlo: %d, golpe %d", a, G(0)); cua(10, 0); CK(V(1) == 80, "y da: %d", V(1)); foto_ng("201_seguidos");
    /* pero al aire no se corta */
    recoloca(); cua(2, NG_A); cua(4, 0); cua(2, NG_B); CK(G(0) == 0, "si no ha dado, no se encadena"); cua(60, 0);
    /* con direcciones: adelante, abajo, adelante y A */
    recoloca(); cua(4, NG_DCHA); cua(2, 0); cua(4, NG_ABAJO); cua(4, NG_DCHA); cua(2, NG_DCHA | NG_A); CK(E(0) == PEGA && G(0) == 6, "la gaviota: %d %d", E(0), G(0)); { int y0 = 0; for (int i = 0; i < 12; i++) { cua(1, 0); int y = (int16_t)l_(Q + 4, 2); if (y < y0) y0 = y; } CK(y0 < -30, "sube: %d", y0); } foto_ng("202_gaviota"); cua(90, 0); CK(E(0) == LIBRE && !l_(Q + 4, 4), "y vuelve al suelo");
    /* andando y A, sin las otras, el punetazo */
    recoloca(); cua(6, NG_DCHA); cua(2, NG_DCHA | NG_A); CK(G(0) == 0 && E(0) == PEGA, "adelante y A: punetazo"); cua(60, 0);
    /* barrido: tumba */
    recoloca(); cerca(52); cua(6, NG_ABAJO); cua(2, NG_ABAJO | NG_B); CK(G(0) == 2, "agachado, barrido: %d", G(0)); cua(8, NG_ABAJO); CK(E(1) == VUELA && V(1) == 89, "lo tumba: %d %d", E(1), V(1)); cua(60, 0);
    /* lanza */
    recoloca(); cua(2, NG_C); CK(G(0) == 5, "la ola: %d", G(0)); int vio = 0; for (int i = 0; i < 90; i++) { cua(1, 0); if (E(1) == HERIDO) { vio = 1; break; } if (i == 25) foto_ng("203_ola"); } CK(vio && V(1) == 82, "la ola llega y quita 14: %d", V(1));
    /* en el aire */
    recoloca(); cerca(80); cua(3, NG_ARRIBA | NG_DCHA); cua(10, NG_DCHA); cua(2, NG_DCHA | NG_A); CK(E(0) == PEGA && G(0) == 3, "en el aire: %d %d", E(0), G(0)); cua(60, 0);
    /* otra ficha: A+B, dos golpes, no se puede parar... y avisos */
    cambia("personajes/marina.txt", "movimiento barrido:", "movimiento doble: boton=A+B donde=suelo dibujos=9*4,8*4,9*4,8*6 dano=5 empuja=0 aturde=20 veces=2\nmovimiento otra: boton=A dibujos=9*4,8*4\nmovimiento nada: boton=D dibujos=0*4\nmovimiento barrido:");
    CK(hace(), "otra ficha: %s", err_); CK(strstr(informe(), "otra no sale nunca") && strstr(informe(), "nada no pega"), "avisa de los que no sirven"); entrenar(); cerca(48); cua(2, NG_A); cua(2, NG_A | NG_B); CK(G(0) == 2 && E(0) == PEGA, "A+B: %d", G(0)); cua(20, 0); CK(V(1) == 86, "da dos veces: %d", V(1));
    /* lo que esta mal lo dice, con su linea */
    static const char *const MAL[][2] = { { "boton=A donde=suelo dibujos=8*4", "boton=Z donde=suelo dibujos=8*4" }, { "dibujos=8*4,9*4,8*8 dano=6", "dibujos=99*4 dano=6" }, { "dano=6", "dano=700" }, { "lanza=ola", "lanza=piedra" }, { "sigue=patada,ola", "sigue=patada,codazo" }, { "antes=adelante,abajo,adelante", "antes=derecha" }, { "tumba=1 para=agachado", "tumba=1 para=nunca" }, { "aturde=14 sigue", "atonta=14 sigue" }, { "dibujos=6*3,13*24,6*1", "dibujos=6-3" } };
    for (unsigned i = 0; i < sizeof MAL / sizeof MAL[0]; i++) { static char gu[9000]; char b[300]; snprintf(b, sizeof b, "%s/personajes/marina.txt", t_carp); snprintf(gu, sizeof gu, "%s", T(b)); cambia("personajes/marina.txt", MAL[i][0], MAL[i][1]); int x = hace(); char e2[300]; snprintf(e2, sizeof e2, "%s/salida/errores.txt", t_carp); CK(!x && strstr(T(e2), "marina.txt"), "%s: %d %s", MAL[i][1], x, T(e2)); if (getenv("VER")) printf("  %s", T(e2)); pon("personajes/marina.txt", gu); }

    /* ---- en el estudio */
    const char *M = "personajes/marina.txt"; CK(nuevo_proy("lucha") && abre_nodo(M), "Marina"); pinta(); CK(pulsa(A_PEST, PE_GOL) && g_anim == 8 && g_ngo == 7, "la pestana Golpes: %d", g_ngo); g_apara = 1; g_paso = 1; pinta(); foto("204_golpes");
    CK(pers_lee("marina")->np[8] == 3 && pers_lee("marina")->p[8][1].d == 9, "el punetazo, con sus tres dibujos"); { int s, e, q, lz; gol_cuentas(pers_lee("marina"), &s, &e, &q, &lz); CK(s == 5 && e == 4 && q == 8 && !lz, "pega en el %d, durante %d, se recoge en %d", s, e, q); }
    CK(pulsa(A_GOL, 6), "la gaviota"); pinta(); foto("205_gaviota"); CK(pers_lee("marina")->p[8][1].d == 13, "sus dibujos");
    { char t[40]; CK(dt(M, "@gaviota.dano", t, sizeof t) && !strcmp(t, "12") && dt(M, "@gaviota.sube", t, sizeof t) && !strcmp(t, "7") && !dt(M, "@gaviota.cuesta", t, sizeof t) && !dt(M, "@nohay.dano", t, sizeof t), "los campos"); }
    dt_pon(M, "@gaviota.dano", "9"); dt_pon(M, "@gaviota.cuesta", "16"); dt_pon(M, "@gaviota.suena", 0); CK(strstr(TX(M), "movimiento gaviota: boton=A antes=adelante,abajo,adelante donde=suelo dibujos=8*3,13*22,6*8 dano=9 empuja=4 aturde=20 tumba=1 avanza=1.5 sube=7 cuesta=16\n") != 0, "se escriben en su linea");
    /* los menus */
    { int k = -1; for (int i = 0; i < g_ncam; i++) if (!strcmp(g_cam[i].clave, "@gaviota.boton")) k = i; CK(k >= 0 && pulsa(A_MENU, k) && g_pop.si, "el menu del boton"); int o = -1; for (int i = 0; i < g_pop.n; i++) if (!strcmp(g_pop.it[i], "A+B")) o = i; pinta(); CK(pulsa(A_POP, o) && strstr(TX(M), "gaviota: boton=A+B antes="), "A+B");
      pinta(); k = -1; for (int i = 0; i < g_ncam; i++) if (!strcmp(g_cam[i].clave, "@gaviota.sigue")) k = i; g_ins_desp = 100; pinta(); CK(k >= 0 && pulsa(A_MENU, k), "con que sigue"); pinta(); foto("206_sigue"); o = -1; for (int i = 0; i < g_pop.n; i++) if (!strncmp(g_pop.it[i], "patada", 6)) o = i; CK(pulsa(A_POP, o) && strstr(TX(M), "cuesta=16 sigue=patada\n"), "con la patada"); pinta(); (void)pulsa(A_MENU, k); pinta(); o = -1; for (int i = 0; i < g_pop.n; i++) if (!strncmp(g_pop.it[i], "ola", 3)) o = i; (void)pulsa(A_POP, o); CK(strstr(TX(M), "sigue=patada,ola\nmov") || strstr(TX(M), "cuesta=16 sigue=patada,ola\n"), "y con la ola"); pinta(); (void)pulsa(A_MENU, k); pinta(); o = -1; for (int i = 0; i < g_pop.n; i++) if (!strncmp(g_pop.it[i], "patada", 6)) o = i; (void)pulsa(A_POP, o); CK(strstr(TX(M), "cuesta=16 sigue=ola\n") != 0, "se quita la patada"); g_ins_desp = 0; }
    /* los dibujos: anadir, alargar, quitar */
    CK(pulsa(A_GOL, 0), "el punetazo"); g_paso = 2; g_apara = 1; pinta(); CK(pulsa(A_ADIBUJO, 0) && strstr(TX(M), "punetazo: boton=A donde=suelo dibujos=8*4,9*4,8*8,0*8 "), "un dibujo mas"); CK(ani_tecla('+') && strstr(TX(M), "8*8,0*9 "), "dura uno mas"); CK(ani_tecla(127) && strstr(TX(M), "dibujos=8*4,9*4,8*8 dano"), "y fuera");
    /* las cajas: la del dibujo, y solo la suya */
    g_paso = 1; pinta(); CK(g_cdib == 9, "se ve el 9: %d", g_cdib); { int z = g_azoom, bx = g_aox + 60 * z, by = g_aoy + 18 * z; arrastra(bx + 3, by + 3, bx + 3 + 4 * z, by + 3); CK(strstr(TX(M), "golpe 9: 64 18 34 14") && strstr(TX(M), "golpe: 78 30 8 8"), "la caja del brazo, movida"); }
    g_paso = 0; pinta(); CK(g_cdib == 8 && pulsa(A_ACAJA, 0) && strstr(TX(M), "golpe 8: "), "y el 8 tambien pega"); { int s, e, q, lz; pinta(); gol_cuentas(pers_lee("marina"), &s, &e, &q, &lz); CK(s == 1 && e == 16 && q == 0, "ahora pega desde el principio: %d %d %d", s, e, q); } while (g_ndes && strstr(TX(M), "golpe 8: ")) (void)pulsa(A_DES, 0), pinta();
    /* nuevo, copiar, nombre y quitar */
    CK(pulsa(A_GOLE, 0) && g_dlg.si, "uno nuevo"); tf_set(&g_dtf, "Codazo Ni\303\261o"); pinta(); CK(pulsa(A_DLG_OK, 0), "acepta"); pinta(); CK(g_ngo == 8 && g_gsel == 7 && !strcmp(g_go[7].n, "codazo_nino"), "se llama %s", g_go[7].n); CK(strstr(TX(M), "movimiento codazo_nino: boton=A donde=suelo dibujos=0*6 dano=5 empuja=3 aturde=14\n") != 0, "detras de los demas");
    CK(pulsa(A_GOL, 1) && pulsa(A_GOLE, 2) && g_dlg.si, "la patada, con otro nombre"); tf_set(&g_dtf, "coz"); pinta(); (void)pulsa(A_DLG_OK, 0); pinta(); CK(strstr(TX(M), "movimiento coz: boton=B") && strstr(TX(M), "sigue=coz,ola") && !strstr(TX(M), "movimiento patada:") , "y en los que siguen con ella");
    CK(pulsa(A_GOLE, 1), "otra igual"); pinta(); CK(g_ngo == 9 && g_gsel == 2 && !strcmp(g_go[2].n, "coz2"), "copia: %s", g_go[2].n); CK(pulsa(A_GOL, 1) && pulsa(A_GOLE, 3), "y se quita la primera"); pinta(); CK(g_ngo == 8 && strstr(TX(M), "aturde=14 sigue=ola suena") && !strstr(TX(M), "movimiento coz:"), "tambien de los que siguen"); (void)pulsa(A_DES, 0); pinta(); CK(g_ngo == 9 && strstr(TX(M), "sigue=coz,ola"), "se deshace de una vez");
    /* entrenar: se juega, y lo que se cambia se ve alli */
    CK(pulsa(A_GOLE, 4), "entrenar"); pasa(80); CK(g_nerr == 0 && g_j.jugando, "en marcha: %s", g_nerr ? g_err_t[0] : g_msg); pasa(60); pinta(); foto("207_entrenar"); { char b[300]; snprintf(b, sizeof b, "%s/salida/prueba.txt", g_carpeta); CK(strstr(T(b), "entrena marina") != 0, "%s", T(b)); }
    /* al pasar a Animaciones, lo de siempre, con sus nombres de luchador */
    CK(pulsa(A_PEST, PE_ANIM) && g_anim == 0 && !g_csolo, "Animaciones"); pinta(); foto("208_animaciones"); CK(abre_nodo("personajes/ola.txt") && (pinta(), !pulsa(A_PEST, PE_GOL)), "la ola no tiene golpes"); CK(abre_nodo("personajes/roque.txt") && (pinta(), pulsa(A_PEST, PE_GOL)) && g_ngo == 7 && g_gsel == 0 && !strcmp(g_go[6].n, "embestida"), "Roque, los suyos");
    printf("%s Neo Geo, el editor de golpes (1437): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
