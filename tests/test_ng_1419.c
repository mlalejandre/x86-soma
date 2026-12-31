/* SOMA_1419_NEOGEO_DEPURADOR: el juego por dentro: lo que tarda cada funcion y cada linea, las variables (tambien las que llevan cosas dentro), cambiar
 * una, pararse en una linea y ver como estaba todo. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static int fila(const char *n) { for (int i = 0; i < g_ndfi; i++) if (!strcmp(g_dfi[i].n, n)) return i; return -1; }
static const char *vale(const char *n) { static char b[60]; int i = fila(n); if (i < 0) return "?"; dep_valor(b, sizeof b, g_dfi[i].t, g_dfi[i].d); return b; }
static int fun(const char *n) { for (int i = 0; i < g_nfd; i++) if (!strcmp(g_fd[i].n, n)) return i; return -1; }
static int linea_de(const char *r, const char *t) { const char *a = TX(r), *p = strstr(a, t); if (!p) return 0; int l = 1; for (; a < p; a++) l += *a == '\n'; return l; }
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas"), "nuevo"); (void)pulsa(A_VISTA, 0); pinta(); CK(abre_nodo("proyecto.txt") && !pulsa(A_PEST, PE_DEP), "en la vista sencilla no esta"); (void)pulsa(A_VISTA, 2); pinta();
    (void)pulsa(A_JUGAR, 0); (void)espera_monta(); pasa(60); CK(N->deco_traza == 0, "sin mirarlo, no se mide nada");
    /* el compilador cuenta que hay */
    const char *v = TX("salida/variables.txt"); CK(strstr(v, "v actores Actor[") && strstr(v, "v puntos u32[2]\n") && strstr(v, "s Actor 52\n") && strstr(v, "\nc x 8 fix\n"), "%.300s", v);
    (void)neo_est_key(27); CK(abre_nodo("niveles/campo.txt") && pulsa(A_JUGAR_NIVEL, 0), "el campo"); (void)espera_monta(); pasa(200); (void)neo_est_key(27); CK(abre_nodo("proyecto.txt") && pulsa(A_PEST, PE_DEP), "la pagina"); nj_orden(NJ_SIGUE, 0); pasa(80); foto("150_dentro");
    CK(N->deco_traza == ngd_traza && g_dep_hay && g_ntr > 1000 && g_nfd > 100, "se mide: %u trozos, %d funciones, %d", g_ntr, g_nfd, g_dep_hay);
    { uint64_t s = 0; for (uint32_t i = 0; i < g_ntr + 2; i++) s += g_tsum[i]; CK(s > 180000 && s <= NGM_CUADRO + 2000, "un cuadro son 202752 ciclos: %llu", (unsigned long long)s); }
    int e = fun("espera_cuadro"); CK(e >= 0 && g_fd[e].cic > 20000, "lo que sobra: %u", e >= 0 ? g_fd[e].cic : 0); { int m = -1; for (int i = 0; i < g_nfd; i++) if (i != e && (m < 0 || g_fd[i].cic > g_fd[m].cic)) m = i; CK(m >= 0 && g_fd[m].cic > 500 && g_fd[m].a >= 0, "la que mas: %s %u", g_fd[m].n, g_fd[m].cic); }
    /* las variables */
    CK(fila("jugador") >= 0 && fila("puntos") >= 0 && g_dfi[0].niv == 0, "las de siempre, arriba: %s", g_dfi[0].n); CK(pulsa(A_DEPV, fila("jugador")), "abrir"); pinta(); CK(fila("jugador[0]") >= 0 || fila("jugador.x") >= 0, "tiene algo dentro"); if (fila("jugador[0]") >= 0) { (void)pulsa(A_DEPV, fila("jugador[0]")); pinta(); }
    { char n[60]; snprintf(n, sizeof n, "%s.x", fila("jugador[0].x") >= 0 ? "jugador[0]" : "jugador"); int i = fila(n); CK(i >= 0 && !strcmp(g_dfi[i].t, "fix") && atoi(vale(n)) == (int)ng_lee16(N, 0x100000 | (g_dfi[i].d & 0xFFFF)), "%s vale %s", n, vale(n)); snprintf(n + strlen(n) - 1, 8, "vida"); CK(atoi(vale(n)) > 0, "%s %s", n, vale(n)); } foto("151_variables");
    /* buscar y cambiar una */
    CK(pulsa(A_DEPB, 0), "buscar"); escribe_("puntos"); pinta(); CK(fila("puntos") == 0 && fila("jugador") < 0, "solo esa"); (void)pulsa(A_DEPV, 0); pinta(); CK(fila("puntos[0]") == 1, "la del primero"); CK(pulsa(A_DEPV, 1) && g_dlg.si, "cambiarla"); ctrl(1); escribe_("4321"); (void)neo_est_key(13); pasa(12); pinta(); CK(rv("puntos", 0, 4) == 4321 && atoi(vale("puntos[0]")) == 4321, "cambiada: %s", vale("puntos[0]")); foto("152_puntos"); (void)pulsa(A_DEPB, 0); (void)neo_est_key(27); pinta(); CK(!g_dep_busca[0] && fila("jugador") >= 0, "todas otra vez");
    /* de una funcion a su linea */
    { int f = fun("mueve_jugador"); if (f < 0) for (int i = 0; i < g_nfd; i++) if (g_fd[i].a >= 0 && g_fd[i].cic > 200 && strstr(g_ta[g_fd[i].a], ".ns") && !strstr(g_ta[g_fd[i].a], "salida/")) f = i; CK(f >= 0, "una del motor"); (void)dep_accion(A_DEPF, f, 0, 0); pinta(); CK(g_pest == PE_TEXTO && !strcmp(g_sel.ruta, g_ta[g_fd[f].a]), "abre %s", g_sel.ruta); int l, c, a, b; ce_status(&l, &c, &a, &b); CK(l == g_fd[f].l, "en su linea: %d %d", l, g_fd[f].l); }
    pasa(80); foto("153_linea");
    /* pararse */
    { const char *r = "motor/juego.ns"; int l = linea_de(r, "def salta("); if (!l) l = linea_de(r, "puntos[");
      CK(l > 0, "una linea"); while (l > 0) { uint32_t d; if (dep_dir(r, l, &d)) break; l++; }
      CK(elige_ruta(r, PE_TEXTO, l), "abrir el motor"); if (g_pest != PE_TEXTO) elige_pest(PE_TEXTO, l); }
    /* la que mas se repite del motor: seguro que se pasa */
    { int m = -1; for (uint32_t i = 0; i < g_ntr; i++) if (!strcmp(g_ta[g_tr[i].a], "motor/juego.ns") && g_tvec[i] && (m < 0 || g_tvec[i] > g_tvec[m])) m = (int)i; CK(m >= 0, "algo se ejecuta"); int l = g_tr[m].l; ce_goto_line(l); pinta(); CK(pulsa(A_DEPP, l) && g_npar == 1, "pararse en la linea %d", l); int q = 0; for (; q < 10 && !g_dep_foto; q++) pasa(1); CK(g_dep_foto && J.pausa && q < 5, "parado en %d cuadros", q); uint32_t d; d = 0; for (uint32_t i = 0; i < g_ntr; i++) if (g_tr[i].l == l && !strcmp(g_ta[g_tr[i].a], "motor/juego.ns") && g_tr[i].d == g_df.pc) d = g_df.pc; CK(d, "en su sitio: %06X %06X", g_df.pc, d); int k, c, a, b; ce_status(&k, &c, &a, &b); CK(k == l && g_pest == PE_TEXTO, "y se abre: %d", k); foto("154_parado");
      (void)pulsa(A_PEST, PE_DEP); if (g_pest != PE_DEP) { g_pest = PE_DEP; } pinta(); foto("155_foto"); CK(g_dep_foto, "se ven las del momento"); uint32_t c0 = J.cuadro; nj_orden(NJ_SIGUE, 0); for (q = 0; q < 10 && J.cuadro < c0 + 1; q++) pasa(1); pasa(2); CK(g_dep_foto && J.pausa && J.cuadro > c0, "y al seguir, a la siguiente"); (void)abre_nodo("motor/juego.ns"); dep_para("motor/juego.ns", l); CK(!g_npar, "quitado"); nj_orden(NJ_SIGUE, 0); c0 = J.cuadro; pasa(60); CK(J.cuadro >= c0 + 59 && !g_dep_foto, "ya no se para: %u", J.cuadro - c0); }
    /* donde no hay nada, y montar otra vez con el punto puesto */
    dep_para("motor/juego.ns", 99999); CK(!g_npar, "despues del final no hay nada"); dep_para("personajes/heroe.txt", 1); CK(!g_npar, "ni en un personaje");
    { int f = fun("espera_cuadro"); char r[64]; snprintf(r, sizeof r, "%s", g_ta[g_fd[f].a]); dep_para(r, g_fd[f].l); CK(g_npar == 1, "en %s", r); dt_pon("personajes/heroe.txt", "vida", "7"); monta(M_VIVO); (void)espera_monta(); if (J.pausa) nj_orden(NJ_SIGUE, 0); for (int q = 0; q < 10 && !J.pausa; q++) pasa(1); CK(J.pausa && !g_nerr, "sigue puesto en el cartucho nuevo"); g_npar = 0; dep_pide(); nj_orden(NJ_SIGUE, 0); }
    /* al irse, deja de medir */
    (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_CART); pasa(5); CK(N->deco_traza == 0, "sin mirar no cuesta"); { (void)pulsa(A_VISTA, 1); (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_DEP); pasa(70); foto("156_vista1"); }
    printf("%s Neo Geo, por dentro (1419): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
