/* SOMA_1417_NEOGEO_PRUEBAS: el explorador, las partidas guardadas y las demostraciones, en el estudio (incluido en neo_est.c). Lo que dice el explorador
 * (neo_prue.c) queda en salida/pruebas.txt; las partidas, en pruebas/NOMBRE.txt */
struct prue { int hay, pasa, decimas, puntos, lento, llega, muertes, probado, nmue; struct { int x, y, n; } mue[12]; int zy, zx; };
static struct lista g_lpr, g_ldm; static int g_prsel, g_pr_cuanto; static char g_prue_n[32]; static uint64_t g_prue_t0;
static int nivel_probando(const char *n) { return g_monta == M_PRUEBA && (!g_prue_n[0] || igual(g_prue_n, n)); }
/* lo que se sabe de un nivel ("nivel ") o de una partida ("partida "). zona: a donde se ha llegado, un bit por cuadro de 32 puntos */
static uint8_t g_przona[128 * 64];
static int pru_lee(const char *cl, const char *nom, struct prue *q, int zona_)
{
    memset(q, 0, sizeof *q); struct fich *f = fi("salida/pruebas.txt"); if (!f) return 0;
    char pre[60]; cpy(pre, cl, sizeof pre); cat(pre, nom, sizeof pre); int mia = 0; if (zona_) memset(g_przona, 0, sizeof g_przona);
    for (const char *p = (const char *)f->d; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if (*p != ' ') { uint32_t L = sl(pre); mia = empieza(p, pre) && p + L == e; if (mia) q->hay = 1; }
        else if (mia) {
            const char *s = salta(p), *z = s; int v = 0; while (z < e && *z != ' ') z++; z = salta(z);
            if (empieza(s, "pasa ")) { q->pasa = 1; if (entero(&z, &v)) { q->decimas = v * 10; if (*z == '.') { z++; if (entero(&z, &v)) q->decimas += v; } } }
            else if (empieza(s, "puntos ")) { if (entero(&z, &v)) q->puntos = v; } else if (empieza(s, "lento ")) { if (entero(&z, &v)) q->lento = v; } else if (empieza(s, "llega ")) { if (entero(&z, &v)) q->llega = v; } else if (empieza(s, "muertes ")) { if (entero(&z, &v)) q->muertes = v; } else if (empieza(s, "probado ")) { if (entero(&z, &v)) q->probado = v; }
            else if (empieza(s, "muere ") && q->nmue < 12 && cl[0] == 'n') { int a, b, c; if (entero(&z, &a) && (z = salta(z), entero(&z, &b)) && (z = salta(z), entero(&z, &c))) { q->mue[q->nmue].x = a; q->mue[q->nmue].y = b; q->mue[q->nmue++].n = c; } }
            else if (empieza(s, "zona ")) { if (zona_ && q->zy < 128) for (int x = 0; z + x < e && x < 512; x++) { if (z[x] == '#') g_przona[q->zy * 64 + (x >> 3)] |= (uint8_t)(1u << (x & 7)); if (x >= q->zx) q->zx = x + 1; } q->zy++; }
        }
        p = *e ? e + 1 : e;
    }
    return q->hay;
}
static void pru_empieza(const char *niv)                                  /* 0: todos */
{
    if (g_monta) { avisa_("Espera a que acabe lo que se est\303\241 montando.", "", 1); return; }
    texto_cierra(); vuelca(1); if (g_j.puesto) nj_orden(NJ_PARA, 0);
    g_foco_juego = 0; g_sala = g_toca = 0; char t[100] = "segundos ", r[320]; static const int S[] = { 300, 900, 3600 }; num(t, sizeof t, S[g_pr_cuanto]); cat(t, "\n", sizeof t); if (niv) { cat(t, "nivel ", sizeof t); cat(t, niv, sizeof t); cat(t, "\n", sizeof t); } cpy(g_prue_n, niv ? niv : "", sizeof g_prue_n);
    completa(r, sizeof r, "salida"); (void)vfs_unid_mkdir(r); completa(r, sizeof r, "pruebas"); (void)vfs_unid_mkdir(r); completa(r, sizeof r, "salida/prueba_que.txt"); (void)vfs_write(r, t, sl(t));
    if (!nj_trabaja(6, g_carpeta, g_nombre, 0)) { avisa_("Ahora no se puede: hay otro trabajo en marcha.", "", 1); return; }
    g_monta = M_PRUEBA; g_cambio = 0; g_prue_t0 = ahora(); g_ver++;
}
/* ha acabado: las partidas que ha encontrado, a la lista de pruebas:. Lo de antes de los niveles que no se han probado, se conserva */
static char *g_pr_antes; static uint32_t g_pr_antes_n;
static void pru_acaba(const struct nj_res *r)
{
    g_sim = 0; fi_olvida("salida/errores.txt"); if (r->r) { lee_errores(); if (!g_nerr) { cpy(g_err_t[0], r->err[0] ? r->err : "No se pudo probar.", sizeof g_err_t[0]); g_nerr = 1; } if (g_pr_antes) kfree(g_pr_antes); g_pr_antes = 0; return; }
    g_nerr = 0; fi_olvida("salida/pruebas.txt"); lee_lista("pruebas", &g_lpr); int nue = 0, bien = 0, tot = 0;
    if (g_prue_n[0] && g_pr_antes) {                                      /* solo uno: los demas, como estaban */
        struct fich *f = fi("salida/pruebas.txt"); if (f) { uint32_t cap = f->n + g_pr_antes_n + 8; uint8_t *d = (uint8_t *)kmalloc(cap); if (d) { uint32_t o = f->n; memcpy(d, f->d, f->n); int va = 0; char yo[48] = "nivel "; cat(yo, g_prue_n, sizeof yo); for (const char *p = g_pr_antes; *p; ) { const char *e = p; while (*e && *e != '\n') e++; const char *s = *e ? e + 1 : e; if (*p != ' ') va = empieza(p, "nivel ") && !(empieza(p, yo) && p + sl(yo) == e); if (va) { memcpy(d + o, p, (size_t)(s - p)); o += (uint32_t)(s - p); } p = s; } d[o] = 0; char ru[320]; completa(ru, sizeof ru, "salida/pruebas.txt"); (void)vfs_write(ru, (const char *)d, o); kfree(d); fi_olvida("salida/pruebas.txt"); } }
    }
    if (g_pr_antes) { kfree(g_pr_antes); g_pr_antes = 0; }
    for (int i = 0; i < g_lni.k; i++) { struct prue q; char p[96]; if (!pru_lee("nivel ", g_lni.n[i], &q, 0)) continue; tot++; if (!q.pasa) continue; bien++; ruta_de(p, sizeof p, "pruebas", g_lni.n[i]); fi_olvida(p); if (fi(p) && en_lista(&g_lpr, g_lni.n[i]) < 0 && g_lpr.k < 64) { cpy(g_lpr.n[g_lpr.k++], g_lni.n[i], 32); nue = 1; } }
    if (nue) escribe_lista("pruebas", &g_lpr);
    char t[80]; t[0] = 0; num(t, sizeof t, bien); cat(t, " de ", sizeof t); num(t, sizeof t, tot); cat(t, tot == 1 ? " nivel se puede pasar" : " niveles se pueden pasar", sizeof t); avisa(t);
}
static void pru_antes(void) { struct fich *f = fi("salida/pruebas.txt"); if (g_pr_antes) kfree(g_pr_antes); g_pr_antes = 0; if (f && (g_pr_antes = (char *)kmalloc(f->n + 1))) { memcpy(g_pr_antes, f->d, f->n); g_pr_antes[f->n] = 0; g_pr_antes_n = f->n; } }
/* lo que se acaba de jugar, a pruebas/. El motor lo apunta desde que empieza el nivel; al acabarlo, se copia aqui antes de que empiece otra vez */
static uint8_t g_ult[4096]; static char g_ult_niv[32];
static void pru_mira(void)
{
    static uint64_t t; if (!g_j.jugando || !g_dir_graba || !g_dir_grabsi || g_sala || g_prueba_e[0] || g_prueba_g[0] || ahora() - t < 250) return;
    t = ahora(); char niv[32]; int x, y; if (!g_ram) g_ram = (uint8_t *)kmalloc(65536);
    if (!g_ram || !nj_ram(g_ram) || g_ram[g_dir_grabsi & 0xFFFF] || !donde_va(niv, sizeof niv, &x, &y)) return;
    uint32_t k = (uint32_t)(g_ram[g_dir_grabn & 0xFFFF] << 8 | g_ram[(g_dir_grabn + 1) & 0xFFFF]); if (k < 4 || k > sizeof g_ult) return;
    g_ult_n = k; cpy(g_ult_niv, niv, sizeof g_ult_niv); for (uint32_t i = 0; i < k; i++) g_ult[i] = g_ram[(g_dir_graba + i) & 0xFFFF];
}
static int pru_puede(void) { return g_j.jugando && g_dir_graba && !g_sala && !g_prueba_e[0] && !g_prueba_g[0] && g_prueba_x < 0; }
static void pru_guarda(const char *nom)
{
    char n[40]; if (!limpio(nom, n, sizeof n)) { avisa_("Ese nombre no vale: pon letras y cifras.", "", 1); return; }
    char niv[32]; int x, y; if (!g_ram || !nj_ram(g_ram) || !donde_va(niv, sizeof niv, &x, &y)) { avisa_("A\303\272n no se ha jugado nada.", "", 1); return; }
    uint32_t k = (uint32_t)(g_ram[g_dir_grabn & 0xFFFF] << 8 | g_ram[(g_dir_grabn + 1) & 0xFFFF]), cu = 0; if (k <= 4096) for (uint32_t i = 0; i < k; i += 2) cu += g_ram[(g_dir_graba + i) & 0xFFFF];
    const uint8_t *de = 0; if (g_ult_n && (k > 4096 || cu < 240)) { de = g_ult; k = g_ult_n; cpy(niv, g_ult_niv, sizeof niv); }   /* acaba de empezar otra vez: vale la de antes */
    if (k < 4 || k > 4096) { avisa_("A\303\272n no se ha jugado nada.", "", 1); return; }
    lee_lista("pruebas", &g_lpr); if (en_lista(&g_lpr, n) >= 0 || en_lista(&g_lni, n) >= 0) { char b[40]; cpy(b, n, 28); for (int i = 2; i < 100; i++) { cpy(n, b, sizeof n); num(n, sizeof n, i); if (en_lista(&g_lpr, n) < 0 && en_lista(&g_lni, n) < 0) break; } }
    if (g_lpr.k >= 64) { avisa_("Ya hay 64: no caben m\303\241s.", "", 1); return; }
    uint32_t cap = k * 5 + 200; char *t = (char *)kmalloc(cap); if (!t) return; cpy(t, "nivel: ", cap); cat(t, niv, cap); cat(t, "\nmando:", cap); uint32_t o = sl(t); for (uint32_t i = 0; i + 1 < k; i += 2) { char q[16] = " "; num(q, sizeof q, de ? de[i] : g_ram[(g_dir_graba + i) & 0xFFFF]); cat(q, "*", sizeof q); num(q, sizeof q, de ? de[i + 1] : g_ram[(g_dir_graba + i + 1) & 0xFFFF]); uint32_t L = sl(q); memcpy(t + o, q, L); o += L; } t[o++] = '\n'; t[o] = 0;
    char r[96]; ruta_de(r, sizeof r, "pruebas", n); fi_pon(r, (uint8_t *)t, o, 0); cpy(g_lpr.n[g_lpr.k++], n, 32); escribe_lista("pruebas", &g_lpr); avisa_("Guardada: ", n, 0);
}
static void pru_ver(const char *n) { cpy(g_prueba_g, n, sizeof g_prueba_g); g_prueba_n[0] = g_prueba_e[0] = 0; g_prueba_x = -1; empieza_a_jugar(M_NIVEL); }
static void con_decimas(char *o, uint32_t cap, int d) { num(o, cap, d / 10); cat(o, ",", cap); num(o, cap, d % 10); cat(o, " s", cap); }

/* un nivel y, encima, por donde ha andado y donde ha muerto */
static void pinta_zonas(const char *n, const struct prue *q, int x, int y, int w, int h)
{
    struct niv *v = niv_lee(n); if (!v) return; int W = v->w * 16, H = v->h * 16, dw = w, dh = (int)((int64_t)w * H / W); if (dh > h) { dh = h; dw = (int)((int64_t)h * W / H); } if (dw < 8 || dh < 8) return;
    rr(x, y, dw, dh, 3, 0x000B101Au); corta(x, y, dw, dh);
    for (int j = 0; j < v->h; j++) for (int i = 0; i < v->w; ) { int t = v->tipo[v->m[j * v->w + i] & 4095], k = i + 1; if (!v->m[j * v->w + i]) t = 0; while (k < v->w && (v->m[j * v->w + k] ? v->tipo[v->m[j * v->w + k] & 4095] : 0) == t) k++; if (t) rect(x + i * dw / v->w, y + j * dh / v->h, k * dw / v->w - i * dw / v->w, t == 2 ? 2 : (j + 1) * dh / v->h - j * dh / v->h, t == 3 ? K_ERR : t == 2 ? 0x00B08050u : 0x003F4C66u); i = k; }
    for (int j = 0; j < q->zy; j++) for (int i = 0; i < q->zx; i++) if (g_przona[j * 64 + (i >> 3)] >> (i & 7) & 1) { int a = x + i * 32 * dw / W, b = y + j * 32 * dh / H; fb_fill_rect_alpha(a, b, x + (i + 1) * 32 * dw / W - a, y + (j + 1) * 32 * dh / H - b, 0x5034D399u); }
    for (int i = 0; i < v->no; i++) { struct persj *p = pers_lee(v->o[i].q); if (p && (p->modo == 11 || p->modo == 13 || p->modo <= 1)) { int a = x + v->o[i].x * dw / W, b = y + v->o[i].y * dh / H; fb_fill_circle(a + 5, b + 5, 4, p->modo <= 1 ? 0x00FFFFFFu : K_ACC); } }
    for (int i = 0; i < q->nmue; i++) { int r = 3 + (q->mue[i].n > 3) + (q->mue[i].n > 12) * 2 + (q->mue[i].n > 50) * 2; fb_fill_circle(x + (q->mue[i].x + 16) * dw / W, y + (q->mue[i].y > H - 8 ? H - 8 : q->mue[i].y + 16) * dh / H, r, K_ERR); }
    corta_no(); borde(x - 1, y - 1, dw + 2, dh + 2, 3, K_LINE);
    tx(x, y + dh + 4, 18, "Verde: por donde ha pasado. Rojo: donde lo matan. Blanco: el principio. Amarillo: la meta o el jefe.", 11, K_DIM, 0);
}
static void pinta_pruebas(int x, int y, int w, int h)
{
    lee_lista("pruebas", &g_lpr); lee_lista("demos", &g_ldm); int an = g_monta == M_PRUEBA, xx = x;
    if (an) { xx += boton(xx, y, 0, 34, I_CIERRA, "Dejarlo", 0, A_PRU, 3, "Se queda con lo que haya encontrado") + 12; tx(xx, y, 34, g_prue_n[0] ? "Jugando ese nivel una y otra vez\342\200\246" : "Jugando todos los niveles una y otra vez\342\200\246", 14, K_ACC, WF_BOLD); int s = (int)((ahora() - g_prue_t0) / 1000); char t[30]; t[0] = 0; num(t, sizeof t, g_pct); cat(t, " %  \302\267  ", sizeof t); num(t, sizeof t, s); cat(t, " s", sizeof t); tx(x + w - 96, y, 34, t, 13, K_DIM, 0); rr(x, y + 38, w, 4, 2, K_CAJA); rr(x, y + 38, w * (g_pct > 100 ? 100 : g_pct) / 100, 4, 2, K_ACC); }
    else { xx += boton(xx, y, 0, 34, I_PLAY, "Probar todos los niveles", 2, A_PRU, 0, "SOMA juega solo, a toda velocidad, para ver si se pueden pasar") + 12; static const char *const C[] = { "Un poco", "Normal", "A fondo" }; for (int i = 0; i < 3; i++) xx += boton(xx, y, 0, 34, 0, C[i], g_pr_cuanto == i, A_PRC, i, i == 0 ? "Hasta 5 minutos de juego por nivel: tarda unos segundos" : i == 1 ? "Hasta 15 minutos de juego por nivel" : "Hasta una hora de juego por nivel: para los dif\303\255ciles") + 4; if (pru_puede()) { int q = tw("Guardar lo jugado", 13, 0) + 44; if (xx + q < x + w) (void)boton(x + w - q, y, q, 34, I_LAPIZ, "Guardar lo jugado", 0, A_PRU, 2, "Desde que empez\303\263 este nivel. Luego se repite sola, para ver si sigue valiendo"); } }
    int yy = y + 46, fh = 38, nl = g_lni.k, np = 0, abajo = h > 430 ? 210 : h > 330 ? 130 : 0, al = h - 46 - abajo; corta(x, yy, w, al);
    for (int i = 0; i < g_lpr.k; i++) np += en_lista(&g_lni, g_lpr.n[i]) < 0;
    int tot = nl * fh + (np ? 30 + np * fh : 0); if (g_txt_desp > tot - al) g_txt_desp = tot - al;
    if (g_txt_desp < 0) g_txt_desp = 0;
    int f = yy - g_txt_desp; if (g_prsel >= nl) g_prsel = 0;
    for (int v = 0; v < nl + g_lpr.k; v++) {
        int niv = v < nl; const char *n = niv ? g_lni.n[v] : g_lpr.n[v - nl]; if (!niv && en_lista(&g_lni, n) >= 0) continue;
        if (!niv && np > 0) { np = -1; tx(x + 4, f + 6, 22, "PARTIDAS GUARDADAS", 11, K_DIM, WF_BOLD); f += 30; }
        if (f > yy - fh && f < yy + al) {
            struct prue q; (void)pru_lee(niv ? "nivel " : "partida ", n, &q, 0); int on = niv && v == g_prsel, b = bajo(A_PRSEL, v); rr(x, f, w, fh - 4, 7, on ? K_CAJA2 : b ? K_CAJA : K_PANEL); uint32_t c = nivel_probando(n) ? K_ACC : !q.hay ? 0x00485570u : q.pasa ? K_OK : K_ERR; fb_fill_circle(x + 15, f + 17, 5, c); txc(x + 30, f, 120, fh - 4, n, 13, K_TXT, WF_BOLD);
            char t[200]; t[0] = 0; if (nivel_probando(n)) cpy(t, "jugando\342\200\246", sizeof t); else if (!q.hay) cpy(t, "sin probar", sizeof t); else if (q.pasa) { cpy(t, niv ? "se puede pasar, en " : "vale: lo pasa en ", sizeof t); con_decimas(t, sizeof t, q.decimas); if (q.muertes) { cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, q.muertes); cat(t, q.muertes == 1 ? " muerte" : " muertes hasta conseguirlo", sizeof t); } if (q.lento) { cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, q.lento); cat(t, " cuadros lentos", sizeof t); } } else if (niv) { cpy(t, "no lo ha conseguido: ", sizeof t); num(t, sizeof t, q.muertes); cat(t, " muertes. Mira el dibujo, o prueba A fondo", sizeof t); } else cpy(t, "ya no pasa el nivel", sizeof t);

            char r[96]; ruta_de(r, sizeof r, "pruebas", n); int hay = fi(r) != 0, bx = x + w - 6; if (!niv) { bx -= 30; (void)boton(bx, f + 3, 28, 28, I_BORRA, 0, 0, A_PRQ, v - nl, "Quitarla"); }
            if (hay) { int dm = en_lista(&g_ldm, n) >= 0; bx -= 66; (void)boton(bx, f + 3, 62, 28, 0, "Demo", dm, A_PRD, v, dm ? "Sale en el t\303\255tulo si nadie juega. Pulsa para quitarla" : "Que salga en el t\303\255tulo si nadie juega"); bx -= 66; (void)boton(bx, f + 3, 62, 28, I_OJO, "Ver", 0, A_PRV, v, "Ver esa partida en el juego"); }
            if (niv && !an) { bx -= 34; (void)boton(bx, f + 3, 30, 28, I_REPITE, 0, 0, A_PR1, v, "Probar solo este"); }
            txc(x + 156, f, bx - x - 162, fh - 4, t, 13, q.hay && !q.pasa ? 0x00F3C6CDu : K_DIM, 0); if (niv) zona(x, f, bx - x, fh - 4, A_PRSEL, v);
        }
        f += fh;
    }
    corta_no(); if (abajo && g_prsel < nl) { struct prue q; (void)pru_lee("nivel ", g_lni.n[g_prsel], &q, 1); pinta_zonas(g_lni.n[g_prsel], &q, x + 1, y + h - abajo + 12, w - 2, abajo - 40); }
}
static int pru_accion(int a, int v)
{
    const char *n = v < g_lni.k ? g_lni.n[v] : v - g_lni.k < g_lpr.k ? g_lpr.n[v - g_lni.k] : "";
    switch (a) {
    case A_PRU: if (v == 0) { pru_antes(); pru_empieza(0); } else if (v == 3) nj_cancela(); else if (v == 2) dlg_abre(D_PRUN, "Guardar lo jugado", "Los botones que has pulsado desde que empez\303\263 el nivel.", "Guardar", "mi_partida", 0); return 1;
    case A_PRC: g_pr_cuanto = v; return 1;
    case A_PRSEL: if (v < g_lni.k) g_prsel = v; return 1;
    case A_PR1: if (v < g_lni.k) { char q[32]; cpy(q, n, sizeof q); g_prsel = v; pru_antes(); pru_empieza(q); } return 1;
    case A_PRV: { char q[32]; cpy(q, n, sizeof q); if (q[0]) pru_ver(q); return 1; }
    case A_PRD: { lee_lista("demos", &g_ldm); int i = en_lista(&g_ldm, n); if (i >= 0) { for (; i + 1 < g_ldm.k; i++) cpy(g_ldm.n[i], g_ldm.n[i + 1], 32); g_ldm.k--; } else if (g_ldm.k < 64) cpy(g_ldm.n[g_ldm.k++], n, 32); if (g_ldm.k) escribe_lista("demos", &g_ldm); else dt_pon("proyecto.txt", "demos", 0); return 1; }
    case A_PRQ: if (v < g_lpr.k) { char q[32], r[96]; cpy(q, g_lpr.n[v], sizeof q); ruta_de(r, sizeof r, "pruebas", q); int i = v; for (; i + 1 < g_lpr.k; i++) cpy(g_lpr.n[i], g_lpr.n[i + 1], 32); g_lpr.k--; if (g_lpr.k) escribe_lista("pruebas", &g_lpr); else dt_pon("proyecto.txt", "pruebas", 0); lee_lista("demos", &g_ldm); if (en_lista(&g_ldm, q) >= 0) { cpy(g_lpr.n[63], q, 32); int k = en_lista(&g_ldm, q); for (; k + 1 < g_ldm.k; k++) cpy(g_ldm.n[k], g_ldm.n[k + 1], 32); g_ldm.k--; if (g_ldm.k) escribe_lista("demos", &g_ldm); else dt_pon("proyecto.txt", "demos", 0); } fi_pon(r, 0, 0, 0); } return 1;
    default: return 0;
    }
}
