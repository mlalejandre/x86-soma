/* SOMA_1426_NEOGEO_PASOS: ir paso a paso (una linea, entrando, saliendo, una instruccion y seguir hasta la proxima parada), pararse cuando cambia una
 * variable y ver quien la cambia, y la memoria de video por dentro: sprites, paletas, capa fija y casillas. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static int fila(const char *n) { for (int i = 0; i < g_ndfi; i++) if (!strcmp(g_dfi[i].n, n)) return i; return -1; }
static int fun_de(uint32_t pc) { for (int i = 0; i < g_nfd; i++) if (pc >= g_fd[i].d && pc < g_fd[i].fin) return i; return -1; }
static const char *nfun(uint32_t pc) { int i = fun_de(pc); return i < 0 ? "?" : g_fd[i].n; }
static int linea_de(const char *r, const char *t) { const char *a = TX(r), *p = strstr(a, t); if (!p) return 0; int l = 1; for (; a < p; a++) l += *a == '\n'; return l; }
static int lin_(uint32_t pc) { int t = dep_trozo(pc); return t < 0 ? -1 : g_tr[t].l; }
static uint32_t suma_ram(void) { uint32_t h = 2166136261u; for (int i = 0; i < 65536; i++) h = (h ^ N->ram[i]) * 16777619u; return h; }
static int espera_foto(int cuadros) { for (int q = 0; q < cuadros && !g_dep_foto; q++) pasa(1); return g_dep_foto; }
static void paso(int modo) { (void)dep_accion(A_DEPS, modo, 0, 0); for (int q = 0; q < 50 && (g_dep_modo || !g_dep_foto) && modo != NGD_SIGUE; q++) pasa(1); if (modo == NGD_SIGUE) pasa(1); }
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas"), "nuevo"); (void)pulsa(A_VISTA, 2); pinta(); CK(abre_nodo("niveles/campo.txt") && pulsa(A_JUGAR_NIVEL, 0), "el campo"); (void)espera_monta(); pasa(200); (void)neo_est_key(27);
    CK(abre_nodo("proyecto.txt") && pulsa(A_PEST, PE_DEP), "por dentro"); nj_orden(NJ_SIGUE, 0); pasa(80); CK(N->deco_traza == ngd_traza && g_ntr > 1000, "midiendo");
    /* ---- parado en la linea que llama a _pasa_cuadro: se repite por cada actor del cuadro */
    const char *r = "motor/juego.ns"; int l = linea_de(r, "        _pasa_cuadro(a)\n"); CK(l > 0, "la linea"); dep_para(r, l); CK(g_npar == 1 && espera_foto(10) && J.pausa, "parado");
    CK(g_df.por == NGD_POR_PUNTO && lin_(g_df.pc) == l && !strcmp(nfun(g_df.pc), "_un_cuadro") && g_df.cuenta > 10 && (g_df.cod[0] | g_df.cod[1]), "en su sitio: linea %d de %s, tras %u instrucciones", lin_(g_df.pc), nfun(g_df.pc), g_df.cuenta);
    uint32_t c0 = J.cuadro, h0 = suma_ram(), sp0 = g_df.a[7], n0 = g_df.cuenta, pc0 = g_df.pc; { char t[140]; dep_ins(t, sizeof t); CK(strstr(t, "jsr") || strstr(t, "bsr") || strstr(t, "move"), "se lee la instruccion: %s", t); }
    /* una linea, sin entrar: sigue en _un_cuadro, mas adelante, en el mismo cuadro, y el juego queda como estaba */
    paso(NGD_SOBRE); CK(g_dep_foto && g_df.por == NGD_POR_PASO && !strcmp(nfun(g_df.pc), "_un_cuadro") && lin_(g_df.pc) != l && g_df.a[7] == sp0 && g_df.cuenta > n0 && J.cuadro == c0, "una linea: de la %d a la %d, sp %X, instruccion %u", l, lin_(g_df.pc), g_df.a[7], g_df.cuenta);
    CK(lin_(g_df.pc) == l + 1, "y es la del if que viene detras, no la ultima de su bloque: %d", lin_(g_df.pc));
    { char b[80]; snprintf(b, sizeof b, " %s:%d\n", r, l); int k = 0; for (const char *p = TX("salida/lineas.txt"); (p = strstr(p, b)) != 0; p++) k++; CK(k == 2, "las dos instrucciones de la llamada son de su linea, y ninguna otra: %d", k); }
    CK(suma_ram() == h0, "repetir el cuadro lo deja igual"); (void)pulsa(A_PEST, PE_TEXTO); pinta(); foto("160_paso"); { int li, co, a, b; ce_status(&li, &co, &a, &b); CK(g_pest == PE_TEXTO && !strcmp(g_sel.ruta, r) && li == lin_(g_df.pc), "el editor va a la linea: %d", li); CK(zona_de(A_DEPS, NGD_SOBRE) >= 0 && zona_de(A_DEPS, NGD_INSTR) >= 0, "con sus botones"); }
    /* cinco lineas mas: cada vez otra, y siempre hacia delante */
    { int mal = 0, ul = lin_(g_df.pc); uint32_t un = g_df.cuenta, uc = J.cuadro; for (int i = 0; i < 5; i++) { paso(NGD_SOBRE); mal += !g_dep_foto || lin_(g_df.pc) == ul || (J.cuadro == uc && g_df.cuenta <= un) || g_df.a[7] < sp0; ul = lin_(g_df.pc); un = g_df.cuenta; uc = J.cuadro; } CK(!mal, "cinco lineas seguidas: %d mal", mal); }
    /* seguir: la misma linea, con el actor siguiente, sin salir del cuadro */
    paso(NGD_SIGUE); CK(espera_foto(10) && g_df.por == NGD_POR_PUNTO && g_df.pc == pc0 && J.cuadro == c0 && g_df.cuenta > n0, "seguir para en la vuelta siguiente: cuadro %u (era %u), instruccion %u", J.cuadro, c0, g_df.cuenta);
    /* entrar: ahora si, dentro de _pasa_cuadro; y salir vuelve a _un_cuadro */
    paso(NGD_LINEA); CK(g_dep_foto && !strcmp(nfun(g_df.pc), "_pasa_cuadro") && g_df.a[7] < sp0, "entrar: %s", nfun(g_df.pc)); uint32_t spd = g_df.a[7];
    paso(NGD_SALE); CK(g_dep_foto && !strcmp(nfun(g_df.pc), "_un_cuadro") && g_df.a[7] > spd, "salir: %s, linea %d", nfun(g_df.pc), lin_(g_df.pc));
    /* instruccion a instruccion: de una en una, y cada una sale de la anterior */
    { int mal = 0; uint32_t un = g_df.cuenta, up = g_df.pc, uc = J.cuadro; for (int i = 0; i < 12; i++) { paso(NGD_INSTR); mal += !g_dep_foto || g_df.por != NGD_POR_PASO || (J.cuadro == uc && (g_df.cuenta != un + 1 || g_df.antes != up)); un = g_df.cuenta; up = g_df.pc; uc = J.cuadro; } CK(!mal, "doce instrucciones: %d mal", mal); }
    (void)pulsa(A_PEST, PE_DEP); if (g_pest != PE_DEP) { (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_DEP); } pinta(); foto("161_registros"); CK(g_pest == PE_DEP && zona_de(A_DEPS, NGD_SIGUE) >= 0, "los registros, y los botones tambien aqui");
    /* sin puntos de parada, seguir es seguir */
    (void)abre_nodo(r); dep_para(r, l); CK(!g_npar, "quitado"); paso(NGD_SIGUE); pasa(20); CK(!J.pausa && !g_dep_foto && J.cuadro > c0 + 10, "sigue jugando");
    /* desde una pausa cualquiera, un paso lleva a la primera linea del cuadro siguiente */
    nj_orden(NJ_PAUSA, 0); pasa(2); c0 = J.cuadro; uint32_t pc_ = t_pasos_cuadro; paso(NGD_SOBRE); CK(g_dep_foto && J.pausa && J.cuadro == c0 + 1 && t_pasos_cuadro == pc_ + 1 && lin_(g_df.pc) > 0, "desde la pausa: cuadro %u, linea %d de %s", J.cuadro, lin_(g_df.pc), nfun(g_df.pc));
    paso(NGD_SIGUE); pasa(10); CK(!J.pausa, "y sigue");
    /* ---- pararse cuando cambia una variable: los cuadros que lleva el juego cambian una vez en cada uno */
    (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_DEP); CK(pulsa(A_DEPB, 0), "buscar"); escribe_("cuadros"); pinta(); int f = fila("cuadros"); CK(f >= 0 && zona_de(A_DEPW, f) >= 0, "la fila, con su ojo"); uint32_t v0 = dep_ram(g_dfi[f].d, 2);
    CK(pulsa(A_DEPW, f) && !strcmp(g_vig_n, "cuadros") && t_dep.v_n == 2, "vigilada: %s, %u bytes", g_vig_n, t_dep.v_n); CK(espera_foto(10) && J.pausa && g_df.por == NGD_POR_CAMBIO, "se para al cambiar");
    CK(g_df.v_ahora == g_df.v_antes + 1 && g_df.v_antes >= v0 && strstr(g_msg, "cuadros ha pasado de ") && strstr(g_msg, "lo ha hecho motor/"), "dice lo que valia y quien ha sido: %s", g_msg); CK(lin_(g_df.antes) > 0 && lin_(g_df.antes) != -1, "la linea que la cambio: %d", lin_(g_df.antes)); foto("162_vigila");
    c0 = J.cuadro; paso(NGD_SIGUE); CK(espera_foto(10) && J.cuadro == c0 + 1 && g_df.por == NGD_POR_CAMBIO, "y en el cuadro siguiente, otra vez");
    (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_DEP); pinta(); f = fila("cuadros"); CK(f >= 0 && pulsa(A_DEPW, f) && !g_vig_n[0] && !t_dep.v_n, "se deja de vigilar"); paso(NGD_SIGUE); pasa(30); CK(!J.pausa && !g_dep_foto, "y ya no se para");
    /* con el cartucho montado otra vez, la vigilancia sigue en su sitio */
    f = fila("cuadros"); (void)pulsa(A_DEPW, f); CK(espera_foto(10), "otra vez vigilada"); dt_pon("personajes/heroe.txt", "vida", "6"); monta(M_VIVO); (void)espera_monta(); pasa(3); CK(t_dep.v_n == 2 && N->deco_traza == ngd_traza, "se vuelve a decir"); if (J.pausa) (void)dep_accion(A_DEPS, NGD_SIGUE, 0, 0); CK(espera_foto(40) && g_df.por == NGD_POR_CAMBIO && !g_nerr, "en el cartucho nuevo tambien"); (void)dep_accion(A_DEPW, fila("cuadros"), 0, 0); g_vig_n[0] = 0; nj_vigila(0, 0); paso(NGD_SIGUE); pasa(20);
    /* ---- el video por dentro */
    (void)neo_est_key(27); tf_set(&g_dtfb, ""); g_dep_foco = 0; (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_DEP); pinta(); CK(pulsa(A_DEPQ, 1) && g_dep_que == 1, "el video"); if (J.pausa) nj_orden(NJ_SIGUE, 0); pasa(30); pinta(); foto("163_sprites");
    CK(g_vhay && g_vnf > 20 && g_vcn > 128 * 16, "hay %d tiras puestas y %u casillas", g_vnf, g_vcn / 128);
    { nj_orden(NJ_PAUSA, 0); pasa(2); g_vsel = -1; pinta(); int son = 0, igual_ = 0; for (int i = 0; i < 320 * 224; i++) if (g_vimg[i] != 0x00101826u) { son++; igual_ += (g_vimg[i] & 0xFFFFFF) == (N->pantalla[i] & 0xFFFFFF); } CK(son > 20000 && igual_ * 100 / son >= 90, "lo que pinta el visor es lo que pinta la consola: %d de %d puntos", igual_, son); }
    { int s = g_vfilas[g_vnf / 2]; CK(pulsa(A_VIDS, s) || (g_vdesp = (g_vnf / 2) * 20 - 40, pinta(), pulsa(A_VIDS, s)), "elegir una tira"); CK(g_vsel == s, "elegida la %d", s); pinta(); foto("164_una"); int cx = g_rvimg.x + (g_vsx[1] + 2) * g_vz, cy = g_rvimg.y + (g_vsy[1] + 2) * g_vz; g_vsel = -1; pinta(); (void)dep_accion(A_VIDI, 0, cx, cy); CK(g_vsel >= 1 && g_vsx[g_vsel] <= g_vsx[1] + 2 && g_vsx[g_vsel] + g_vsw[g_vsel] > g_vsx[1] + 2, "y pulsando en la imagen: la %d", g_vsel); }
    CK(pulsa(A_VIDQ, 1), "las paletas"); pinta(); foto("165_paletas"); CK(pulsa(A_VIDP, 48) && g_vpal == 48, "elegir la 48"); { int n = 0; for (int k = 1; k < 16; k++) n += g_vp[48 * 16 + k] != 0; CK(n > 4, "la del heroe tiene colores: %d", n); }
    CK(pulsa(A_VIDQ, 2), "la capa fija"); pinta(); foto("166_fija"); { int n = 0; for (int i = 0; i < 320 * 256; i++) n += g_vimg[i] != 0x00101826u && g_vimg[i] != 0x00141C2Bu; CK(n > 150, "el marcador esta: %d puntos", n); }
    CK(pulsa(A_VIDQ, 3), "las casillas"); pinta(); foto("167_casillas"); g_mx = g_rvimg.x + 34 * 3 + 5; g_my = g_rvimg.y + 34 + 5; busca_bajo(); pinta(); CK(g_ayuda && strstr(g_ayuda, "Casilla "), "dice cual es: %s", g_ayuda ? g_ayuda : "nada");
    (void)pulsa(A_DEPQ, 0); pinta(); CK(g_dep_que == 0 && fila("jugador") >= 0, "y de vuelta a las variables");
    printf("%s Neo Geo, paso a paso (1426): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
