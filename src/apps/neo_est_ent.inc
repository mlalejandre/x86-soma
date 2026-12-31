/* SOMA_1411_NEOGEO_ESTUDIO: el raton, el teclado, el mando y el paso del tiempo (incluido en neo_est.c) */
#define EN_ANIM (g_pest == PE_ANIM || g_pest == PE_GOL)                    /* SOMA_1437_NEOGEO_GOLPES */
static void nuevo_pide(int tipo)
{
    g_dlg_tipo = tipo; const char *q = tipo == N_NIVEL ? "Un nivel nuevo" : tipo == N_PERS ? "Un personaje o una cosa" : tipo == N_CANCION ? "Una canci\303\263n nueva" : tipo == N_DIB ? "Un dibujo nuevo" : tipo == N_ESCENA ? "Una escena nueva" : "Un archivo de c\303\263digo";
    const char *t = tipo == N_PERS ? "Un enemigo, una moneda, una bala... Empieza con un monigote; luego dices qu\303\251 hace." : tipo == N_NIVEL ? "Con el suelo puesto y el jugador en su sitio." : tipo == N_ESCENA ? "Im\303\241genes y texto, para contar la historia. La primera sale al empezar." : "Ponle un nombre corto.";
    dlg_abre(D_NUEVO, q, t, "A\303\261adir", tipo == N_NIVEL ? "nivel" : tipo == N_PERS ? "enemigo" : tipo == N_CANCION ? "cancion" : tipo == N_DIB ? "dibujo" : tipo == N_ESCENA ? "escena" : "mio", 0);
}
static void nombre_corto(char *o, uint32_t cap) { cpy(o, g_sel.n, cap); for (uint32_t i = sl(o); i; i--) if (o[i - 1] == '.') { o[i - 1] = 0; break; } }
static void valor_pide(const char *ruta, const char *clave, const char *txt)
{
    char v[160]; (void)dt(ruta, clave, v, sizeof v); char a[96]; cpy(a, ruta, sizeof a); g_dlg_tipo = 0; dlg_abre(D_VALOR, "Cambiarlo", txt, "Aceptar", v, a); cpy(g_dlg.tit, igual(clave, "titulo") ? "El t\303\255tulo" : igual(clave, "nombre") ? "El nombre del juego" : igual(clave, "autor") ? "Qui\303\251n lo hace" : igual(clave, "numero") ? "El n\303\272mero de juego" : igual(clave, "anio") ? "El a\303\261o" : "Cambiarlo", sizeof g_dlg.tit); cpy(g_pop.clave, clave, sizeof g_pop.clave);
}
static void dlg_acepta(void)
{
    char t[420]; cpy(t, g_dbuf, sizeof t); int a = g_dlg.a; g_dlg.si = 0; char arg[96]; cpy(arg, g_dlg.arg, sizeof arg);
    switch (a) {
    case D_VALOR: for (char *p = t; *p; p++) if (*p == '\n') *p = ' '; dt_pon(arg, g_pop.clave, t); break;
    case D_NUEVO: anade(g_dlg_tipo, t, 0); break;
    case D_RENOMBRA: { char v[48]; if (g_dlg_tipo == N_DIB || g_dlg_tipo == N_COD) cpy(v, g_sel.n, sizeof v); else cpy(v, arg, sizeof v); renombra(g_dlg_tipo, v, t); break; }
    case D_BORRA: quita_nodo(); break;
    case D_GOLN: gol_nombre(arg, t); break;
    case D_BUSCA: busca_todo(t); break;                                  /* SOMA_1439_NEOGEO_BUSCA */
    case D_BUSC2: bus_cambia(t); break;
    case D_BREN: bus_ren(t); break;
    case D_QUEES: if (g_su_ir != 0xFFFFFFFFu) (void)bus_def(g_su_ir); break;   /* SOMA_1440_NEOGEO_SUGIERE */
    case D_FILAS: { const char *p = t; int v; if (entero(&p, &v)) can_filas(v); break; }
    case D_PRUN: pru_guarda(t); break;
    case D_COPIA: if (cop_guarda(t)) avisa("Copia guardada."); break;
    case D_COPV: cop_vuelve(arg); break;
    case D_COPB: { char q[96] = "copias/", r[320]; cat(q, arg, sizeof q); completa(r, sizeof r, q); (void)vfs_delete(r); cop_lee(); break; }
    case D_DEPV: dep_escribe(g_dlg_tipo, t); break;
    case D_HTXT: case D_HCLAVE: his_acepta(a, t); break;
    case D_EFN: efe_nombre(arg, t); break;
    case D_INN: if (g_isel < g_nin) ins_nombre(g_isel, t); break;
    case D_PTAM: { const char *p = t; int w, h; if (entero(&p, &w) && *(p = salta(p)) && (p++, entero(&p, &h))) pix_tam(w, h); else avisa_("As\303\255: 32x32", "", 1); break; }
    case D_TAM: { const char *p = t; int w, h; if (entero(&p, &w) && *(p = salta(p)) && (p++, entero(&p, &h))) niv_tam(w, h); else avisa_("As\303\255: 64x14", "", 1); break; }
    case D_BORRA_PROY: { char r[320]; car_de(arg, r, sizeof r); /* SOMA_1434_NEOGEO_DESMONTADO */ if (empieza(r, "/tmp")) { char q[340]; cpy(q, r, sizeof q); cat(q, arg[0] == DES_MARCA ? "/codigo/p_00.asm" : "/proyecto.txt", sizeof q); (void)vfs_delete(q); } else (void)vfs_unid_borrar_rec(r); proy_lista(); avisa("Borrado."); break; }
    default: break;
    }
    g_ver++;
}
static void menu_abre(int k, int x, int y, int w)
{
    char v[96]; (void)v; pop_abre(x, y, w < 250 ? 250 : w, A_MENU, g_cam[k].ruta, g_cam[k].clave); g_pop.quiere = g_cam[k].que; char t[48];
    switch (g_cam[k].que) {
    case Q_MODO: for (int i = 0; MODOS[i]; i++) { cpy(t, MODOS[i], sizeof t); cat(t, "|", sizeof t); cat(t, MODOS_QUE[i], sizeof t); pop_mas(t); } if (g_pop.w < 330) g_pop.w = 330; break;
    case Q_BALA: pop_mas("nada"); for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && p->modo == 7) pop_mas(g_lpe.n[i]); } break;
    case Q_EFECTO: pop_mas("nada"); for (int i = 0; i < g_lef.k; i++) pop_mas(g_lef.n[i]); break;
    case Q_MUSICA: pop_mas("nada"); for (int i = 0; i < g_lca.k; i++) pop_mas(g_lca.n[i]); break;
    case Q_DIBUJO: if (igual(g_cam[k].clave, "fondo")) pop_mas("nada"); for (int i = 0; i < g_ndib; i++) pop_mas(g_dib[i]); break;
    case Q_CIELO: pop_mas("nada"); for (int i = 0; i < N_CIELOS; i++) pop_mas(CIELOS[i][0]); break;                     /* SOMA_1422 */
    case Q_CAMARA: pop_mas("sigue|al jugador"); pop_mas("avanza|sola, como en los de naves"); break;
    case Q_GENERO: { static const char *const G[] = { "otro", "accion", "plataformas", "naves", "lucha", "puzles", "deportes", "coches", "rol", 0 }; for (int i = 0; G[i]; i++) pop_mas(G[i]); break; }
    /* SOMA_1416 */
    case Q_ESCENA: pop_mas("nada"); for (int i = 0; i < g_les.k; i++) pop_mas(g_les.n[i]); break;
    case Q_ATAQUE: for (int i = 0; ATAQUES[i]; i++) { cpy(t, ATAQUES[i], sizeof t); cat(t, "|", sizeof t); cat(t, ATAQUES_QUE[i], sizeof t); pop_mas(t); } break;
    case Q_SUELTA: pop_mas("nada"); for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && p->modo > 1 && p->modo != 7) pop_mas(g_lpe.n[i]); } break;
    case Q_SEGUNDO: pop_mas("nada|el mismo, en otros colores"); for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && p->modo <= 1) pop_mas(g_lpe.n[i]); } break;
    case Q_MORIR: pop_mas("nivel|se vuelve al punto de control"); pop_mas("sitio|sigue donde estaba"); break;
    case Q_FONDO: pop_mas("nada"); for (int i = 0; i < g_ndib; i++) { char r[96] = "graficos/"; cat(r, g_dib[i], sizeof r); struct img *m = im(r); if (m && m->w >= 320 && m->h >= 224) pop_mas(g_dib[i]); } break;
    case Q_HZ: g_pop.w = 260; pop_hz(); break;                          /* SOMA_1441_NEOGEO_GRABA */
    default: if (g_cam[k].que >= Q_GBOTON) gol_pop(g_cam[k].que); break;
    }
}
static void menu_elige(int k)
{
    char t[96]; cpy(t, g_pop.it[k], sizeof t); for (char *p = t; *p; p++) if (*p == '|') { *p = 0; break; } g_pop.si = 0;
    if (bus_pop(g_pop.a, t) || ani_pop(g_pop.a, t) || mr_pop(g_pop.a, t) || son_pop(g_pop.a, t) || his_pop(t) || zon_pop(g_pop.a, t)) return;   /* SOMA_1427_NEOGEO_ZONAS; ani_pop, SOMA_1442_NEOGEO_PISADAS; mr_pop, SOMA_1443_NEOGEO_MARCADOR */
    if (g_pop.a != A_MENU) return;
    if (g_pop.quiere >= Q_GBOTON && g_pop.quiere < Q_HZ) { gol_elige(g_pop.quiere, t); return; }   /* SOMA_1437_NEOGEO_GOLPES */
    if (g_pop.quiere == Q_DIBUJO || g_pop.quiere == Q_FONDO) { if (igual(t, "nada")) dt_pon(g_pop.ruta, g_pop.clave, "no"); else { char q[96] = "graficos/"; cat(q, t, sizeof q); dt_pon(g_pop.ruta, g_pop.clave, q); } }
    else if (g_pop.quiere == Q_CIELO) { const char *v = 0; for (int i = 0; i < N_CIELOS; i++) if (igual(t, CIELOS[i][0])) v = CIELOS[i][1]; dt_pon(g_pop.ruta, "cielo", v); }
    else if (g_pop.quiere == Q_CAMARA) dt_pon(g_pop.ruta, "camara", igual(t, "avanza") ? "avanza 60" : 0);
    else dt_pon(g_pop.ruta, g_pop.clave, igual(t, "nada") ? 0 : t);
}
/* "codigo/principal.ns, linea 12: ..." */
static void error_ir(int i)
{
    char r[96]; const char *t = g_err_t[i]; uint32_t k = 0; while (t[k] && t[k] != ',' && t[k] != ':' && k + 1 < sizeof r) { r[k] = t[k]; k++; } r[k] = 0; int l = 0; const char *p = t + k; if (empieza(p, ", l\303\255nea ")) { p += 9; (void)entero(&p, &l); }
    if (*p == ':') p = salta(p + 1);
    g_foco_juego = 0; g_grande = 0; if (empieza(r, "salida/")) { if (g_vista < 2) { g_vista = 2; arbol(); } return; }
    if (elige_ruta(r, PE_TEXTO, l)) { if (g_pest != PE_TEXTO) { if (g_vista < 1) g_vista = 1; elige_pest(PE_TEXTO, l); } if (l) ce_set_error(l, p); }
}
static int z_de(int a, int v) { for (int i = g_nz - 1; i >= 0; i--) if (g_z[i].a == a && g_z[i].v == v) return i; return -1; }
static void accion(int a, int v, int mx, int my)
{
    g_ver++; if (a != A_JUEGO && a != A_NADA) { g_nfoco = a == A_NUEVO_NOM; g_ia_foco = 0; g_dep_foco = 0; }
    switch (a) {
    case A_NODO: if (v < g_nno) { g_foco_juego = 0; elige(&g_no[v], g_pest, 0); } break;
    case A_ANADE: nuevo_pide(v); break;
    case A_VISTA: g_vista = v; arbol(); ajustes_guarda(); if (((g_pest == PE_TEXTO || g_pest == PE_DEP) && v == 0) || (g_pest == PE_GEN && v < 2)) elige(&g_sel, PE_MAPA, 0); if (g_sel.tipo == N_NADA || ((g_sel.tipo == N_DIB || g_sel.tipo == N_COD) && !v)) elige(&g_no[0], PE_VER, 0); break;
    case A_PEST: elige_pest(v, 0); break;
    case A_JUGAR: g_prueba_n[0] = g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_prueba_x = -1; empieza_a_jugar(M_JUGAR); break;
    case A_JUGAR_NIVEL: if (g_sel.tipo == N_NIVEL) { cpy(g_prueba_n, g_sel.n, sizeof g_prueba_n); g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_prueba_x = -1; empieza_a_jugar(M_NIVEL); } break;
    case A_JUEGO: if (g_j.pausa) nj_orden(NJ_SIGUE, 0); g_foco_juego = 1; break;
    case A_PAUSA: if (!g_j.jugando) { accion(A_JUGAR, 0, 0, 0); break; } if (g_j.pausa && g_dep_foto) { dep_paso(NGD_SIGUE); break; } if (g_j.pausa) { nj_orden(NJ_SIGUE, 0); g_foco_juego = 1; } else { nj_orden(NJ_PAUSA, 0); g_foco_juego = 0; } break;
    case A_PASO: nj_orden(NJ_PASO, 0); g_foco_juego = 0; break;
    case A_REPITE: nj_orden(NJ_REPITE, 0); break;
    case A_REINI: nj_orden(NJ_REINICIA, 0); g_foco_juego = 1; break;
    case A_SONIDO: nj_orden(NJ_SONIDO, !g_j.sonido); break;
    case A_GRANDE: g_grande = !g_grande; if (g_grande) g_foco_juego = 1; break;
    case A_TIEMPO: g_arrastra = -2; g_foco_juego = 0; nj_orden(NJ_PAUSA, 0); { uint32_t b = g_j.ultimo - g_j.primero; int q = mx - g_rtiempo.x; if (q < 0) q = 0; if (q > g_rtiempo.w) q = g_rtiempo.w; if (g_rtiempo.w) nj_orden(NJ_IR, g_j.primero + (uint32_t)((uint64_t)b * (uint32_t)q / (uint32_t)g_rtiempo.w)); } break;
    case A_DES: texto_cierra(); if (deshaz(g_des, &g_ndes, g_reh, &g_nreh)) { arbol(); if (g_pest == PE_TEXTO) texto_abre(g_sel.ruta, 0); } break;
    case A_REH: if (deshaz(g_reh, &g_nreh, g_des, &g_ndes)) { arbol(); if (g_pest == PE_TEXTO) texto_abre(g_sel.ruta, 0); } break;
    case A_CASA: a_inicio(); break;
    case A_BARRA: g_foco_juego = 0; if (v < g_nbar) { g_arrastra = v; barra_mueve(&g_bar[v], mx); } break;
    case A_MENU: g_foco_juego = 0; if (v < g_ncam) { int z = z_de(A_MENU, v); if (z >= 0) menu_abre(v, g_z[z].x, g_z[z].y + g_z[z].h + 2, g_z[z].w); } break;
    case A_POP: menu_elige(v); break;
    case A_POP_CIERRA: g_pop.si = 0; break;
    case A_SINO: if (v / 2 < g_ncam) dt_pon(g_cam[v / 2].ruta, g_cam[v / 2].clave, v & 1 ? "no" : "si"); break;
    case A_TEXTO: g_foco_juego = 0; if (v < 1000 && v < g_nbar) { char c[32], r[96]; cpy(c, g_bar[v].clave, sizeof c); cpy(r, g_bar[v].ruta, sizeof r); char q[80] = "Un n\303\272mero, de "; pon_cent(q, sizeof q, g_bar[v].min); cat(q, " a ", sizeof q); pon_cent(q, sizeof q, g_bar[v].max); cat(q, ". Con decimales, si hace falta.", sizeof q); valor_pide(r, c, q); } else if (v >= 1000 && v - 1000 < g_ncam) valor_pide(g_cam[v - 1000].ruta, g_cam[v - 1000].clave, ""); break;
    case A_DLG_OK: dlg_acepta(); break;
    case A_DLG_NO: g_dlg.si = 0; break;
    case A_ERROR: error_ir(v); break;
    case A_ERR_CIERRA: g_nerr = 0; break;
    case A_PROY: (void)abre_proy(g_pr[v].n); break;
    case A_PROY_MENU: { char t[200] = "\302\253"; cat(t, g_pr[v].tit, sizeof t); cat(t, "\302\273 y todo lo que lleva se borran del disco. No se puede deshacer.", sizeof t); if (g_pr[v].n[0] == DES_MARCA) cat(t, " La ROM se queda donde est\303\241.", sizeof t); dlg_abre(D_BORRA_PROY, "\302\277Borrar este juego?", t, "Borrarlo", 0, g_pr[v].n); break; }
    case A_PLANT: g_plant = v; break;
    case A_NUEVO_NOM: tf_press(&g_ntf, mx, my, keyboard_shift_held()); break;
    case A_NUEVO: if (!g_creando) crea_proy(); break;
    case A_BORRA: g_borra_t = g_sel.tipo; cpy(g_borra_n, g_sel.n, sizeof g_borra_n); { char t[160] = "\302\253"; cat(t, g_sel.n, sizeof t); cat(t, g_sel.tipo == N_PERS ? "\302\273 se quita del juego y de los niveles. Se puede deshacer." : "\302\273 se quita del juego. Se puede deshacer.", sizeof t); dlg_abre(D_BORRA, "\302\277Quitarlo?", t, "Quitarlo", 0, 0); } break;
    case A_COPIA: { char b[48]; nombre_corto(b, sizeof b); if (g_sel.tipo != N_DIB && g_sel.tipo != N_COD) cpy(b, g_sel.n, sizeof b); char o[48]; cpy(o, g_sel.n, sizeof o); anade(g_sel.tipo, b, o); break; }
    case A_RENOM: { char b[48]; nombre_corto(b, sizeof b); g_dlg_tipo = g_sel.tipo; dlg_abre(D_RENOMBRA, "Cambiar el nombre", "Tambi\303\251n se cambia donde se use.", "Cambiarlo", b, g_sel.n); break; }
    case A_SUBE: mueve_nodo(-1); break;
    case A_BAJA_N: mueve_nodo(1); break;
    case A_EXPORTA: monta(M_EXPORTA); break;
    case A_ABRE_CARPETA: { extern void gui_open_file_manager(const char *folder); char r[220]; completa(r, sizeof r, "salida"); gui_open_file_manager(r); break; }
    case A_ANIM: g_anim = v; g_t0 = ahora(); g_paso = -1; g_apara = 0; g_ldesp = 0; break;
    case A_SUG: su_pon(v); break;
    default: if (!bus_accion(a, v) && !gol_accion(a, v) && !mapa_accion(a, v) && !pix_accion(a, v, mx) && !ani_accion(a, v, mx, my) && !mr_accion(a, v) && !son_accion(a, v, mx, my)) if (!his_accion(a, v) && !pru_accion(a, v) && !ia_accion(a, v, mx, my)) { if (!lista_accion(a, v) && !cop_accion(a, v)) (void)dep_accion(a, v, mx, my); } break;
    }
}

/* ---------------------------------------------------------------- raton */
static int g_ce_arr;
static int sel_fin(int r) { if (r == SEL_LISTO) { char v[320]; cpy(v, selector_ruta(&g_selc), sizeof v); int q = g_selq; g_selq = SQ_NADA; if (q == SQ_DIBUJO) pix_trae(v); else if (q == SQ_WAV) wav_trae(v); else if (q == SQ_MIDI) mid_trae(v); else if (q == SQ_GRABA) gra_trae(v); } g_ver++; return 1; }   /* SOMA_1413 */
static int est_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h; neo_est_init(); g_mx = mx; g_my = my; if (selector_activo(&g_selc)) return sel_fin(selector_clic(&g_selc, mx, my));
    g_foco_z = -1; busca_bajo(); g_pulsado = 1; g_ver++;
    for (int i = g_nz - 1; i >= 0; i--) if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) { accion(g_z[i].a, g_z[i].v, mx, my); return 1; }
    if (hay_proy() && !g_grande && !g_pop.si && !g_dlg.si) { if (g_pest == PE_DIB && pix_clic(mx, my)) return 1; if (EN_ANIM && ani_clic(mx, my)) return 1; if (g_pest == PE_SON && son_clic(mx, my)) return 1; if (g_pest == PE_MARCA && mr_clic(mx, my)) return 1; }
    if (g_dlg.si && g_dlg.campo) { tf_press(&g_dtf, mx, my, keyboard_shift_held()); return 1; }
    g_nfoco = 0; if (hay_proy() && !g_grande && g_pest == PE_MAPA && !g_pop.si && !g_dlg.si && mapa_clic(mx, my)) return 1;
    if (en(&g_red, mx, my)) { g_foco_juego = 0; if (g_pest == PE_TEXTO || g_pest == PE_GEN) { (void)ce_press(mx, my); g_ce_arr = 1; } }
    return 1;
}
static int est_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick)
{
    (void)x; (void)y; (void)w; (void)h; neo_est_init(); uint32_t v0 = g_ver; int movido = mx != g_mx || my != g_my; g_mx = mx; g_my = my; if (movido) g_foco_z = -1;
    if (selector_activo(&g_selc)) { if (selector_arrastra(&g_selc, mx, my, held)) g_ver++; if (wheel) { (void)selector_rueda(&g_selc, -wheel); g_ver++; } if (movido) g_ver++; return g_ver != v0; }
    busca_bajo(); if (!held) { if (g_arrastra != -1 && g_arrastra != -3) { g_arrastra = -1; g_ver++; } g_ce_arr = 0; g_pulsado = 0; }
    if (g_dlg.si) { if (g_dlg.campo && tf_drag(&g_dtf, mx, my, held)) g_ver++; return g_ver != v0; }
    if (g_nfoco && tf_drag(&g_ntf, mx, my, held)) g_ver++;
    if (g_ia_ver && g_ia_foco && tf_drag(&g_iatf, mx, my, held)) g_ver++;
    if (wheel && g_ia_ver && hay_proy() && !g_grande && en(&g_ria, mx, my)) { g_ia_desp += rueda_px(wheel, 60); g_ver++; return 1; }
    if (held && g_arrastra >= 0 && g_arrastra < g_nbar && movido) barra_mueve(&g_bar[g_arrastra], mx);
    else if (held && g_arrastra == -2 && movido) accion(A_TIEMPO, 0, mx, my);
    if (held && g_arrastra <= -4 && g_arrastra >= -6 && movido) (void)pix_accion(A_PRGB, -4 - g_arrastra, mx);
    if (held && movido && g_arrastra >= 200 && g_arrastra < 213) can_vol(g_arrastra - 200, mx); else if (held && movido && g_arrastra >= 100 && g_arrastra < 164) son_barra(g_arrastra - 100, mx);
    if (hay_proy() && !g_grande && !g_pop.si) { if (g_pest == PE_MAPA) mapa_raton(mx, my, held, rclick); else if (g_pest == PE_DIB) pix_raton(mx, my, held, rclick); else if (EN_ANIM) ani_raton(mx, my, held); else if (g_pest == PE_SON) son_raton(mx, my, held); else if (g_pest == PE_MARCA) mr_raton(mx, my, held); }
    if (g_pop.si) { if (wheel) { g_pop.desp -= rueda_pasos(wheel) * 2; g_ver++; } return g_ver != v0; }
    if (rclick && hay_proy() && !g_grande && !g_pop.si && bus_derecho(mx, my)) { g_ver++; return 1; }   /* SOMA_1439_NEOGEO_BUSCA */
    if (wheel && hay_proy() && g_pest == PE_TEXTO && en(&g_rha, mx, my)) { g_ha_desp -= rueda_px(wheel, 44); g_ver++; return 1; }
    if (wheel && !hay_proy()) { g_pr_desp -= rueda_px(wheel, 60); g_ver++; }
    else if (wheel && en(&g_rizq, mx, my)) { g_izq_desp -= rueda_px(wheel, 60); g_ver++; }
    else if (wheel && en(&g_rins, mx, my)) { g_ins_desp -= rueda_px(wheel, CEL_H); g_ver++; }
    else if (wheel && en(&g_rcen, mx, my) && g_pest != PE_TEXTO && g_pest != PE_GEN) { if (g_pest == PE_HIS && his_rueda(wheel, mx)) { } else if (g_pest == PE_COP) g_cop_desp -= rueda_px(wheel, 60); else if (g_pest == PE_DEP) { if (g_dep_que == 1) g_vdesp -= rueda_px(wheel, 60); else if (mx < g_rcen.x + g_rcen.w / 2) g_dep_desf -= rueda_px(wheel, 60); else g_dep_desp -= rueda_px(wheel, 60); } else if (g_pest == PE_SON) (void)son_rueda(wheel, mx, my); else if (g_pest == PE_DIB) (void)pix_rueda(wheel, mx, my); else if (EN_ANIM) { if (en(&g_rlin, mx, my)) g_ldesp -= rueda_px(wheel, 60); else g_tdesp -= rueda_px(wheel, 60); } else if (g_pest != PE_MAPA || !mapa_rueda(wheel, mx, my)) g_txt_desp -= rueda_px(wheel, 60); g_ver++; }
    if ((g_pest == PE_TEXTO || g_pest == PE_GEN) && hay_proy() && !g_grande && (en(&g_red, mx, my) || g_ce_arr) && ce_mouse(mx, my, held && g_ce_arr, en(&g_red, mx, my) ? wheel : 0)) g_ver++;
    return g_ver != v0;
}

/* ---------------------------------------------------------------- teclado */
static void vecina(int dx, int dy)                                        /* con el mando: a la zona de al lado */
{
    int d0 = g_pop.si || g_dlg.si ? g_nz_pop : 0, m = -1; int64_t mejor = 0; if (g_foco_z < d0) { for (int i = d0; i < g_nz; i++) if (g_z[i].a != A_POP_CIERRA && g_z[i].a != A_DLG_NADA) { g_foco_z = i; break; } busca_bajo(); g_ver++; return; }
    struct zona *a = &g_z[g_foco_z]; int cx = a->x + a->w / 2, cy = a->y + a->h / 2;
    for (int i = d0; i < g_nz; i++) if (i != g_foco_z && g_z[i].a != A_POP_CIERRA && g_z[i].a != A_DLG_NADA) {
        int ex = g_z[i].x + g_z[i].w / 2 - cx, ey = g_z[i].y + g_z[i].h / 2 - cy, l = dx ? ex * dx : ey * dy, t = dx ? ey : ex; if (t < 0) t = -t; if (l < 6) continue; int64_t c = (int64_t)l + (int64_t)t * 3; if (m < 0 || c < mejor) { m = i; mejor = c; } }
    if (m >= 0) { g_foco_z = m; busca_bajo(); g_ver++; }
}
static int atajo(int c)                                                   /* los que valen en todas partes */
{
    if (!keyboard_ctrl_held()) return 0;
    int txt = g_pest == PE_TEXTO || g_pest == PE_GEN;
    switch (c) {
    case 26: if (txt && ce_undo()) { g_ver++; return 1; } accion(A_DES, 0, 0, 0); return 1;
    case 25: if (txt && ce_redo()) { g_ver++; return 1; } accion(A_REH, 0, 0, 0); return 1;
    case 19: texto_cierra(); vuelca(1); monta(g_j.jugando ? M_VIVO : M_JUGAR); avisa("Guardado."); return 1;
    case 5: accion(A_JUGAR, 0, 0, 0); return 1;
    default: return 0;
    }
}
static int est_key(char ch)
{
    neo_est_init(); int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held(); g_ver++;
    if (selector_activo(&g_selc)) return sel_fin(selector_tecla(&g_selc, ch));
    if (g_dlg.si) { if (c == 27) { g_dlg.si = 0; return 1; } if (!g_dlg.campo) { if (c == 13 || c == 10) dlg_acepta(); return 1; } if (tf_key(&g_dtf, ch, ctrl, shift) == TF_ENTER) dlg_acepta(); return 1; }
    if (g_pop.si) { if (c == 27) g_pop.si = 0; else if ((c == 13 || c == 10) && g_foco_z >= 0 && g_foco_z < g_nz) accion(g_z[g_foco_z].a, g_z[g_foco_z].v, 0, 0); else if (!ctrl && (c == 16 || c == 14)) vecina(0, c == 14 ? 1 : -1); return 1; }
    if (!hay_proy()) {
        if (c == 27) return 0;
        if (g_nfoco) { if (tf_key(&g_ntf, ch, ctrl, shift) == TF_ENTER) accion(A_NUEVO, 0, 0, 0); return 1; }
        if (c == 13 || c == 10) { if (g_foco_z >= 0 && g_foco_z < g_nz) accion(g_z[g_foco_z].a, g_z[g_foco_z].v, 0, 0); else if (g_npr) (void)abre_proy(g_pr[0].n); return 1; }
    }
    if (hay_proy() && g_ia_ver && g_ia_foco && !g_grande) { if (c == 27) g_ia_foco = 0; else if (tf_key(&g_iatf, ch, ctrl, shift) == TF_ENTER) (void)ia_accion(A_IA, 6, 0, 0); return 1; }   /* SOMA_1418 */
    if (hay_proy() && g_pest == PE_DEP && g_dep_foco && !g_grande) { if (c == 27) { g_dep_foco = 0; tf_set(&g_dtfb, ""); } else (void)tf_key(&g_dtfb, ch, ctrl, shift); return 1; }   /* SOMA_1419 */
    if (g_foco_juego) { if (c == 27) { g_foco_juego = 0; if (g_grande) g_grande = 0; else nj_orden(NJ_PAUSA, 0); } return 1; }
    if (c == 27 && g_grande) { g_grande = 0; return 1; }
    if (hay_proy() && atajo(c)) return 1;
    if (hay_proy() && !g_grande && (g_pest == PE_TEXTO || g_pest == PE_GEN)) {
        if (g_pest == PE_TEXTO && g_sel.tipo == N_COD && !ce_barra() && su_tecla(c, ctrl, shift)) return 1;   /* SOMA_1440_NEOGEO_SUGIERE */
        if (c == 27) { if (ce_escape()) return 1; if (g_ha_que) { g_ha_que = 0; return 1; } return 0; }
        if (c == 6 && ctrl && shift && teclado_pulsada(0x21)) { bus_pide(); return 1; }                    /* SOMA_1439_NEOGEO_BUSCA: con la F; con la flecha es otra cosa */
        int r = ce_key(ch, ctrl, shift); if (g_pest == PE_TEXTO && g_sel.tipo == N_COD) su_tras(c, ctrl); if (r == CE_ACT_SAVE) { texto_cierra(); monta(g_j.jugando ? M_VIVO : M_JUGAR); } else if (r == CE_ACT_RUN) accion(A_JUGAR, 0, 0, 0); return 1;
    }
    if (hay_proy() && !g_grande && ((g_pest == PE_MAPA && mapa_tecla(c, ctrl, shift)) || (g_pest == PE_DIB && pix_tecla(c, ctrl, shift)) || (EN_ANIM && !ctrl && ani_tecla(c)) || (g_pest == PE_MARCA && !ctrl && mr_tecla(c)) || (g_pest == PE_SON && son_tecla(c, ctrl, shift)))) return 1;
    if (c == 27) return 0;
    if (!ctrl && (c == 16 || c == 14 || c == 2 || c == 6)) {
        if (g_foco_z >= 0 && g_foco_z < g_nz && (c == 2 || c == 6) && g_z[g_foco_z].a == A_BARRA && g_z[g_foco_z].v < g_nbar) { struct barra *b = &g_bar[g_z[g_foco_z].v]; char t[24]; int v = b->min; if (dt(b->ruta, b->clave, t, sizeof t)) (void)centesimas(t, &v); int p = (b->max - b->min) / 40; if (p < b->paso) p = b->paso; barra_pon(b, v + (c == 6 ? p : -p) / b->paso * b->paso); return 1; }
        vecina(c == 6 ? 1 : c == 2 ? -1 : 0, c == 14 ? 1 : c == 16 ? -1 : 0); return 1;
    }
    if ((c == 13 || c == 10 || c == ' ') && g_foco_z >= 0 && g_foco_z < g_nz) { struct zona z = g_z[g_foco_z]; accion(z.a == A_BARRA ? A_TEXTO : z.a, z.v, z.x + z.w / 2, z.y + z.h / 2); return 1; }
    return 1;
}
static int est_clip_op(int op)
{
    if (hay_proy() && g_ia_ver && g_ia_foco && !g_dlg.si) { g_ver++; return tf_clip(&g_iatf, op); }
    if (hay_proy() && g_pest == PE_SON && g_sel.tipo == N_CANCION && !g_foco_juego && !g_dlg.si && !g_grande) { if (op == CLIP_OP_PASTE) can_bloque(1); else { can_bloque(0); if (op == CLIP_OP_CUT) can_bloque(2); } g_ver++; return 1; }
    if (hay_proy() && g_pest == PE_DIB && !g_foco_juego && !g_dlg.si && !g_grande) { pix_opera(op == CLIP_OP_PASTE ? OP_PEGA : OP_COPIA); if (op == CLIP_OP_CUT) pix_opera(OP_BORRA); return 1; }
    if (g_dlg.si && g_dlg.campo) { g_ver++; return tf_clip(&g_dtf, op); }
    if (!hay_proy() && g_nfoco) { g_ver++; return tf_clip(&g_ntf, op); }

    if (hay_proy() && !g_foco_juego && (g_pest == PE_TEXTO || g_pest == PE_GEN)) { g_ver++; return ce_clip_op(op); }
    return 0;
}

/* ---------------------------------------------------------------- el tiempo */
static uint8_t g_tant[256];
/* SOMA_1435_NEOGEO_TECLAS: si entre dos vueltas de la ventana la tecla se ha apretado y soltado, tambien vale. g_tseguido: la ventana no ha dejado de dar vueltas
 * (lo que se pulse en otra no cuenta al volver) */
static uint8_t g_tveces[256]; static int g_tseguido;
static int recien_(uint8_t c) { int p = teclado_pulsada(c); uint8_t v = teclado_veces(c); int r = (p && !g_tant[c]) || (g_tseguido && v != g_tveces[c]); g_tant[c] = (uint8_t)p; g_tveces[c] = v; return r; }
static uint32_t g_man_ant; static uint64_t g_man_t; static int g_man_rep;
static void mando(uint32_t f)
{
    uint32_t n = f & ~g_man_ant, dir = f & (1u << MF_ARRIBA | 1u << MF_ABAJO | 1u << MF_IZQ | 1u << MF_DCHA); uint64_t t = ahora(); g_man_ant = f;
    if (n & 1u << MF_PAUSA) { if (g_foco_juego) (void)est_key(27); else if (g_j.jugando) accion(A_JUEGO, 0, 0, 0); return; }
    if (dir && !(n & dir)) { if (t - g_man_t < (g_man_rep ? 90u : 360u)) dir = 0; else g_man_rep = 1; } else if (dir) g_man_rep = 0;
    if (dir) { g_man_t = t; g_nfoco = 0; (void)est_key(dir & 1u << MF_ARRIBA ? 16 : dir & 1u << MF_ABAJO ? 14 : dir & 1u << MF_IZQ ? 2 : 6); }
    if (n & (1u << MF_SUR)) (void)est_key(13);
    if ((n & (1u << MF_ESTE)) && (g_dlg.si || g_pop.si || g_grande || g_cur || g_pcur)) (void)est_key(27);
    if ((n & (1u << MF_START)) && hay_proy()) accion(A_JUGAR, 0, 0, 0);
}
static int est_tick(void)
{
    neo_est_init(); uint32_t v0 = g_ver; uint64_t t = ahora(); int pct = 0, rap = 0;
    int suyo = g_foco_juego && !selector_activo(&g_selc) && !g_dlg.si && !g_pop.si; uint32_t f = nj_tick(suyo); nj_estado(&g_j);
    if (g_j.seq != g_j_seq) { g_j_seq = g_j.seq; rap = g_j.puesto; if (rap && (g_grande || g_j.repite) && !(g_j.seq & 7)) g_ver++; }
    if (g_j.jugando && !g_j.pausa) { static uint64_t tj; if (t - tj > 250) { tj = t; g_ver++; } }   /* el tiempo y lo que gasta */
    { static int pa; int q = g_j.jugando | g_j.pausa << 1 | g_j.repite << 2 | g_j.cargando << 3; if (q != pa) { pa = q; g_ver++; } if (rap && g_j.pausa) g_ver++; }
    mando(f);
    if (hay_proy() && !g_dlg.si) { { static uint64_t tt; g_tseguido = t - tt < 1500; tt = t; } if (recien_(0x43)) accion(A_JUGAR, 0, 0, 0); { int f12 = recien_(0x58), f2 = recien_(0x3C), iz = recien_(0xCB); if (g_pest == PE_TEXTO && !g_foco_juego && !g_pop.si) { if (f12) accion(A_BUS, keyboard_shift_held() ? 2 : 1, 0, 0); if (f2) accion(A_BUS, 3, 0, 0); if (iz && teclado_pulsada(0x38)) accion(A_BUS, 4, 0, 0); } } if (recien_(0x44)) accion(A_JUGAR_NIVEL, 0, 0, 0); if (recien_(0x40)) { if (g_dep_foto && g_j.pausa) accion(A_DEPS, NGD_SIGUE, 0, 0); else accion(A_PAUSA, 0, 0, 0); } if (recien_(0x41)) { if (g_dep_foto && g_j.pausa) accion(A_DEPS, keyboard_ctrl_held() ? NGD_INSTR : keyboard_shift_held() ? NGD_LINEA : NGD_SOBRE, 0, 0); else accion(A_PASO, 0, 0, 0); }   /* SOMA_1426_NEOGEO_PASOS: parado en una linea, F6 sigue y F7 va paso a paso */ if (recien_(0x42)) accion(A_REPITE, 0, 0, 0); if (recien_(0x57)) accion(A_GRANDE, 0, 0, 0); }
    static struct nj_res r; int e = nj_trabajo(&pct, &r); if (e && pct != g_pct) { g_pct = pct; g_ver++; }
    if (e == 2) { if (r.op == 3) { g_creando = 0; if (r.r) avisa_(r.err[0] ? r.err : "No se pudo crear.", "", 1); else { char n[96]; cpy(n, g_nombre, sizeof n); if (abre_proy(n)) avisa("Ya funciona. Pulsa Jugar."); } } else if (g_monta) monta_acaba(&r); g_ver++; }
    if (__atomic_load_n(&g_dep_ped_hay, __ATOMIC_ACQUIRE) && !g_monta) { g_dep_ped_hay = 0; dep_orden(); }   /* SOMA_1429_NEOGEO_ORDENES */
    if (hay_proy()) {
        dep_tick(); ia_tick(); pru_mira(); son_tick(); if (g_toca && g_pest == PE_SON && !(g_j.seq & 1)) g_ver++;
        vuelca(0);
        if (g_monta_luego && !g_monta) { int p = g_monta_luego; g_monta_luego = 0; monta(p); }
        /* lo que se cambia, a la partida: cuando se suelta la barra o se para de escribir */
        static uint64_t t_ce; static int ce_sucio; int s = ce_dirty(); static uint32_t ln; uint32_t l2; const char *ct = s ? ce_text(&l2) : 0; if (s) { uint32_t h = suma_h(l2, (const uint8_t *)ct, l2 > 4096 ? 4096 : l2) ^ l2; if (!ce_sucio || h != ln) { t_ce = t; ln = h; } } ce_sucio = s;
        if (s && t - t_ce > 1200 && t_ce) { texto_cierra(); g_cambio = t - 1000; }
        if (g_cambio && !g_monta && g_arrastra == -1 && !g_traz && t - g_cambio > (g_nsp ? 20u : 250u)) { if (g_j.jugando || g_nerr) monta(M_VIVO); else { g_cambio = 0; vuelca(1); } }
        if (EN_ANIM && g_sel.tipo == N_PERS && !g_grande) { static uint64_t ta; if (t - ta >= 33) { ta = t; g_ver++; } }
        if (g_j.jugando && g_vista == 2) { static uint64_t tb; if (t - tb > 200) { tb = t; g_ver++; } }
    }
    if (g_nfoco || g_ia_foco || g_dep_foco || (g_dlg.si && g_dlg.campo)) { static uint64_t tc; if (t - tc > 500) { tc = t; g_ver++; } }
    if (g_msg[0] && t - g_msg_t > (g_msg_mal ? 6000u : 2600u)) { g_msg[0] = 0; g_ver++; }
    if (g_j.aviso_mal && g_j.aviso[0] && !g_msg[0]) avisa_(g_j.aviso, "", 1);
    return g_ver != v0 ? 1 : rap ? 2 : 0;
}
void neo_est_init(void)
{
    if (g_init) return;
    g_init = 1; tf_init(&g_ntf, g_nbuf, sizeof g_nbuf, 0); g_ntf.prop = 1; tf_set(&g_ntf, "Mi juego"); ajustes_lee(); g_pant = P_INICIO; proy_lista(); g_plant = 0;
}
uint32_t neo_est_version(void) { return g_ver; }
int neo_est_ocupada(void) { return g_monta != 0 || g_creando; }
int neo_est_jugando(void) { return g_j.jugando && !g_j.pausa; }
static void est_abre(const char *p) { neo_est_init(); if (p && p[0]) { if (!hay_proy() || !igual(p, g_nombre)) (void)abre_proy(p); } else if (!hay_proy()) proy_lista(); g_ver++; }
static void est_fuera(void) { if (!g_init) return; if (hay_proy()) { texto_cierra(); vuelca(1); } g_foco_juego = 0; if (g_j.puesto) nj_orden(NJ_PAUSA, 0); }
/* las puertas: mientras se esta aqui, el editor de codigo es el del estudio */
#define CON_CE(F) int ce0 = ce_inst_elegido(); if (!ce_inst_aparte()) { ce_select(ce0); return 0; } int r = (F); ce_select(ce0); return r
void neo_est_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused) { int ce0 = ce_inst_elegido(); if (ce_inst_aparte()) est_render(x, y, w, h, focused); ce_select(ce0); }
int neo_est_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h) { CON_CE(est_click(mx, my, x, y, w, h)); }
int neo_est_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick) { CON_CE(est_mouse(mx, my, x, y, w, h, wheel, held, rclick)); }
int neo_est_key(char c) { CON_CE(est_key(c)); }
int neo_est_tick(void) { CON_CE(est_tick()); }
int neo_est_clip_op(int op) { CON_CE(est_clip_op(op)); }
void neo_est_abre(const char *p) { int ce0 = ce_inst_elegido(); if (ce_inst_aparte()) est_abre(p); ce_select(ce0); }
void neo_est_fuera(void) { int ce0 = ce_inst_elegido(); if (g_init && ce_inst_aparte()) est_fuera(); ce_select(ce0); }
int neo_est_render_rapido(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int32_t r[4]) { return est_render_rapido((int)x, (int)y, (int)w, (int)h, r); }
void neo_est_cierra(void) { neo_est_fuera(); if (!g_init) return; nj_estado(&g_j); if (g_j.puesto) nj_orden(NJ_PARA, 0); }
