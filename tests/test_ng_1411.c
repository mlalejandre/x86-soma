/* SOMA_1411_NEOGEO_ESTUDIO: la ventana del estudio, pintada y manejada de verdad: crear un juego, jugarlo, cambiar sus numeros con la partida en marcha,
 * volver atras, los errores, anadir, quitar y cambiar de nombre, deshacer, y pulsar en todas partes. FOTO=carpeta guarda capturas. */
#include "ng_est_1411.h"
#define JP(o, k) pv_(rv("jugador", 0, 4) + (o), k)
static uint32_t pv_(uint32_t a, int k) { uint32_t v = 0; while (k--) v = v << 8 | ng_lee8(N, a++); return v; }
static uint32_t azar_s = 7; static uint32_t azar(uint32_t n) { azar_s = azar_s * 1103515245u + 12345u; return (azar_s >> 8) % n; }

static void el_juego(void)
{
    CK(pulsa(A_JUGAR, 0), "el boton Jugar"); pasa(8); CK(J.jugando, "se juega: %s", g_nerr ? g_err_t[0] : ""); pasa(150); t_boton = NG_START; pasa(6); t_boton = 0; pasa(160); CK(rv("vidas", 0, 1) == 3 && JP(0, 1) == 1, "empieza el nivel"); foto("03_jugando");
    int x = (int)JP(8, 2); t_boton = NG_DCHA; pasa(30); t_boton = 0; int v1 = (int)JP(8, 2) - x; CK(v1 >= 55 && v1 <= 62, "anda a dos puntos por cuadro: %d", v1);
    /* una barra: la velocidad, con la partida en marcha */
    CK(abre_nodo("personajes/heroe.txt"), "el heroe"); foto("04_heroe"); int b = barra_de("velocidad"); CK(b >= 0, "tiene la barra de la velocidad"); if (b < 0) return;
    struct barra q = g_bar[b]; int zi = zona_de(A_BARRA, b); struct zona z = g_z[zi]; uint32_t ab = t_abiertas; arrastra(q.x + q.w / 4, z.y + z.h / 2, q.x + q.w / 2, z.y + z.h / 2);
    CK(strstr(P("personajes/heroe.txt"), "velocidad: 2\n") != 0, "aun no se ha escrito"); (void)espera_monta(); pasa(30); CK(strstr(P("personajes/heroe.txt"), "velocidad: 4\n") != 0, "el archivo dice velocidad: 4: %.120s", P("personajes/heroe.txt"));
    CK(strstr(P("personajes/heroe.txt"), "anim muere") != 0 && strstr(P("personajes/heroe.txt"), "imagen: graficos/heroe.png\ncuadro: 32x32\n") != 0, "y lo demas, como estaba");
    CK(t_vivas == 1 && t_abiertas == ab + 1, "sin empezar de nuevo: %u %u", t_vivas, t_abiertas - ab); x = (int)JP(8, 2); CK(x > 60, "sigue donde estaba: %d", x);
    g_foco_juego = 1; t_boton = NG_DCHA; pasa(8); t_boton = 0; v1 = (int)JP(8, 2) - x; CK(v1 >= 28 && v1 <= 34, "y ahora anda a cuatro: %d", v1);
    /* atras en el tiempo */
    uint32_t c = J.cuadro; pinta(); CK(g_rtiempo.w > 0, "hay barra de tiempo"); arrastra(g_rtiempo.x + g_rtiempo.w - 2, g_rtiempo.y + 8, g_rtiempo.x + g_rtiempo.w / 2, g_rtiempo.y + 8); CK(J.pausa && J.cuadro < c * 6 / 10 && J.cuadro > c * 4 / 10, "la barra de tiempo: %u de %u", J.cuadro, c); foto("05_atras");
    CK(pulsa(A_REPITE, 0), "repetir"); pasa(3); CK(J.repite, "repite lo jugado"); pasa(400); CK(!J.repite && J.cuadro > c, "y sigue"); pasa(2);
    (void)neo_est_key(27); CK(g_foco_juego == 0, "Esc: a los editores"); CK(pulsa(A_PASO, 0) && J.pausa, "un cuadro"); c = J.cuadro; CK(pulsa(A_PASO, 0) && J.cuadro == c + 1, "y otro"); CK(pulsa(A_PAUSA, 0) && !J.pausa, "seguir");
    /* algo que cambia el programa de sitio: vuelve al mismo lugar */
    CK(abre_nodo("niveles/campo.txt"), "el nivel"); b = campo_de("titulo"); CK(b >= 0 && pulsa(A_TEXTO, 1000 + b) && g_dlg.si, "pide el titulo"); foto("06_pide"); ctrl(1); escribe_("Un campo muy grande"); (void)neo_est_key(13); x = (int)JP(8, 2); (void)espera_monta(); pasa(80);
    CK(strstr(P("niveles/campo.txt"), "titulo: Un campo muy grande\n") != 0, "el titulo"); CK(rv("nivel_actual", 0, 1) == 0 && abs((int)JP(8, 2) - x) < 40, "sigue en el nivel y en el sitio: %d y %d", x, (int)JP(8, 2)); CK(strstr(P("salida/prueba.txt"), "nivel campo\nsitio "), "%s", P("salida/prueba.txt"));
    CK(pulsa(A_JUGAR, 0), "y Jugar, desde el titulo"); (void)espera_monta(); pasa(20); CK(!strstr(P("salida/prueba.txt"), "nivel"), "sin nivel");
    CK(abre_nodo("niveles/jefe.txt") && pulsa(A_JUGAR_NIVEL, 0), "este nivel"); (void)espera_monta(); pasa(80); CK(rv("nivel_actual", 0, 1) == 2, "el del jefe"); foto("07_jefe");
}
static void lo_demas(void)
{
    /* menus */
    CK(abre_nodo("personajes/baboso.txt"), "el baboso"); int k = campo_de("comportamiento"); CK(k >= 0 && pulsa(A_MENU, k) && g_pop.si, "el menu de lo que hace"); foto("08_menu"); int i = pop_de("persigue"); CK(i >= 0 && pulsa(A_POP, i) && !g_pop.si, "persigue"); CK(strstr((char *)fi("personajes/baboso.txt")->d, "comportamiento: persigue\n") != 0, "cambiado");
    k = campo_de("vuela"); CK(k >= 0 && (pulsa(A_SINO, k * 2) || pulsa(A_SINO, k * 2 + 1)), "vuela"); CK(strstr((char *)fi("personajes/baboso.txt")->d, "vuela: si\n") != 0, "vuela: si"); int nd = g_ndes; ctrl(26); CK(!strstr((char *)fi("personajes/baboso.txt")->d, "vuela"), "Ctrl+Z"); t_ms += 100; ctrl(26); CK(strstr((char *)fi("personajes/baboso.txt")->d, "comportamiento: patrulla\n") != 0 && g_ndes == nd - 2, "y otra vez"); ctrl(25); CK(strstr((char *)fi("personajes/baboso.txt")->d, "persigue") != 0, "Ctrl+Y"); t_ms += 100; ctrl(26);
    /* un numero escrito */
    int b = barra_de("puntos"); CK(b >= 0 && pulsa(A_TEXTO, b), "escribir los puntos"); ctrl(1); escribe_("1250"); (void)neo_est_key(13); CK(strstr((char *)fi("personajes/baboso.txt")->d, "puntos: 1250\n") != 0, "1250");
    /* anadir un personaje, copiarlo, cambiarle el nombre y quitarlo */
    pinta(); CK(pulsa(A_ANADE, N_PERS) && g_dlg.si, "anadir un personaje"); ctrl(1); escribe_("Se"); g_ctrl = 0; (void)neo_est_key((char)0xC3); (void)neo_est_key((char)0xB1); escribe_("or Seta"); (void)neo_est_key(13); CK(g_sel.tipo == N_PERS && igual(g_sel.n, "senor_seta"), "elegido el nuevo: %s", g_sel.n); CK(en_lista(&g_lpe, "senor_seta") >= 0 && im("graficos/senor_seta.png"), "en la lista, con su monigote"); foto("09_nuevo");
    { struct persj *p = pers_lee("senor_seta"); struct img *m = p ? im(p->img) : 0; CK(m && m->w == 128 && m->h == 32 && p->np[1] == 4, "cuatro dibujos"); }
    CK(abre_nodo("personajes/baboso.txt") && pulsa(A_RENOM, 0), "cambiar el nombre"); ctrl(1); escribe_("gelatina"); (void)neo_est_key(13); CK(strstr((char *)fi("niveles/campo.txt")->d, "objeto gelatina ") && !strstr((char *)fi("niveles/campo.txt")->d, "objeto baboso "), "y en los niveles"); CK(fi("personajes/baboso.txt") == 0 && fi("personajes/gelatina.txt") != 0, "el archivo");
    monta(M_JUGAR); (void)espera_monta(); pasa(10); CK(!g_nerr, "se monta: %s", g_err_t[0]); t_ms += 100; ctrl(26); CK(fi("personajes/baboso.txt") && !fi("personajes/gelatina.txt") && strstr((char *)fi("niveles/campo.txt")->d, "objeto baboso "), "Ctrl+Z lo deja como estaba, entero"); arbol();
    CK(abre_nodo("personajes/moneda.txt") && pulsa(A_BORRA, 0) && g_dlg.si, "quitar"); foto("10_quitar"); CK(pulsa(A_DLG_OK, 0) && en_lista(&g_lpe, "moneda") < 0 && !strstr((char *)fi("niveles/campo.txt")->d, "objeto moneda"), "fuera, tambien de los niveles"); monta(M_JUGAR); (void)espera_monta(); CK(!g_nerr, "y se monta: %s", g_err_t[0]); t_ms += 100; ctrl(26); CK(fi("personajes/moneda.txt") != 0, "vuelve"); arbol();
    pinta(); CK(pulsa(A_ANADE, N_NIVEL), "anadir un nivel"); ctrl(1); escribe_("La Playa"); (void)neo_est_key(13); CK(igual(g_sel.n, "la_playa") && niv_lee("la_playa") && g_n.w == 40, "la playa"); foto("11_playa"); CK(pulsa(A_SUBE, 0) && g_sel.i == 2 && igual(g_lni.n[2], "la_playa"), "va antes que el jefe"); CK(pulsa(A_JUGAR_NIVEL, 0), "y se juega"); (void)espera_monta(); pasa(100); CK(!g_nerr && rv("nivel_actual", 0, 1) == 2 && JP(0, 1) == 1, "de verdad: %s", g_err_t[0]);
    pinta(); CK(pulsa(A_ANADE, N_CANCION), "anadir una cancion"); ctrl(1); escribe_("paseo"); (void)neo_est_key(13); monta(M_JUGAR); (void)espera_monta(); CK(!g_nerr && igual(g_sel.n, "paseo"), "tambien se monta: %s", g_err_t[0]); foto("12_cancion");
    CK(pulsa(A_COPIA, 0) && igual(g_sel.n, "paseo2"), "una copia: %s", g_sel.n);
}
static void los_errores(void)
{
    CK(abre_nodo("codigo/principal.ns") && g_pest == PE_TEXTO, "el codigo"); foto("13_codigo"); uint32_t n; CK(strstr(ce_text(&n), "def principal():") != 0, "se ve"); int l, c, q, s; ce_goto_line(1); for (int i = 0; i < 40; i++) (void)neo_est_key(14); ce_status(&l, &c, &q, &s); CK(l > 3, "baja hasta el final: %d", l);
    uint32_t ab = t_abiertas; (void)neo_est_key(5); escribe_("\nesto no es nada\n"); pasa(100); (void)espera_monta(); CK(g_nerr >= 1 && strstr(g_err_t[0], "codigo/principal.ns, l\303\255nea ") == g_err_t[0], "el error, solo con parar de escribir: %s", g_err_t[0]); CK(t_abiertas == ab && J.jugando, "y la partida sigue"); foto("14_error");
    CK(abre_nodo("niveles/campo.txt") && pulsa(A_ERROR, 0) && igual(g_sel.ruta, "codigo/principal.ns"), "pulsar el error lleva a su archivo"); ce_status(&l, &c, &q, &s); CK(l > 5, "y a su linea: %d", l);
    ctrl(26); for (int i = 0; i < 30 && strstr(ce_text(&n), "nada\n"); i++) ctrl(26); pasa(100); (void)espera_monta(); pasa(3); CK(!g_nerr, "deshacer lo arregla: %s", g_err_t[0]); CK(g_listo || t_vivas, "y avisa");
    CK(pulsa(A_VISTA, 2), "la vista experta"); (void)abre_nodo("codigo/principal.ns"); CK(pulsa(A_PEST, PE_GEN), "el ensamblador"); CK(strstr(ce_text(&n), "principal:") != 0, "generado"); pasa(20); foto("15_experta"); CK(nodo_de("motor/juego.ns") >= 0, "y el motor"); CK(pulsa(A_VISTA, 0), "la sencilla"); foto("16_sencilla"); CK(nodo_de("codigo/principal.ns") < 0 && g_sel.tipo == N_JUEGO, "sin codigo"); CK(pulsa(A_VISTA, 1), "la completa");
    (void)abre_nodo("proyecto.txt"); CK(pulsa(A_PEST, PE_CART) && pulsa(A_EXPORTA, 0), "exportar"); (void)espera_monta(); pasa(3); foto("17_cartucho"); CK(P("salida/chips/901-p1.p1")[0] || strstr(P("salida/informe.txt"), "Lo que ocupa"), "los chips"); CK(strstr(P("salida/datos.ns"), "const VIVO = 0") != 0, "sin nada de pruebas"); CK(pulsa(A_ABRE_CARPETA, 0) && strstr(t_abierta, "/salida"), "su carpeta: %s", t_abierta);
    CK(pulsa(A_GRANDE, 0) && g_grande, "en grande"); pasa(3); foto("18_grande"); (void)neo_est_key(27); CK(!g_grande, "y Esc vuelve");
}
static void el_mando(void)
{
    (void)abre_nodo("personajes/heroe.txt"); g_foco_juego = 0; int z0 = -1; for (int i = 0; i < 12; i++) { t_pad = 1u << (i < 6 ? MF_ABAJO : MF_DCHA); pasa(1); t_pad = 0; pasa(1); pinta(); if (g_foco_z >= 0) z0 = g_foco_z; } CK(z0 >= 0, "el mando elige"); foto("19_mando");
    /* hasta una barra, y moverla */
    pinta(); int b = barra_de("salto"); g_foco_z = zona_de(A_BARRA, b); char a[40], d[40]; (void)dt("personajes/heroe.txt", "salto", a, sizeof a); t_pad = 1u << MF_DCHA; pasa(1); t_pad = 0; pasa(1); (void)dt("personajes/heroe.txt", "salto", d, sizeof d); CK(!igual(a, d), "la barra, con el mando: %s -> %s", a, d);
}
static void al_azar(void)
{
    for (int i = 0; i < 2500; i++) {
        if (i % 9 == 0) pinta();
        int x = (int)azar((uint32_t)t_w), y = (int)azar((uint32_t)t_h), q = (int)azar(20);
        if (q < 9) { (void)neo_est_click(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h); if (q < 4) { for (int k = 0; k < 3; k++) (void)neo_est_mouse((int)azar((uint32_t)t_w), (int)azar((uint32_t)t_h), 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 1, 0); } (void)neo_est_mouse(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); }
        else if (q < 12) (void)neo_est_mouse(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h, (int)azar(7) - 3, 0, q == 11);
        else if (q < 16) { static const char K[] = { 27, 13, 14, 16, 2, 6, 'a', '1', ' ', 9, 8, '.', ':' }; (void)neo_est_key(K[azar(sizeof K)]); }
        else if (q == 16) { g_ctrl = 1; (void)neo_est_key((char)(1 + azar(26))); g_ctrl = 0; }
        else if (q == 17) { t_w = 900 + (int)azar(541); t_h = 560 + (int)azar(301); pinta(); }
        else pasa((int)azar(6));
        if (!hay_proy() && azar(4) == 0 && g_npr) { pinta(); (void)abre_proy(g_pr[azar((uint32_t)g_npr)].n); }
    }
    t_w = 1440; t_h = 860; pinta();
}
int main(int argc, char **argv)
{
    prepara(); foto("01_inicio"); CK(!pulsa(A_PROY, 0), "aun no hay proyectos"); CK(nuevo_proy("plataformas"), "crear un proyecto: %s", g_msg); foto("02_proyecto"); CK(g_sel.tipo == N_NIVEL && igual(g_nombre, "Mi-juego"), "se abre en el primer nivel: %s", g_nombre);
    el_juego(); lo_demas(); los_errores(); el_mando();
    CK(pulsa(A_CASA, 0) && !hay_proy() && !J.puesto, "a los juegos"); CK(g_npr == 1 && igual(g_pr[0].tit, "Mi juego"), "ahi esta"); foto("20_inicio");
    CK(pulsa(A_NUEVO, 0) && g_msg_mal && !g_creando, "otro igual, no"); CK(pulsa(A_NUEVO_NOM, 0), "el nombre"); ctrl(1); escribe_("Guerra en el espacio"); CK(nuevo_proy("naves"), "naves"); CK(pulsa(A_JUGAR, 0), "jugar"); (void)espera_monta(); pasa(30); CK(J.jugando && !g_nerr, "se juega"); foto("21_naves");
    (void)pulsa(A_CASA, 0); CK(g_npr == 2 && igual(g_pr[0].tit, "Guerra en el espacio"), "el ultimo, delante"); CK(pulsa(A_PROY_MENU, 0) && g_dlg.si && pulsa(A_DLG_OK, 0) && g_npr == 1, "borrarlo");
    { static const char *const O[] = { "vacio", "ensamblador" }; for (int i = 0; i < 2; i++) { (void)pulsa(A_NUEVO_NOM, 0); ctrl(1); escribe_(O[i]); CK(nuevo_proy(O[i]), "%s", O[i]); CK(pulsa(A_JUGAR, 0), "jugar"); (void)espera_monta(); pasa(10); CK(J.jugando && !g_nerr, "%s se juega: %s", O[i], g_err_t[0]); foto(O[i]); (void)pulsa(A_CASA, 0); } }
    if (argc > 1) azar_s = (uint32_t)atoi(argv[1]);
    al_azar(); if (!hay_proy() && g_npr) (void)abre_proy(g_pr[0].n);
    neo_est_fuera(); t_lleno = 1; if (hay_proy()) { dt_pon("proyecto.txt", "autor", "yo"); pasa(60); CK(g_msg_mal, "disco lleno: lo dice"); }
    printf("%s Neo Geo, el estudio (1411): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
