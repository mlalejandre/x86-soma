/* SOMA_1426_NEOGEO_PASOS: la memoria de video por dentro (incluido en neo_est_dep.inc): los sprites que hay puestos, uno a uno; las 256 paletas; la capa
 * fija; y las casillas del cartucho con la paleta que se elija. Se pinta aqui, con lo que dice la consola (nj_video) y los graficos de salida/juego.neo */
static uint16_t *g_vv, *g_vp; static uint32_t g_vreg[3]; static int g_vhay, g_vque, g_vsel = -1, g_vpal, g_vdesp, g_vz = 1, g_vcol = 1;
static uint8_t *g_vneo; static uint32_t g_vneo_leido, g_vs, g_vsn, g_vc, g_vcn; static uint32_t *g_vimg; static struct rc g_rvimg;
static int16_t g_vsx[382], g_vsy[382], g_vsw[382], g_vsh[382], g_vsc[382], g_vsg[382]; static int g_vfilas[382], g_vnf;
static uint32_t vid_rgb(uint16_t c)                                       /* como ng_color, en ng.c */
{
    uint32_t r = ((c >> 7) & 0x1Eu) | ((c >> 14) & 1u), g = ((c >> 3) & 0x1Eu) | ((c >> 13) & 1u), b = (((uint32_t)c << 1) & 0x1Eu) | ((c >> 12) & 1u);
    r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; if (c & 0x8000) { r -= r >> 4; g -= g >> 4; b -= b >> 4; }
    return r << 16 | g << 8 | b;
}
/* Las casillas, leidas aqui (en x86_64 el Deconstructor, que tambien sabe, corre fuera del nucleo). Sprites: 16x16, 128 bytes, 4 por fila de 8 puntos
 * (planos 0, 2, 1, 3; el bit 0 a la izquierda; la mitad derecha primero). Capa fija: 8x8, 32 bytes, dos puntos por byte en columnas */
static void vid_spr(const uint8_t *b, uint8_t *ix) { for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { const uint8_t *s = b + (x < 8 ? 0x40 : 0) + y * 4; int k = x & 7; ix[y * 16 + x] = (uint8_t)((s[0] >> k & 1) | (s[2] >> k & 1) << 1 | (s[1] >> k & 1) << 2 | (s[3] >> k & 1) << 3); } }
static void vid_fix(const uint8_t *b, uint8_t *ix) { static const uint8_t COL[4] = { 0x10, 0x18, 0x00, 0x08 }; for (int y = 0; y < 8; y++) for (int k = 0; k < 4; k++) { uint8_t d = b[COL[k] + y]; ix[y * 8 + k * 2] = d & 15; ix[y * 8 + k * 2 + 1] = d >> 4; } }
static void vid_cartucho(void)                                            /* donde estan, en el cartucho montado, la capa fija y los sprites */
{
    if (g_vneo_leido == g_vneo_ver) return;
    g_vneo_leido = g_vneo_ver; if (g_vneo) kfree(g_vneo); g_vneo = 0; g_vsn = g_vcn = 0; uint32_t n = 0; uint8_t *b = (uint8_t *)lee_salida("salida/juego.neo", &n); if (!b) return;
    if (n < 4096 || b[0] != 'N' || b[1] != 'E' || b[2] != 'O' || b[3] != 1) { kfree(b); return; }
    uint32_t q[6]; for (int i = 0; i < 6; i++) q[i] = (uint32_t)b[4 + i * 4] | (uint32_t)b[5 + i * 4] << 8 | (uint32_t)b[6 + i * 4] << 16 | (uint32_t)b[7 + i * 4] << 24;
    uint64_t o = 4096ull + q[0]; if (o + q[1] <= n) { g_vs = (uint32_t)o; g_vsn = q[1]; } o += (uint64_t)q[1] + q[2] + q[3] + q[4]; if (o + q[5] <= n) { g_vc = (uint32_t)o; g_vcn = q[5]; } g_vneo = b;
}
static int vid_trae(void)
{
    if (!g_vv) { g_vv = (uint16_t *)kmalloc(0x8800 * 2); g_vp = (uint16_t *)kmalloc(8192); g_vimg = (uint32_t *)kmalloc(320 * 256 * 4); if (!g_vv || !g_vp || !g_vimg) { if (g_vv) kfree(g_vv); if (g_vp) kfree(g_vp); if (g_vimg) kfree(g_vimg); g_vv = 0; g_vp = 0; g_vimg = 0; return 0; } }
    if (nj_video(g_vv, g_vp, g_vreg)) g_vhay = 1;
    vid_cartucho(); return g_vhay;
}
/* cada sprite: donde cae, lo que mide y de cual cuelga (los unidos al anterior van con el) */
static void vid_sprites(void)
{
    g_vnf = 0; int cab = 0, y = 0, tam = 0, vs = 255, x = 0;
    for (int s = 1; s <= 381; s++) {
        uint16_t b2 = g_vv[0x8000 + s], b3 = g_vv[0x8200 + s], b4 = g_vv[0x8400 + s]; int hw = (b2 >> 8 & 15) + 1;
        if (b3 & 0x40 && cab) x += g_vsw[s - 1]; else { cab = s; y = (496 - (b3 >> 7)) & 0x1FF; if (y > 0x110) y -= 0x200; tam = b3 & 0x3F; if (tam > 32) tam = 32; vs = b2 & 0xFF; x = b4 >> 7; if (x >= 0x1E0) x -= 0x200; }
        g_vsx[s] = (int16_t)x; g_vsy[s] = (int16_t)y; g_vsw[s] = (int16_t)hw; g_vsh[s] = (int16_t)(tam * 16); (void)vs;   /* SOMA_1436_NEOGEO_ENCOGE: el hueco no encoge: dentro, el dibujo */ g_vsc[s] = (int16_t)cab;
        /* SOMA_1434: las que hacen una figura: las unidas y, si el juego no las une, las seguidas que estan a la misma altura y miden y tocan a la anterior */
        g_vsg[s] = (int16_t)(cab != s ? g_vsg[cab] : s > 1 && tam && tam == (g_vv[0x8200 + g_vsc[s - 1]] & 0x3F) && g_vsy[s - 1] == y && g_vsh[s - 1] == g_vsh[s] && x == g_vsx[s - 1] + g_vsw[s - 1] ? g_vsg[s - 1] : s);
        if (tam) g_vfilas[g_vnf++] = s;
    }
}
static void vid_pinta_sprite(int s, int solo)
{
    if (!g_vcn || g_vsh[s] <= 0) return;
    int cab = g_vsc[s], vs = g_vv[0x8000 + cab] & 0xFF, hw = g_vsw[s], ut = -1, fh = 0, fv = 0; const uint16_t *pal = g_vp; static uint8_t ix[256]; uint32_t nt = g_vcn / 128; (void)solo;
    for (int r = 0; r < g_vsh[s]; r++) {
        int yy = g_vsy[s] + r; if (yy < 0 || yy >= 224) continue;
        int q = r & 255, inv = r > 255; if (inv) q = 255 - q;
        int sr = q > vs ? 255 : q * 256 / (vs + 1); if (inv) sr = 511 - sr;
        int t = sr >> 4, lin = sr & 15;
        if (t != ut) { ut = t; uint16_t w0 = g_vv[s * 64 + t * 2], w1 = g_vv[s * 64 + t * 2 + 1]; uint32_t te = ((uint32_t)w0 | (uint32_t)(w1 & 0xF0) << 12) % (nt ? nt : 1); vid_spr(g_vneo + g_vc + te * 128, ix); pal = g_vp + (w1 >> 8) * 16; fh = w1 & 1; fv = w1 & 2; }
        const uint8_t *f = ix + (fv ? 15 - lin : lin) * 16;
        for (int c = 0; c < hw; c++) { int xx = g_vsx[s] + c; if (xx < 0 || xx >= 320) continue; int sc = c * 16 / hw; uint8_t i = f[fh ? 15 - sc : sc]; if (i) g_vimg[yy * 320 + xx] = vid_rgb(pal[i]); }
    }
}
static void vid_chips(int x, int y)
{
    static const char *const Q[] = { "Sprites", "Paletas", "Capa fija", "Casillas" };
    for (int i = 0; i < 4; i++) { int bw = tw(Q[i], 12, 0) + 22; rr(x, y - 2, bw, 24, 12, g_vque == i ? K_CAJA2 : K_CAJA); if (g_vque == i) borde(x, y - 2, bw, 24, 12, K_ACC); txcen(x, y - 2, bw, 24, Q[i], 12, K_TXT, g_vque == i ? WF_BOLD : 0); zona(x, y - 2, bw, 24, A_VIDQ, i); x += bw + 4; }
}
static void pinta_video(int x, int y, int w, int h)
{
    vid_chips(x, y); int yy = y + 32; h -= 32; g_rvimg.w = 0;
    if (!g_j.jugando) { (void)parrafo(x, yy, w, 20, "Pulsa Jugar. Aqu\303\255 se ve lo que la consola tiene puesto en la pantalla, pieza a pieza.", 13, K_DIM, 3); return; }
    if (!vid_trae()) { tx(x, yy, 20, "Mirando\342\200\246", 13, K_DIM, 0); return; }
    char t[160];
    if (g_vque == 0) {                                                   /* los sprites: la pantalla solo con ellos, y la lista */
        vid_sprites(); int z = w >= 980 ? 2 : 1, iw = 320 * z, ih = 224 * z; g_vz = z; for (int i = 0; i < 320 * 224; i++) g_vimg[i] = 0x00101826u;
        if (g_vsel > 381) g_vsel = -1;
        for (int s = 1; s <= 381; s++) if (g_vsel < 0 || g_vsg[s] != g_vsg[g_vsel]) vid_pinta_sprite(s, 0);      /* los ultimos quedan encima, como en la consola */
        if (g_vsel >= 1) { for (int i = 0; i < 320 * 224; i++) { uint32_t c = g_vimg[i]; g_vimg[i] = (c >> 1 & 0x7F7F7Fu) + 0x00080C13u; } for (int s = 1; s <= 381; s++) if (g_vsg[s] == g_vsg[g_vsel]) vid_pinta_sprite(s, 1); }
        fb_blit_scale(x, yy, iw, ih, g_vimg, 320, 224, 320); borde(x - 1, yy - 1, iw + 2, ih + 2, 0, K_LINE); g_rvimg.x = x; g_rvimg.y = yy; g_rvimg.w = iw; g_rvimg.h = ih; zona(x, yy, iw, ih, A_VIDI, 0);
        if (g_vsel >= 1) { corta(x, yy, iw, ih); int c = g_vsg[g_vsel], x0 = g_vsx[c], x1 = x0; for (int s = c; s <= 381 && g_vsg[s] == c; s++) x1 = g_vsx[s] + g_vsw[s]; borde(x + x0 * z - 1, yy + g_vsy[c] * z - 1, (x1 - x0) * z + 2, g_vsh[c] * z + 2, 0, K_ACC); corta_no(); }
        t[0] = 0; num(t, sizeof t, g_vnf); cat(t, " tiras puestas de 381. Pulsa en una para verla sola.", sizeof t); txc(x, yy + ih + 6, iw, 18, t, 12, K_DIM, 0);
        if (g_desm && g_vsel >= 1) (void)boton(x, yy + ih + 30, 0, 32, I_LAPIZ, "Dibujar en esta figura", 2, A_VIDE, 0, "Sus casillas juntas y con sus colores, en el editor de dibujos");   /* SOMA_1434 */
        int lx = x + iw + 16, lw = w - iw - 16, fh = 20; if (lw < 200) return;
        static const char *const C[] = { "N\302\272", "X", "Y", "Alto", "Casilla", "Paleta", "Va con" }; static const int CX[] = { 0, 12, 24, 36, 50, 68, 84 };
        for (int i = 0; i < 7; i++) tx(lx + 6 + lw * CX[i] / 100, yy, fh, C[i], 11, K_DIM, 0);
        int ly = yy + fh + 2, al = y + 32 + h - ly; if (g_vdesp > g_vnf * fh - al) g_vdesp = g_vnf * fh - al;
        if (g_vdesp < 0) g_vdesp = 0;
        corta(lx, ly, lw, al); for (int k = 0; k < g_vnf; k++) { int f = ly + k * fh - g_vdesp; if (f < ly - fh || f > ly + al) continue; int s = g_vfilas[k], c = g_vsc[s], on = g_vsel >= 1 && g_vsg[g_vsel] == g_vsg[s], b = bajo(A_VIDS, s);
            if (on) rr(lx, f, lw, fh, 4, K_CAJA2); else if (b) rr(lx, f, lw, fh, 4, K_CAJA); else if (!(k & 1)) rect(lx, f, lw, fh, 0x000F1522u);
            uint16_t w0 = g_vv[s * 64], w1 = g_vv[s * 64 + 1]; int v[7] = { s, g_vsx[s], g_vsy[s], g_vv[0x8200 + c] & 0x3F, 0, w1 >> 8, c == s ? 0 : c };
            for (int i = 0; i < 7; i++) { t[0] = 0; if (i == 4) { cat(t, "$", sizeof t); hex(t, sizeof t, (uint32_t)w0 | (uint32_t)(w1 & 0xF0) << 12, 5); } else if (i == 6 && !v[6]) continue; else num(t, sizeof t, v[i]); tx(lx + 6 + lw * CX[i] / 100, f, fh, t, 12, i == 0 ? K_TXT : 0x00B4BED0u, WF_FAM_MONO); }
            zona(lx, f, lw, fh, A_VIDS, s); }
        corta_no(); return;
    }
    if (g_vque == 1) {                                                   /* las 256 paletas */
        int cw = (w - 40 - 7 * 10) / 128; if (cw < 2) cw = 2; if (cw > 6) cw = 6; int rh = (h - 70) / 32; if (rh < 6) rh = 6; if (rh > 15) rh = 15;
        for (int p = 0; p < 256; p++) { int px = x + 34 + (p & 7) * (cw * 16 + 10), py = yy + (p >> 3) * rh; if (!(p & 7)) { t[0] = 0; num(t, sizeof t, p); tx(x, py - 2, rh + 2, t, 10, K_DIM, 0); }
            for (int k = 0; k < 16; k++) rect(px + k * cw, py + 1, cw, rh - 2, vid_rgb(g_vp[p * 16 + k]));
            if (p == g_vpal) borde(px - 2, py - 1, cw * 16 + 4, rh + 2, 2, K_ACC);
            zona(px, py, cw * 16, rh, A_VIDP, p);
            if (bajo(A_VIDP, p)) { static char ay[40]; ay[0] = 0; cat(ay, "Paleta ", sizeof ay); num(ay, sizeof ay, p); g_ayuda = ay; } }
        int by = yy + 32 * rh + 8; t[0] = 0; cat(t, "Paleta ", sizeof t); num(t, sizeof t, g_vpal); tx(x, by, 22, t, 13, K_TXT, WF_BOLD); int sx = x + 90, sw = (w - 100) / 16; if (sw > 46) sw = 46;
        for (int k = 0; k < 16; k++) { uint16_t c = g_vp[g_vpal * 16 + k]; rr(sx + k * sw, by, sw - 4, 22, 4, vid_rgb(c)); if (sw >= 40) { t[0] = 0; hex(t, sizeof t, c, 4); txcen(sx + k * sw, by + 24, sw - 4, 14, t, 10, K_DIM, WF_FAM_MONO); } }
        return;
    }
    if (g_vque == 2) {                                                   /* la capa fija: 40 x 32 letras de 8x8 */
        const uint8_t *fx = 0; uint32_t fn = 256; if (g_vreg[1] && g_vsn) { fx = g_vneo + g_vs; fn = g_vsn / 32; }   /* sin capa fija en el cartucho, las letras de la consola: la letra de 8x8 de SOMA */
        for (int i = 0; i < 320 * 256; i++) g_vimg[i] = ((i % 320 >> 3) + (i / 320 >> 3)) & 1 ? 0x00101826u : 0x00141C2Bu;
        int puestas = 0; static uint8_t ix[64]; for (int c = 0; c < 40; c++) for (int r = 0; r < 32; r++) { uint16_t v = g_vv[0x7000 + c * 32 + r]; uint32_t te = v & 0xFFFu; if (te >= fn) continue; if (fx) vid_fix(fx + te * 32, ix); else for (int k = 0; k < 64; k++) ix[k] = PC_LETRA8[te][k >> 3] >> (7 - (k & 7)) & 1; const uint16_t *pal = g_vp + (v >> 12) * 16; int hay = 0; for (int k = 0; k < 64; k++) if (ix[k]) { g_vimg[(r * 8 + (k >> 3)) * 320 + c * 8 + (k & 7)] = vid_rgb(pal[ix[k]]); hay = 1; } puestas += hay; }
        int z = w >= 980 && h >= 540 ? 2 : 1; fb_blit_scale(x, yy, 320 * z, 256 * z, g_vimg, 320, 256, 320); borde(x - 1, yy - 1, 320 * z + 2, 256 * z + 2, 0, K_LINE); borde(x - 1, yy + 16 * z - 1, 320 * z + 2, 224 * z + 2, 0, 0x003A475Fu);
        t[0] = 0; num(t, sizeof t, puestas); cat(t, g_vreg[1] && g_vsn ? " letras puestas, de las del cartucho." : " letras puestas, de las de la consola.", sizeof t); (void)parrafo(x + 320 * z + 16, yy, w - 320 * z - 16, 18, t, 12, K_DIM, 3); (void)parrafo(x + 320 * z + 16, yy + 44, w - 320 * z - 16, 18, "El marco de dentro es lo que se ve en la tele: las dos filas de arriba y las dos de abajo quedan fuera.", 12, K_DIM, 4);
        return;
    }
    /* las casillas del cartucho, con la paleta elegida */
    uint32_t nt = g_vcn / 128; if (!nt) { tx(x, yy, 20, "El cartucho no tiene gr\303\241ficos de sprites.", 13, K_DIM, 0); return; }
    int lado = 34, cols = w / lado; if (cols < 1) cols = 1; if (cols > 20) cols = 20; g_vcol = cols; int filas = (int)((nt + (uint32_t)cols - 1) / (uint32_t)cols), al = h - 26;
    if (g_vdesp > filas * lado - al) g_vdesp = filas * lado - al;
    if (g_vdesp < 0) g_vdesp = 0;
    t[0] = 0; num(t, sizeof t, nt); cat(t, " casillas de 16x16, pintadas con la paleta ", sizeof t); num(t, sizeof t, g_vpal); cat(t, " (se elige en Paletas).", sizeof t); txc(x, yy, w, 20, t, 12, K_DIM, 0); yy += 24;
    corta(x, yy, w, al); static uint8_t ix[256]; static uint32_t px[256]; const uint16_t *pal = g_vp + g_vpal * 16; g_rvimg.x = x; g_rvimg.y = yy; g_rvimg.w = cols * lado; g_rvimg.h = al; zona(x, yy, cols * lado, al, A_VIDI, 1);
    for (int f = g_vdesp / lado; f < filas && yy + f * lado - g_vdesp < yy + al; f++) for (int c = 0; c < cols; c++) { uint32_t te = (uint32_t)(f * cols + c); if (te >= nt) break; vid_spr(g_vneo + g_vc + te * 128, ix); for (int k = 0; k < 256; k++) px[k] = ix[k] ? vid_rgb(pal[ix[k]]) : (((k & 15) >> 3) + (k >> 7)) & 1 ? 0x00101826u : 0x00182133u; fb_blit_scale(x + c * lado, yy + f * lado - g_vdesp, 32, 32, px, 16, 16, 16); }
    if (bajo(A_VIDI, 1)) { int c = (g_mx - x) / lado, f = (g_my - yy + g_vdesp) / lado; uint32_t te = (uint32_t)(f * cols + c); if (c >= 0 && c < cols && te < nt) { static char ay[48]; ay[0] = 0; cat(ay, "Casilla ", sizeof ay); num(ay, sizeof ay, te); cat(ay, " ($", sizeof ay); hex(ay, sizeof ay, te, 5); cat(ay, ")", sizeof ay); g_ayuda = ay; borde(x + c * lado - 1, yy + f * lado - g_vdesp - 1, 34, 34, 0, K_ACC); } }
    corta_no();
}
/* SOMA_1434_NEOGEO_DESMONTADO: la figura elegida (con las tiras que cuelgan de ella), o una casilla suelta, al editor de dibujos */
static void vid_figura(void)
{
    if (!vid_trae() || g_vsel < 1) return;
    vid_sprites(); int c = g_vsg[g_vsel], n = 0, al = g_vv[0x8200 + c] & 0x3F; { int v = (g_vv[0x8000 + c] & 0xFF) + 1; if (al <= 16) { al = (al * 256 + v - 1) / v; if (al > 16) al = 16; } }   /* SOMA_1436: encogido se ven mas casillas en el mismo hueco */
    if (al > 32) al = 32;
    for (int s = c; s <= 381 && g_vsg[s] == c && n < 32; s++) n++;
    memset(g_fc, 0, sizeof g_fc); g_fcw = n; g_fch = al; memcpy(g_fpal, g_vp, sizeof g_fpal);
    for (int k = 0; k < n; k++) for (int t = 0; t < al; t++) { uint16_t w0 = g_vv[(c + k) * 64 + t * 2], w1 = g_vv[(c + k) * 64 + t * 2 + 1]; uint32_t te = (uint32_t)w0 | (uint32_t)(w1 & 0xF0) << 12; struct figc *q = &g_fc[t * n + k]; if (te >= g_vcn / 128) continue; q->te = te; q->pal = (uint8_t)(w1 >> 8); q->dh = w1 & 1; q->dv = w1 >> 1 & 1; q->hay = 1; }
    fig_abre();
}
static void vid_casilla(uint32_t te) { if (te >= g_vcn / 128) return; memset(g_fc, 0, sizeof g_fc); g_fcw = g_fch = 1; memcpy(g_fpal, g_vp, sizeof g_fpal); g_fc[0].te = te; g_fc[0].pal = (uint8_t)g_vpal; g_fc[0].hay = 1; fig_abre(); }
static int vid_accion(int a, int v, int mx, int my)
{
    switch (a) {
    case A_VIDE: vid_figura(); return 1;
    case A_VIDQ: g_vque = v; g_vdesp = 0; return 1;
    case A_VIDS: g_vsel = g_vsel >= 1 && g_vsg[g_vsel] == g_vsg[v] ? -1 : v; return 1;
    case A_VIDP: g_vpal = v; return 1;
    case A_VIDI: if (v == 1) { int c = (mx - g_rvimg.x) / 34, f = (my - g_rvimg.y + g_vdesp) / 34; if (g_desm && c >= 0 && c < g_vcol) vid_casilla((uint32_t)(f * g_vcol + c)); return 1; }   /* SOMA_1434 */
        if (v == 0 && g_rvimg.w) { int px = (mx - g_rvimg.x) / g_vz, py = (my - g_rvimg.y) / g_vz, s = 381; for (; s >= 1; s--) if (g_vsh[s] > 0 && px >= g_vsx[s] && px < g_vsx[s] + g_vsw[s] && py >= g_vsy[s] && py < g_vsy[s] + g_vsh[s] && (g_vsel < 1 || g_vsg[s] != g_vsg[g_vsel])) break; g_vsel = s >= 1 ? s : -1;   /* el de encima; pulsando otra vez, el de debajo */ if (g_vsel >= 1) for (int k = 0; k < g_vnf; k++) if (g_vfilas[k] == g_vsg[g_vsel]) g_vdesp = k * 20 - 60; } return 1;
    default: return 0;
    }
}
