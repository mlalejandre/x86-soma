/* SOMA_1443_NEOGEO_MARCADOR: el marcador del juego, a gusto de quien lo hace: se lee la capa de letras de la consola y se mira que cada cosa esta donde se ha puesto, de su color y
 * de su forma; que sin decir nada sale como siempre; los fallos, y el editor. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static const char *J_ = "proyecto.txt";
static int monta_(void) { vuelca(1); monta(M_JUGAR); (void)espera_monta(); return !g_nerr; }
/* lo que hay en la capa fija: la letra y la paleta */
static int letra_(int c, int f) { return N->vram[0x7000 + 2 + f + c * 32] & 255; }
static int color_(int c, int f) { return N->vram[0x7000 + 2 + f + c * 32] >> 12; }
static const char *lee_(int c, int f, int n) { static char b[48]; for (int i = 0; i < n; i++) { int q = letra_(c + i, f); b[i] = (char)(q >= 32 && q < 127 ? q : q == 0xDB ? '#' : q == 0xB1 ? '-' : q == 3 ? 'v' : q == 0xF9 ? '.' : q == 12 ? 'L' : q == 4 ? 'r' : '?'); } b[n] = 0; return b; }
static void juega(int i) { char no[96]; ruta_de(no, sizeof no, "niveles", g_lni.n[i]); CK(monta_(), "se monta: %s", g_err_t[0]); CK(abre_nodo(no) && pulsa(A_JUGAR_NIVEL, 0), "el nivel"); (void)espera_monta(); pasa(80); g_foco_juego = 1; }
static void el_juego(void) { CK(abre_nodo(J_), "El juego"); CK(pulsa(A_PEST, PE_MARCA) || g_pest == PE_MARCA, "su pestana"); if (g_pest != PE_MARCA) elige_pest(PE_MARCA, 0); pinta(); }
static void arrastra_(int c0, int f0, int c1, int f1) { pinta(); int k = g_mrk; arrastra(g_mrv.x + c0 * k + k / 2, g_mrv.y + f0 * k + k / 2, g_mrv.x + c1 * k + k / 2, g_mrv.y + f1 * k + k / 2); (void)neo_est_mouse(g_mrv.x + c1 * k + k / 2, g_mrv.y + f1 * k + k / 2, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); }

static void la_consola(void)
{
    juega(0); CK(!strcmp(lee_(1, 1, 7), "0000000") && !strcmp(lee_(9, 1, 1), "3") && !strcmp(lee_(1, 2, 3), "vvv") && color_(1, 2) == 1, "como siempre: %s", lee_(1, 1, 12)); { const uint16_t *pa = N->pal[N->pal_banco & 1]; CK(pa[17] == 0x4F44 && pa[65] != 0, "tras el fundido, los colores de verdad: %04x %04x", pa[17], pa[65]); }
    dt_pon(J_, "marcador puntos", "30 25 verde largo 5 icono 4"); dt_pon(J_, "marcador vidas", "no"); dt_pon(J_, "marcador energia", "10 3 azul barra largo 12"); dt_pon(J_, "marcador uno", "20 20 amarillo largo 3"); juega(0);
    CK(!strcmp(lee_(30, 25, 6), "r00000") && color_(30, 25) == 4 && color_(35, 25) == 4, "los puntos: %s", lee_(30, 25, 6)); CK(!strcmp(lee_(10, 3, 12), "############") && color_(10, 3) == 5, "la energia: %s", lee_(10, 3, 12)); CK(!strcmp(lee_(20, 20, 3), "000") && color_(20, 20) == 2, "el numero"); int v = 0; for (int c = 1; c < 12; c++) v += letra_(c, 1) != 32 || letra_(c, 2) != 32; CK(!v, "arriba, nada: %s", lee_(1, 1, 12));
    { uint32_t d = rv("marcas", 0, 4); CK(d == 0, "marcas[0]"); const char *t = P("salida/simbolos.txt"); const char *p = strstr(t, " marcas\n"); while (p && p > t && p[-1] != '\n') p--; uint32_t dir = p ? (uint32_t)strtoul(p, 0, 16) : 0; nj_ram_pon(dir & 0xFFFF, 123, 4); pasa(3); CK(!strcmp(lee_(20, 20, 3), "123"), "y al cambiarlo, sale: %s", lee_(20, 20, 3)); }
    dt_pon(J_, "marcador energia", "10 3 numero"); juega(0); CK(!strcmp(lee_(10, 3, 4), "003 "), "en cifras: %s", lee_(10, 3, 4));
    /* dos jugadores */
    dt_pon(J_, "jugadores", "2"); dt_pon(J_, "marcador puntos", "1 1"); dt_pon(J_, "marcador vidas", "9 1"); dt_pon(J_, "marcador energia", 0); dt_pon(J_, "marcador segundo", "20"); juega(0); int st = 0; for (int i = 0; i < 200; i++) { pasa(1); st |= strncmp(lee_(19, 1, 5), "Pulsa", 5) == 0 || strstr(lee_(18, 1, 20), "ulsa") != 0; } CK(st, "Pulsa Start, donde van sus puntos: %s", lee_(1, 1, 38)); N->mandos[1] = 0; dt_pon(J_, "jugadores", 0); dt_pon(J_, "marcador segundo", 0);
    /* el jefe */
    dt_pon(J_, "marcador jefe", "2 4 amarillo dibujos largo 10"); juega(2); int hay = 0; t_boton = NG_DCHA; for (int i = 0; i < 900 && !hay; i++) { pasa(1); if (i % 50 == 20) t_boton |= NG_A; else if (i % 50 == 45) t_boton &= ~(uint32_t)NG_A; hay = letra_(2, 4) == 3; } t_boton = 0; CK(hay && color_(2, 4) == 2 && letra_(11, 4) != 32 && letra_(12, 4) == 32, "la vida del jefe: %s", lee_(2, 4, 12)); foto("290_jefe"); dt_pon(J_, "marcador jefe", 0); dt_pon(J_, "marcador uno", 0);
}
static void los_fallos(void)
{
    static const char *const M[][3] = { { "marcador puntos", "1", "columna" }, { "marcador puntos", "50 1", "columna" }, { "marcador puntos", "1 1 morado", "morado" }, { "marcador vidas", "39 1 largo 3", "derecha" }, { "marcador vidas", "1 1 barra", "solo la energ" }, { "marcador jefe", "1 1 largo 99", "largo no vale" }, { "marcador pepe", "1 1", "pepe" }, { "marcador segundo", "x", "segundo jugador" } };
    for (int i = 0; i < 8; i++) { char b[80]; int hay = dt(J_, M[i][0], b, sizeof b); dt_pon(J_, M[i][0], M[i][1]); (void)monta_(); int v = 0; for (int k = 0; k < g_nerr; k++) v |= strstr(g_err_t[k], M[i][2]) && strstr(g_err_t[k], "proyecto.txt, l"); CK(v, "%d: %s", i, g_err_t[0]); dt_pon(J_, M[i][0], hay ? b : 0); } CK(monta_(), "y bien: %s", g_err_t[0]);
}
static void el_editor(void)
{
    el_juego(); foto("291_marcador"); CK(g_mrk >= 8 && g_mrv.w == g_mrk * 40, "la pantalla: %d", g_mrk); 
    dt_pon(J_, "marcador vidas", 0); dt_pon(J_, "marcador puntos", "3 3"); CK(pulsa(A_MRO, 33), "como al principio"); CK(!strstr(TX(J_), "marcador "), "sin nada escrito");
    /* arrastrar los corazones, y las vidas */
    arrastra_(2, 2, 6, 25); CK(g_mrs == MR_ENERGIA && strstr(TX(J_), "\nmarcador energia: 5 25 rojo\n"), "%d %s", g_mrs, TX(J_)); arrastra_(9, 1, 60, 1); CK(g_mrs == MR_VIDAS && strstr(TX(J_), "\nmarcador vidas: 39 1 rojo\n"), "sin salirse: %s", TX(J_)); CK(!g_mrt && g_arrastra == -1, "soltado");
    CK(neo_est_key(2) && strstr(TX(J_), "vidas: 38 1 rojo"), "con las flechas"); (void)neo_est_key(14); CK(strstr(TX(J_), "vidas: 38 2 rojo") != 0, "abajo");
    /* la energia, en barra, verde y mas larga */
    CK(pulsa(A_MR, MR_ENERGIA) && pulsa(A_MRO, 21) && pulsa(A_MRO, 14) && pulsa(A_MRO, 32) && pulsa(A_MRO, 32), "barra"); CK(strstr(TX(J_), "marcador energia: 5 25 verde barra largo 10\n") != 0, "%s", TX(J_)); foto("292_barra");
    CK(pulsa(A_MR, MR_UNO) && pulsa(A_MRO, 0) && strstr(TX(J_), "marcador uno: 30 1"), "sale el numero: %s", TX(J_)); CK(pulsa(A_MRO, 30) && g_pop.si, "su dibujo"); int q = pop_de("sol"); CK(q >= 0 && pulsa(A_POP, q) && strstr(TX(J_), "marcador uno: 30 1 blanco icono 15\n"), "el sol: %s", TX(J_)); CK(pulsa(A_MR, MR_PUNTOS) && pulsa(A_MRO, 0) && strstr(TX(J_), "marcador puntos: no\n"), "sin puntos"); foto("293_cambiado");
    juega(0); CK(letra_(30, 1) == 15 && !strcmp(lee_(31, 1, 3), "000") && color_(5, 25) == 4 && letra_(5, 25) == 0xDB && letra_(14, 25) == 0xDB && letra_(15, 25) == 32 && letra_(38, 2) == '3', "en el juego, igual: %s", lee_(28, 1, 10)); foto("294_jugando");
    /* dos que se pisan, y el segundo jugador */
    el_juego(); (void)pulsa(A_MR, MR_PUNTOS); (void)pulsa(A_MRO, 0); CK(mr_pisa(MR_PUNTOS, MR_VIDAS) == 0, "no se pisan"); dt_pon(J_, "marcador vidas", "3 1"); pinta(); CK(mr_pisa(MR_PUNTOS, MR_VIDAS), "se pisan"); foto("295_se_pisan"); CK(pulsa(A_MRO, 33) && !strstr(TX(J_), "marcador "), "como al principio"); dt_pon(J_, "jugadores", "2"); arrastra_(31, 1, 25, 1); CK(strstr(TX(J_), "marcador segundo: 22\n") != 0, "el segundo: %s", TX(J_)); foto("296_dos");
    for (int i = 0; i < 400 && g_ndes; i++) { t_ms += 1500; ctrl(26); } CK(!strstr(TX(J_), "marcador ") && monta_(), "deshecho todo, se monta: %s", g_err_t[0]);
}
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas"), "nuevo"); la_consola(); los_fallos(); el_editor();
    accion(A_CASA, 0, 0, 0); tf_set(&g_ntf, "pelea"); pinta(); CK(nuevo_proy("lucha"), "lucha"); CK(!mr_hay() && abre_nodo(J_) && zona_de(A_PEST, PE_MARCA) < 0, "en la lucha no hay"); CK(monta_(), "y se monta: %s", g_err_t[0]);
    printf("%s Neo Geo, el editor del marcador (1443): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
