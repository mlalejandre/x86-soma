/* SOMA_1413_NEOGEO_DIBUJO: el editor de animaciones (incluido en neo_est.c): los pasos de cada animacion, en una linea de tiempo, y las dos cajas del
 * personaje: el cuerpo (con lo que choca) y el golpe (donde pega, o por donde dispara) */
static int g_atraz, g_amx, g_amy, g_acaja, g_av0, g_ac[4]; static uint32_t g_atam; static struct rc g_ravis, g_rlin, g_rtira;       /* g_rtira: la tira con todos los dibujos */
static int g_cuadro;                                                      /* el que se dibuja (neo_est_pix.inc) */
static int g_azoom, g_aox, g_aoy, g_tdesp, g_rgbx, g_rgbw;
static int z_de(int a, int v);
static int pinta_gol_cab(struct persj *p, int x, int y, int w); static void pinta_gol_cuentas(const struct persj *p, int x, int y, int w); static void gol_escribe(const char *ruta, const struct persj *p);   /* SOMA_1437_NEOGEO_GOLPES */
static void anim_escribe(const char *ruta, const struct persj *p, int a)
{
    if (a == 8) { gol_escribe(ruta, p); return; }
    static char v[2000]; char k[24] = "anim "; cat(k, ANIMS[a], sizeof k); v[0] = 0; for (int i = 0; i < p->np[a]; i++) { if (i) cat(v, " ", sizeof v); num(v, sizeof v, p->p[a][i].d); cat(v, "*", sizeof v); num(v, sizeof v, p->p[a][i].t); if (p->p[a][i].s) { cat(v, "+", sizeof v); cat(v, p->sn[p->p[a][i].s - 1], sizeof v); } } if (p->una[a] && a != 6 && p->np[a]) cat(v, " una", sizeof v);
    if (a == 6 && p->np[a]) cat(v, " una", sizeof v);
    /* donde estaba; o, si es nueva, al final */
    struct fich *f = fi(ruta); const char *q; if (p->np[a] && f && !dt_linea((const char *)f->d, k, sl(k), &q)) { uint32_t n = f->n, L = sl(k) + sl(v) + 4; uint8_t *d = (uint8_t *)kmalloc(n + L + 2); if (!d) return; memcpy(d, f->d, n); if (n && d[n - 1] != '\n') d[n++] = '\n'; d[n] = 0; char *o = (char *)d; uint32_t cap = n + L + 2; cat(o, k, cap); cat(o, ": ", cap); cat(o, v, cap); cat(o, "\n", cap); fi_pon(ruta, d, sl(o), 0); return; }
    dt_pon(ruta, k, p->np[a] ? v : 0);
}
/* SOMA_1425_NEOGEO_CAJAS: g_csolo, las cajas que se mueven valen solo para el dibujo que se ve (g_cdib; g_ck, su paso): por donde le dan y por donde pega en ese dibujo */
static int g_cdib, g_ck, g_ac0[4];   /* SOMA_1428_NEOGEO_LUCHA: g_cver, con "Solo este dibujo", el que se ha elegido abajo para ver sus cajas (-1: el del paso) */
static void caja_clave(char *k, uint32_t cap, int golpe, int d) { cpy(k, golpe ? "golpe" : "cuerpo", cap); if (d >= 0) { cat(k, " ", cap); num(k, cap, d); } }
static const int *caja_de(const struct persj *p, int golpe, int d, int *o) { if (d >= 0 && d < 256 && p->hcj[d] & (1 << golpe)) { for (int k = 0; k < 4; k++) o[k] = p->cj[d][golpe * 4 + k]; return o; } if (golpe && p->modo == 23 && g_csolo) { o[0] = o[1] = o[2] = o[3] = 0; return o; } return golpe ? p->g : p->c; }
static void caja_escribe(const char *ruta, const char *clave, const int *c) { int uno = clave[0] == 'c' ? clave[6] == ' ' : clave[5] == ' ', mx = uno ? 255 : 127, mn = uno ? 0 : -128; char v[60]; v[0] = 0; for (int i = 0; i < 4; i++) { int q = c[i]; if (q > mx) q = mx; if (q < (i < 2 ? mn : 0)) q = i < 2 ? mn : 0; if (i) cat(v, " ", sizeof v); num(v, sizeof v, q); } dt_pon(ruta, clave, v); }
static int an_total(const struct persj *p, int a) { int t = 0; for (int i = 0; i < p->np[a]; i++) t += p->p[a][i].t; return t; }
static void pinta_animaciones(int x, int y, int w, int h)
{
    struct persj *p = pers_lee(g_sel.n); struct img *m = p ? im(p->img) : 0; int yy = y, xx = x; if (!p) return;
    int gol = g_anim == 8; const char *const *AQ = p->modo == 23 ? ANIMS_LUC : ANIMS_QUE; if (gol) yy += pinta_gol_cab(p, x, y, w) - 36;
    else for (int i = 0; i < 8; i++) { int hay = p->np[i] > 0, q = tw(AQ[i], 13, 0) + 22, on = g_anim == i; if (xx + q > x + w - 70) { xx = x; yy += 32; } rr(xx, yy, q, 28, 14, on ? K_ACC : bajo(A_ANIM, i) ? K_CAJA2 : hay ? K_CAJA : K_WIN); if (!hay && !on) borde(xx, yy, q, 28, 14, K_LINE); txcen(xx, yy, q, 28, AQ[i], 13, on ? 0x00141414u : hay ? K_TXT : K_DIM, on ? WF_BOLD : 0); zona(xx, yy, q, 28, A_ANIM, i); if (bajo(A_ANIM, i) && !hay) g_ayuda = "A\303\272n no tiene dibujos: pulsa y a\303\261\303\241delos abajo"; xx += q + 6; }
    yy += 36; int lh = 92, th = 86, hh = y + h - yy - lh - th - 12; if (hh < 80) { th = 0; hh = y + h - yy - lh - 6; } if (hh < 50) return;
    damero(x, yy, w, hh, 16); if (!m) { txcen(x, yy, w, hh, "No encuentro su dibujo, o no es un PNG", 15, K_ERR, 0); return; }
    int a = g_anim, tot = an_total(p, a), nf = (m->w / p->fw) * (m->h / p->fh); if (g_paso >= p->np[a]) g_paso = p->np[a] - 1;
    int k = g_apara && g_paso >= 0 ? g_paso : paso_de(p, a, (ahora() - g_t0) * 60 / 1000), d = k >= 0 ? p->p[a][k].d : p->np[0] ? p->p[0][0].d : 0, sx, sy; if (g_csolo && g_cver >= 0 && g_cver < nf) d = g_cver;
    cuadro_xy(p, m, d < nf ? d : 0, &sx, &sy); int z = (w - 60) / p->fw < (hh - 24) / p->fh ? (w - 60) / p->fw : (hh - 24) / p->fh; if (z < 1) z = 1;
    if (z > 10) z = 10;
    corta(x, yy, w, hh); int dx = x + (w - p->fw * z) / 2, dy = yy + (hh - p->fh * z) / 2; g_ravis.x = x; g_ravis.y = yy; g_ravis.w = w; g_ravis.h = hh; g_azoom = z; g_aox = dx; g_aoy = dy; pinta_im(m, sx, sy, p->fw, p->fh, dx, dy, p->fw * z, p->fh * z, 0); borde(dx, dy, p->fw * z, p->fh * z, 0, 0x00364257u);
    g_cdib = d < nf ? d : 0; g_ck = k; int sd = g_csolo ? g_cdib : -1, tmp[2][4], hg = 0, suyas = g_cdib < 256 && p->hcj[g_cdib];
    for (int i = 0; i < 2; i++) { const int *c = g_atraz && g_acaja == i ? g_ac : caja_de(p, i, g_cdib, tmp[i]); if (i && c[2] <= 0) continue; hg |= i; uint32_t col = i ? K_ERR : K_OK; int bx = dx + c[0] * z, by = dy + c[1] * z, bw = c[2] * z, bh = c[3] * z, suya = g_cdib < 256 && p->hcj[g_cdib] & (1 << i); fb_fill_rect_alpha(bx, by, bw, bh, (suya ? 0x38000000u : 0x20000000u) | col); borde(bx, by, bw, bh, 0, col); borde(bx + 1, by + 1, bw - 2, bh - 2, 0, col); if (suya) borde(bx + 2, by + 2, bw - 4, bh - 4, 0, col); rect(bx + bw - 5, by + bh - 5, 10, 10, col); }
    corta_no(); int xb = x + 10; rr(xb, yy + 8, 10, 10, 2, K_OK); tx(xb + 16, yy + 4, 18, g_csolo ? "Cuerpo: por donde le dan" : "Cuerpo: con lo que choca", 11, K_DIM, 0); xb += 190; rr(xb, yy + 8, 10, 10, 2, K_ERR); tx(xb + 16, yy + 4, 18, hg ? g_csolo ? "Golpe: donde pega en este dibujo" : p->modo == 23 ? "Golpe: por donde sale lo que lanza" : "Golpe: donde pega o por donde dispara" : "", 11, K_DIM, 0); if (!hg) (void)boton(xb - 2, yy + 3, 0, 22, 0, "+ Golpe", 0, A_ACAJA, 0, g_csolo ? "En este dibujo, pega: a\303\261ade la caja" : "A\303\261ade la caja de donde pega o por donde dispara"); else if (w > 560) (void)boton(x + w - 100, yy + 3, 90, 22, 0, "Sin golpe", 0, A_ACAJA, 1, g_csolo ? "En este dibujo no pega" : "Quita la caja roja");
    if (gol) pinta_gol_cuentas(p, x + 10, yy + hh - 44, w - 20);
    else { int by = yy + hh - 30, bw = boton(x + 8, by, 0, 24, 0, "Solo este dibujo", g_csolo, A_ACAJA, 2, g_csolo ? "Las cajas que muevas valen solo para el dibujo que se ve. Pulsa para mover las de todos" : "Para que un dibujo tenga sus cajas: un pu\303\261etazo pega solo con el brazo estirado"); (void)sd;
      if (suyas) bw += 6 + boton(x + 14 + bw, by, 0, 24, 0, "Como los dem\303\241s", 0, A_ACAJA, 3, "Este dibujo deja sus cajas y usa las del personaje");
      if (g_csolo) { char t[60] = "Dibujo "; num(t, sizeof t, g_cdib); if (w > 620) cat(t, ": elige otro abajo", sizeof t); tx(x + 20 + bw, by, 24, t, 12, K_ACC, 0); } }
    if (p->tam < 100 || p->crece || p->late < 100) {                     /* SOMA_1436_NEOGEO_ENCOGE: como se ve en el juego, al lado y a la misma escala que un punto de la consola */
        int t = (int)((ahora() - g_t0) * 60 / 1000), cic = p->crece + 90, ta = 255; if (p->crece && t % cic < p->crece) ta = 255 * (t % cic) / p->crece; else if (p->late < 100) { int lo = p->late * 255 / 100, q = t % p->late_n * 2; if (q > p->late_n) q = 2 * p->late_n - q; ta = lo + (255 - lo) * q / p->late_n; }
        int zz = p->fh <= 64 && p->fw <= 64 && hh > 190 ? 2 : 1, bw = p->fw * zz + 20, bh = p->fh * zz + 36; if (bw < 104) bw = 104;
        if (bh < hh - 40 && bw < w / 2) { int bx = x + w - bw - 8, by = yy + hh - bh - 8, ex, ey, ew, eh; pers_mide(p, ta, &ex, &ey, &ew, &eh); rr(bx, by, bw, bh, 8, 0x00101826u); borde(bx, by, bw, bh, 8, K_LINE); txcen(bx, by + 3, bw, 18, "En el juego", 11, K_DIM, 0); int px0 = bx + (bw - p->fw * zz) / 2, py0 = by + 24; rect(bx + 8, py0 + p->fh * zz, bw - 16, 1, K_LINE); pinta_im(m, sx, sy, p->fw, p->fh, px0 + ex * zz, py0 + ey * zz, ew * zz, eh * zz, 0); }
    }
    /* la linea de tiempo */
    int ly = yy + hh + 6; rr(x, ly, w, lh, 10, K_PANEL); (void)boton(x + 8, ly + 8, 34, 34, g_apara ? I_PLAY : I_PAUSA, 0, 0, A_APARA, 0, g_apara ? "Verla en marcha" : "Pararla"); if (gol) (void)boton(x + 8, ly + 48, 34, 34, I_FLECHA, 0, g_paso >= 0 && g_paso < p->np[8] ? 0 : -1, A_AUNA, 0, "Que lo que lanza salga en el dibujo elegido"); else (void)boton(x + 8, ly + 48, 34, 34, I_REPITE, 0, !p->una[a], A_AUNA, 0, p->una[a] ? "Se hace una vez. Pulsa para que se repita" : "Se repite. Pulsa para que se haga una sola vez");
    int lx = x + 50, lw = w - 58 - 96; g_rlin.x = lx; g_rlin.y = ly + 6; g_rlin.w = lw; g_rlin.h = lh - 12; int esc = tot ? lw * 100 / tot : 300, fijo = g_atraz == 1 || g_atraz == 2;   /* al arrastrar no cambia la escala */ if (esc > 500) esc = 500;
    int min = 0; for (int i = 0; i < p->np[a]; i++) if (p->p[a][i].t * esc < 3400) { int q = 3400 / p->p[a][i].t; if (q > min) min = q; } if (min > esc) esc = min < 900 ? min : 900;
    if (fijo) esc = (int)g_atam;
    g_atam = (uint32_t)esc; int an = tot * esc / 100, max = an - lw + 10; if (g_ldesp > max) g_ldesp = max;
    if (g_ldesp < 0) g_ldesp = 0;
    corta(lx, ly, lw, lh); int px = lx - g_ldesp; for (int i = 0; i < p->np[a]; i++) { int pw = p->p[a][i].t * esc / 100, on = g_apara ? i == g_paso : i == k; rr(px + 1, ly + 8, pw - 2, lh - 30, 6, on ? K_CAJA2 : K_CAJA); if (i == g_paso) borde(px + 1, ly + 8, pw - 2, lh - 30, 6, K_ACC); cuadro_xy(p, m, p->p[a][i].d < nf ? p->p[a][i].d : 0, &sx, &sy); int q = pw - 6 < 54 ? pw - 6 : 54; pinta_caja(m, sx, sy, p->fw, p->fh, px + (pw - q) / 2, ly + 11, q, lh - 38); char t[12]; t[0] = 0; num(t, sizeof t, p->p[a][i].t); if (p->p[a][i].s && !gol) ico(px + pw - 19, ly + 9, 15, I_SON, K_ACC);
        txcen(px, ly + lh - 21, pw, 16, t, 11, on ? K_ACC : K_DIM, 0); if (gol) { int da = p->hcj[p->p[a][i].d] & 2 && p->cj[p->p[a][i].d][6], lz = i == gol_num("sale", 1) && gol_lanza(); if (da || lz) rr(px + 3, ly + lh - 26, pw - 6, 4, 2, lz ? K_AZUL : K_ERR); } zona(px + 1, ly + 6, pw - 2, lh - 10, A_APASO, i); zona(px + pw - 6, ly + 6, 10, lh - 10, A_ATIEMPO, i); if (bajo(A_ATIEMPO, i)) { rr(px + pw - 3, ly + 10, 5, lh - 34, 2, K_ACC); g_ayuda = "Arrastra: lo que dura, en cuadros (60 son un segundo)"; } else if (bajo(A_APASO, i)) g_ayuda = "Arrastra para cambiarlo de sitio; Supr lo quita"; px += pw; }
    if (!p->np[a]) tx(lx + 10, ly, lh, "Pulsa abajo en los dibujos, en el orden en que quieras que salgan", 13, K_DIM, 0);
    else if (!g_apara && tot) { int q = (int)(((ahora() - g_t0) * 60 / 1000) % (uint64_t)(tot + (p->una[a] ? 30 : 0))); if (q <= tot) rect(lx - g_ldesp + q * esc / 100, ly + 6, 2, lh - 26, K_ACC); }
    corta_no(); int bx = x + w - 96; char t[24]; t[0] = 0; pon_cent(t, sizeof t, tot * 100 / 60); cat(t, " s", sizeof t); txc(bx, ly + 6, 88, 18, t, 12, K_DIM, 0); (void)boton(bx, ly + 26, gol ? 40 : 27, 28, I_BORRA, 0, g_paso >= 0 && p->np[a] ? 0 : -1, A_AQUITA, 0, "Quitar el paso elegido (Supr)"); (void)boton(gol ? bx + 46 : bx + 30, ly + 26, gol ? 40 : 27, 28, I_LAPIZ, 0, 0, A_ADIB, d, "Dibujar este cuadro"); if (!gol) { int hy = g_paso >= 0 && g_paso < p->np[a], so = hy ? p->p[a][g_paso].s : 0; (void)boton(bx + 60, ly + 26, 27, 28, I_SON, 0, p->modo == 23 || !hy ? -1 : so > 0, A_ASON, 0, p->modo == 23 ? "En la lucha, los sonidos van en los golpes" : hy ? so ? p->sn[so - 1] : "Que suene algo al salir este dibujo: una pisada, un golpe" : "Elige antes un paso, para ponerle un sonido"); }   /* SOMA_1442_NEOGEO_PISADAS */
    (void)boton(bx, ly + 58, 40, 26, 0, "-", g_paso >= 0 ? 0 : -1, A_AMAS, -1, "Que dure un cuadro menos"); (void)boton(bx + 46, ly + 58, 40, 26, 0, "+", g_paso >= 0 ? 0 : -1, A_AMAS, 1, "Que dure un cuadro m\303\241s");
    if (th) { int ty = ly + lh + 6, s = 56; rr(x, ty, w, th, 10, K_PANEL); g_rtira.x = x + 8; g_rtira.y = ty + 4; g_rtira.w = w - 16; g_rtira.h = th - 8; int mx2 = nf * (s + 6) - g_rtira.w; if (g_tdesp > mx2) g_tdesp = mx2;
        if (g_tdesp < 0) g_tdesp = 0;
        corta(g_rtira.x, g_rtira.y, g_rtira.w, g_rtira.h); for (int i = 0; i < nf; i++) { int q = x + 8 + i * (s + 6) - g_tdesp; if (q > x + w || q < x - s) continue; damero(q, ty + 8, s, s, 8); if (bajo(A_ADIBUJO, i)) { rr(q, ty + 8, s, s, 3, K_CAJA2); g_ayuda = gol ? "A\303\261adirlo al golpe, detr\303\241s del paso elegido" : g_csolo ? "Ver este dibujo, para mover sus cajas" : "A\303\261adirlo a la animaci\303\263n, detr\303\241s del paso elegido"; } if (g_csolo && i == g_cdib) borde(q - 1, ty + 7, s + 2, s + 2, 3, K_ACC); if (i < 256 && p->hcj[i]) rect(q + s - 8, ty + 10, 6, 6, p->hcj[i] & 2 ? K_ERR : K_OK); cuadro_xy(p, m, i, &sx, &sy); pinta_caja(m, sx, sy, p->fw, p->fh, q + 2, ty + 10, s - 4, s - 4); char n[8]; n[0] = 0; num(n, sizeof n, i); txcen(q, ty + 64, s, 16, n, 11, K_DIM, 0); zona(q, ty + 6, s, th - 10, A_ADIBUJO, i); } corta_no(); }
    else g_rtira.w = 0;
}
static int ani_accion(int a, int v, int mx, int my)
{
    if (g_sel.tipo != N_PERS) return 0;
    struct persj *p = pers_lee(g_sel.n); if (!p) return 0; struct persj c = *p; int n = g_anim; char r[96]; cpy(r, g_sel.ruta, sizeof r); (void)my;
    switch (a) {
    case A_APARA: g_apara = !g_apara; if (g_apara) { int k = paso_de(p, n, (ahora() - g_t0) * 60 / 1000); g_paso = k; } else g_t0 = ahora(); return 1;
    case A_AUNA: if (n == 8) { char q[8]; q[0] = 0; num(q, sizeof q, g_paso); if (g_paso >= 0) dt_pon(r, gk("sale"), q); return 1; } c.una[n] = !c.una[n]; if (n == 6) { avisa("La de morir se hace siempre una vez."); return 1; } anim_escribe(r, &c, n); return 1;
    case A_APASO: g_cver = -1; g_paso = v; g_atraz = 2; g_amx = mx; g_av0 = v; g_arrastra = -3; return 1;
    case A_ATIEMPO: g_paso = v; g_atraz = 1; g_amx = mx; g_av0 = v < c.np[n] ? c.p[n][v].t : 8; g_arrastra = -3; return 1;
    case A_AQUITA: if (g_paso >= 0 && g_paso < c.np[n]) { if (n == 8 && c.np[8] == 1) { avisa_("Un golpe tiene que tener un dibujo por lo menos.", "", 1); return 1; } for (int i = g_paso; i + 1 < c.np[n]; i++) c.p[n][i] = c.p[n][i + 1]; c.np[n]--; if (!c.np[n] && n == 0) { avisa_("Quieto tiene que tener un dibujo por lo menos.", "", 1); return 1; } anim_escribe(r, &c, n); if (g_paso >= c.np[n]) g_paso = c.np[n] - 1; } return 1;
    case A_AMAS: if (g_paso >= 0 && g_paso < c.np[n]) { int t = c.p[n][g_paso].t + v; if (t < 1) t = 1; if (t > 255) t = 255; c.p[n][g_paso].t = (uint8_t)t; anim_escribe(r, &c, n); } return 1;
    case A_ADIBUJO: { if (n == 8 && !g_ngo) return 1; if (n == 8 && c.np[8] >= 24) { avisa_("Caben 24 dibujos en un golpe.", "", 1); return 1; } if (g_csolo && n != 8) { g_cver = v; return 1; }             /* SOMA_1428_NEOGEO_LUCHA: con "Solo este dibujo", se ve ese, para mover sus cajas */
        if (c.np[n] >= 48) { avisa_("Caben 48 pasos en una animaci\303\263n.", "", 1); return 1; } int k = g_paso >= 0 && g_paso < c.np[n] ? g_paso + 1 : c.np[n]; for (int i = c.np[n]; i > k; i--) c.p[n][i] = c.p[n][i - 1]; c.p[n][k].d = (uint8_t)v; c.p[n][k].s = 0; c.p[n][k].t = k ? c.p[n][k - 1].t : 8; c.np[n]++; anim_escribe(r, &c, n); g_paso = k; return 1; }
    case A_ASON: { int z = z_de(a, v); if (z < 0) return 1; g_apara = 1; pop_abre(g_z[z].x - 160, g_z[z].y + 32, 190, A_ASON, 0, 0); pop_mas("nada"); for (int i = 0; i < g_lef.k; i++) pop_mas(g_lef.n[i]); return 1; }
    case A_ADIB: g_cuadro = v; elige_pest(PE_DIB, 0); return 1;
    case A_ACAJA: { char ck[24]; int sd = g_csolo ? g_cdib : -1;
        if (v == 2) { g_csolo = !g_csolo; g_cver = -1; if (g_csolo && !g_apara) { g_apara = 1; g_paso = g_ck; } return 1; }
        if (v == 3) { g_junta = 1; caja_clave(ck, sizeof ck, 0, g_cdib); dt_pon(r, ck, 0); g_junta = 0; caja_clave(ck, sizeof ck, 1, g_cdib); dt_pon(r, ck, 0); return 1; }
        caja_clave(ck, sizeof ck, 1, sd);
        if (v) dt_pon(r, ck, sd >= 0 ? "no" : 0); else { int q[4] = { p->fw - 16 > 0 ? p->fw - 16 : 0, p->fh / 3, 16, 12 }; if (p->modo == 23 && sd >= 0) { q[0] = p->c[0] + p->c[2]; if (q[0] > p->fw - 28) q[0] = p->fw - 28; if (q[0] < 0) q[0] = 0; q[2] = 28; q[3] = 16; } else if (p->g[2] > 0) for (int i = 0; i < 4; i++) q[i] = p->g[i] < 0 ? 0 : p->g[i]; caja_escribe(r, ck, q); } return 1; }
    default: return 0;
    }
}
static int ani_pop(int a, const char *t)                                 /* el efecto elegido para el paso */
{
    if (a != A_ASON) return 0;
    struct persj *p = g_sel.tipo == N_PERS ? pers_lee(g_sel.n) : 0; if (!p || g_paso < 0 || g_paso >= p->np[g_anim]) return 1; static struct persj c; c = *p; int s = igual(t, "nada") ? 0 : sn_de(&c, t); if (!s && !igual(t, "nada")) { avisa_("Caben 16 sonidos distintos en un personaje.", "", 1); return 1; }
    c.p[g_anim][g_paso].s = (uint8_t)s; char r[96]; cpy(r, g_sel.ruta, sizeof r); anim_escribe(r, &c, g_anim); return 1;
}
static int ani_clic(int mx, int my)                                       /* las cajas */
{
    struct persj *p = pers_lee(g_sel.n); if (!p || !en(&g_ravis, mx, my) || !g_azoom) return 0;
    int z = g_azoom, tmp[4]; for (int i = 1; i >= 0; i--) { const int *c = caja_de(p, i, g_cdib, tmp); if (i && c[2] <= 0) continue; int bx = g_aox + c[0] * z, by = g_aoy + c[1] * z, bw = c[2] * z, bh = c[3] * z; int esq = mx > bx + bw - 10 && my > by + bh - 10 && mx < bx + bw + 10 && my < by + bh + 10; if (!esq && !(mx >= bx && my >= by && mx < bx + bw && my < by + bh)) continue; g_acaja = i; g_atraz = esq ? 4 : 3; g_amx = mx; g_amy = my; for (int k = 0; k < 4; k++) g_ac[k] = g_ac0[k] = c[k]; if (g_csolo && !g_apara) { g_apara = 1; g_paso = g_ck; } g_arrastra = -3; return 1; }
    return 1;
}
static void ani_raton(int mx, int my, int held)
{
    struct persj *p = g_sel.tipo == N_PERS ? pers_lee(g_sel.n) : 0; if (!p || !g_atraz) return;
    char r[96]; cpy(r, g_sel.ruta, sizeof r); struct persj c = *p; int n = g_anim;
    if (!held) { int t = g_atraz; g_atraz = 0; if (g_arrastra == -3) g_arrastra = -1; if (t >= 3) { char ck[24]; int suya = g_cdib < 256 && p->hcj[g_cdib] & (1 << g_acaja); caja_clave(ck, sizeof ck, g_acaja, g_csolo || suya ? g_cdib : -1); caja_escribe(r, ck, g_ac); } g_ver++; return; }
    g_ver++;
    if (g_atraz == 1 && g_paso >= 0 && g_paso < c.np[n]) { int t = g_av0 + (mx - g_amx) * 100 / (int)(g_atam ? g_atam : 100); if (t < 1) t = 1; if (t > 255) t = 255; if (t != c.p[n][g_paso].t) { c.p[n][g_paso].t = (uint8_t)t; g_junta = 1; anim_escribe(r, &c, n); g_junta = 0; } }
    else if (g_atraz == 2 && g_paso >= 0 && g_paso < c.np[n] && (mx - g_amx > 12 || g_amx - mx > 12)) { int x = g_rlin.x - g_ldesp, k = 0; while (k + 1 < c.np[n] && mx > x + c.p[n][k].t * (int)g_atam / 100) x += c.p[n][k++].t * (int)g_atam / 100; if (k != g_paso) { struct paso q = c.p[n][g_paso]; if (k > g_paso) for (int i = g_paso; i < k; i++) c.p[n][i] = c.p[n][i + 1]; else for (int i = g_paso; i > k; i--) c.p[n][i] = c.p[n][i - 1]; c.p[n][k] = q; g_paso = k; g_amx = mx; g_junta = 1; anim_escribe(r, &c, n); g_junta = 0; } }
    else if (g_atraz >= 3) { const int *o = g_ac0; int dx = (mx - g_amx) / g_azoom, dy = (my - g_amy) / g_azoom; if (g_atraz == 3) { g_ac[0] = o[0] + dx; g_ac[1] = o[1] + dy; } else { g_ac[2] = o[2] + dx < 1 ? 1 : o[2] + dx; g_ac[3] = o[3] + dy < 1 ? 1 : o[3] + dy; } for (int i = 0; i < 4; i++) { if (g_ac[i] > 127) g_ac[i] = 127; if (g_ac[i] < -64) g_ac[i] = -64; } }
}
static int ani_tecla(int c)
{
    struct persj *p = g_sel.tipo == N_PERS ? pers_lee(g_sel.n) : 0; if (!p || g_foco_z >= 0) return 0; int n = p->np[g_anim];
    if (c == ' ') { (void)ani_accion(A_APARA, 0, 0, 0); return 1; }
    if ((c == 2 || c == 6) && n) { g_apara = 1; g_paso = g_paso < 0 ? 0 : (g_paso + (c == 6 ? 1 : n - 1)) % n; return 1; }
    if (c == 4 || c == 8 || c == 127) { (void)ani_accion(A_AQUITA, 0, 0, 0); return 1; }
    if (c == '+' || c == '-') { (void)ani_accion(A_AMAS, c == '+' ? 1 : -1, 0, 0); return 1; }
    return 0;
}
