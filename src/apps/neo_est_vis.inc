/* SOMA_1411_NEOGEO_ESTUDIO: lo que se ve (incluido en neo_est.c) */
static const char *const PLANT_T[] = { "Plataformas", "Naves", "Vac\303\255o", "Ensamblador", "Aventura: El faro dormido", "Lucha", "Puzle" };
static const char *const PLANT_Q[] = { "Un h\303\251roe que salta y dispara, enemigos y un jefe. Todo se cambia sin programar.", "Una nave, oleadas de enemigos y el fondo que avanza solo.", "Un mu\303\261eco que se mueve y nada m\303\241s. Para hacerlo todo en NeoScript.", "Sin motor: el programa entero en ensamblador del 68000, si quieres controlarlo todo.", "Un juego terminado: cinco niveles, jefe, historia, m\303\272sica, dos jugadores y dos idiomas. Para jugarlo, abrirlo por dentro y copiar lo que te sirva.", "Dos luchadores, contra la m\303\241quina o contra otro. Sus golpes se hacen en la pesta\303\261a Golpes, sin programar.", "Juntar piezas iguales antes de que se acabe el tiempo. Todo en un archivo de NeoScript." };   /* SOMA_1420_NEOGEO_AVENTURA */
static void escena(int k, int x, int y, int w, int h)                     /* el dibujo de cada plantilla */
{
    int u = h / 12; if (u < 2) u = 2;
    if (k == 0) { rr(x, y, w, h, 8, 0x003E7CB8u); rect(x, y + h - 3 * u, w, u, 0x005CB852u); rect(x, y + h - 2 * u, w, 2 * u, 0x008A5A34u); rect(x + w / 2, y + h - 6 * u, 5 * u, u, 0x00C98B4Bu); rr(x + 2 * u, y + h - 6 * u, 2 * u, 3 * u, 3, 0x00F0C8A0u); rect(x + 2 * u, y + h - 5 * u + u / 2, 2 * u, 3 * u / 2, 0x008E5BD0u); fb_fill_circle(x + w / 2 + 2 * u, y + h - 8 * u, u, K_ACC); rr(x + w - 5 * u, y + h - 5 * u, 3 * u, 2 * u, u, 0x005CC46Au); }
    else if (k == 1) { rr(x, y, w, h, 8, 0x00121433u); for (int i = 0; i < 22; i++) rect(x + (i * 47) % (w - 2), y + (i * 29) % (h - 2), 2, 2, i % 3 ? 0x005A6390u : 0x00D8DEF5u); rr(x + 2 * u, y + h / 2 - u, 5 * u, 2 * u, u, 0x00CBD5E1u); rect(x + 2 * u, y + h / 2 - u / 3, u, u, 0x00F97316u); for (int i = 0; i < 3; i++) rect(x + 8 * u + i * 3 * u, y + h / 2 - 1, u + 2, 3, K_ACC); rr(x + w - 4 * u, y + 2 * u, 3 * u, 2 * u, u, 0x00E0526Eu); rr(x + w - 5 * u, y + h - 4 * u, 3 * u, 2 * u, u, 0x00E0526Eu); }
    else if (k == 2) { rr(x, y, w, h, 8, 0x002B4C8Cu); rr(x + w / 2 - u, y + h / 2 - 2 * u, 2 * u, 4 * u, 3, 0x00F0C8A0u); rect(x + w / 2 - u, y + h / 2 - u / 2, 2 * u, 2 * u, 0x008E5BD0u); }
    else if (k == 4) {                                                    /* el faro, de noche */
        rr(x, y, w, h, 8, 0x001A2450u); for (int i = 0; i < 30; i++) rect(x + 4 + (i * 61) % (w - 8), y + 3 + (i * 17) % (h * 6 / 10), 2, 2, i % 3 ? 0x006E7FB8u : 0x00E6ECFFu); rect(x, y + h - 3 * u, w, 3 * u, 0x00233A72u); int fx = x + w * 7 / 10, fb = y + h - 3 * u, fh = 7 * u, l = 2 * u;
        for (int i = 0; i < w * 6 / 10; i += 2) { int q = u / 3 + i * 2 * u / (w * 6 / 10); rect(fx - l - i, fb - fh - u / 2 - q, 2, 2 * q, 0x006A6A78u); }
        rr(fx - 4 * u, fb - u, 8 * u, 2 * u, u, 0x004A5178u); for (int i = 0; i < 5; i++) { int a = l * (10 + i) / 10; rect(fx - a / 2, fb - fh + i * fh / 5, a, fh / 5 + 1, i & 1 ? 0x00ECE8F0u : 0x00C6424Au); } rect(fx - u / 2 - 2, fb - fh - u, u + 4, u, 0x00FFE896u); rect(fx - u, fb - fh - 2 * u, 2 * u, u, 0x00C6424Au);
        int px = x + w / 5, py = fb + u; rr(px, py - 4 * u, 2 * u, 2 * u, u, 0x00F4BE94u); rect(px, py - 4 * u, 2 * u, u * 2 / 3, 0x0070302Cu); rect(px + u / 4, py - 2 * u, u * 3 / 2, 2 * u, 0x00248E94u); rect(px + 2 * u, py - u - u / 2, u, u, K_ACC);
    }
    else if (k == 5) {                                                    /* SOMA_1423_NEOGEO_GENEROS */
        rr(x, y, w, h, 8, 0x00B8627Au); rect(x, y + h - 3 * u, w, 3 * u, 0x00865648u); fb_fill_circle(x + w * 6 / 10, y + h / 2, 2 * u, 0x00FFDE98u);
        for (int i = 0; i < 2; i++) { int s = i ? -1 : 1, cx = x + w / 2 - s * 4 * u, py = y + h - 2 * u; uint32_t c = i ? 0x00BA3E3Au : 0x003A76BEu, c2 = i ? 0x004A4E60u : 0x00ECECF4u; rect(cx - u, py - 4 * u, 2 * u, 2 * u + u / 2, c); rect(cx - u, py - 2 * u, u, 2 * u, c2); rect(cx + u / 4, py - 2 * u, u, 2 * u, c2); rr(cx - u * 3 / 4, py - 6 * u, u * 3 / 2, 2 * u, u / 2, 0x00EEB88Eu); rect(s > 0 ? cx + u : cx - 3 * u, py - 4 * u + 2, 2 * u, u * 2 / 3, c); }
        for (int i = 0; i < 2; i++) rect(x + w / 2 + (i ? u : -w * 3 / 8 - u), y + u, w * 3 / 8, u * 2 / 3, K_ACC);
    }
    else if (k == 6) {
        rr(x, y, w, h, 8, 0x000C1E40u); static const uint32_t PI[] = { 0x00FA9646u, 0x004696ECu, 0x00EC6EA0u, 0x00E2E2F0u, 0x004AB060u, 0x00DE463Eu }; int q = (h - 8) / 4, n = (w - 8) / q; for (int j = 0; j < 4; j++) for (int i = 0; i < n; i++) { int a = x + 4 + i * q, b = y + 4 + j * q; if ((i + j) & 1) rect(a, b, q, q, 0x0010264Eu); fb_fill_circle(a + q / 2, b + q / 2, q * 2 / 5, PI[(i * 5 + j * 3 + i * j) % 6]); }
    }
    else { rr(x, y, w, h, 8, 0x000B101Au); static const uint8_t L[] = { 5, 9, 7, 11, 4, 8 }; for (int i = 0; i < 6; i++) { rect(x + u, y + u + i * (h - 2 * u) / 6, 2 * u, 3, K_AZUL); rect(x + 4 * u, y + u + i * (h - 2 * u) / 6, L[i] * u / 2, 3, 0x0094A3B8u); } }
}
static void pinta_inicio(int x, int y, int w, int h)
{
    int m = w > 1300 ? 60 : 28, cw = w - 2 * m, iz = cw * 46 / 100, de = cw - iz - 36; tx(x + m, y + 24, 36, "Crear juegos de Neo Geo", 26, K_TXT, WF_BOLD);
    txc(x + m, y + 60, cw, 24, "Haz un juego de cartucho: dibuja, coloca, prueba y exp\303\263rtalo. Sirve en la consola y en la recreativa.", 14, K_DIM, 0);
    int x0 = x + m, yy = y + 104; tx(x0, yy, 26, "Tus juegos", 17, K_TXT, WF_BOLD); yy += 36; int al = y + h - yy - 16, nc = iz / 250; if (nc < 1) nc = 1;
    int tw_ = (iz - (nc - 1) * 12) / nc; corta(x0, yy, iz, al);
    if (!g_npr) { rr(x0, yy, iz, 92, 10, K_PANEL); (void)parrafo(x0 + 18, yy + 20, iz - 36, 24, "Aqu\303\255 saldr\303\241n los juegos que vayas haciendo. Empieza por el de la derecha: ya se puede jugar, y lo vas cambiando a tu gusto.", 14, K_DIM, 3); }
    int fil = (g_npr + nc - 1) / nc, tot = fil * 84; if (g_pr_desp > tot - al) g_pr_desp = tot - al;
    if (g_pr_desp < 0) g_pr_desp = 0;
    for (int i = 0; i < g_npr; i++) {
        int px = x0 + i % nc * (tw_ + 12), py = yy + i / nc * 84 - g_pr_desp; if (py > yy + al || py < yy - 84) continue;
        int b = bajo(A_PROY, i); rr(px, py, tw_, 74, 10, b ? K_CAJA2 : K_CAJA); rr(px + 10, py + 11, 52, 52, 8, 0x00101725u); ico(px + 20, py + 21, 32, I_CART, i ? K_DIM : K_ACC);
        txc(px + 74, py + 14, tw_ - 110, 24, g_pr[i].tit, 15, K_TXT, WF_BOLD); txc(px + 74, py + 38, tw_ - 110, 20, g_pr[i].n[0] == DES_MARCA ? "desmontado por el Deconstructor" : g_pr[i].n, 12, K_DIM, 0); zona(px, py, tw_ - 34, 74, A_PROY, i); if (b) g_ayuda = "Abrirlo";
        ico(px + tw_ - 28, py + 28, 18, I_BORRA, bajo(A_PROY_MENU, i) ? K_ERR : K_DIM); zona(px + tw_ - 34, py, 34, 74, A_PROY_MENU, i); if (bajo(A_PROY_MENU, i)) g_ayuda = "Borrar este juego";
    }
    corta_no();
    int x1 = x0 + iz + 36; yy = y + 104; tx(x1, yy, 26, "Juego nuevo", 17, K_TXT, WF_BOLD); yy += 36; rr(x1, yy, de, y + h - yy - 16, 12, K_PANEL);
    tx(x1 + 18, yy + 12, 20, "C\303\263mo se llama", 13, K_DIM, 0); tf_render(&g_ntf, x1 + 18, yy + 36, de - 36, 34, g_nfoco && !g_dlg.si, "Mi juego", K_TXT); zona(x1 + 18, yy + 36, de - 36, 34, A_NUEVO_NOM, 0);
    tx(x1 + 18, yy + 84, 20, "Con qu\303\251 empieza", 13, K_DIM, 0); int ty = yy + 108, th = (y + h - ty - 106) / 4, pw = (de - 48) / 2, pl = pw; if (th > 170) th = 170;
    if (th < 84) th = 84;
    static const uint8_t ORD[] = { 4, 0, 1, 5, 6, 2, 3 }; for (int k = 0; k < 7; k++) {                                          /* la primera, a lo ancho: el juego terminado */
        int i = ORD[k]; pw = k ? pl : de - 36; int px = x1 + 18 + (k ? ((k - 1) & 1) * (pw + 12) : 0), py = ty + (k ? 1 + ((k - 1) >> 1) : 0) * (th + 10), b = bajo(A_PLANT, i), eh = th - 72; rr(px, py, pw, th, 10, b || g_plant == i ? K_CAJA2 : K_CAJA); if (g_plant == i) borde(px, py, pw, th, 10, K_ACC);
        if (eh > 24) escena(i, px + 8, py + 8, pw - 16, eh - 6); else eh = 0;
        tx(px + 12, py + eh + 4, 24, PLANT_T[i], 14, K_TXT, WF_BOLD); (void)parrafo(px + 12, py + eh + 28, pw - 24, 17, PLANT_Q[i], 12, K_DIM, 2); zona(px, py, pw, th, A_PLANT, i);
    }
    int by = ty + 4 * th + 42; if (g_creando) tx(x1 + 18, by, 36, "Cre\303\241ndolo\342\200\246", 15, K_ACC, WF_BOLD); else (void)boton(x1 + 18, by, 200, 36, I_MAS, "Crear y abrir", 2, A_NUEVO, 0, "Crea la carpeta con un juego que ya funciona, y lo abre");
}

/* ---------------------------------------------------------------- arriba, a la izquierda y abajo */
static void pinta_barra(int x, int y, int w)
{
    rect(x, y, w, ALTO_BAR, K_BAR); rect(x, y + ALTO_BAR - 1, w, 1, K_LINE); int xx = x + 10, by = y + 8, bh = 34;
    xx += boton(xx, by, bh, bh, I_CASA, 0, 0, A_CASA, 0, "Volver a tus juegos") + 10; char t[80]; if (!dt("proyecto.txt", "nombre", t, sizeof t) || !t[0]) cpy(t, g_nombre, sizeof t);
    int an = tw(t, 16, WF_BOLD); if (an > 240) an = 240; txc(xx, y, an + 2, ALTO_BAR, t, 16, K_TXT, WF_BOLD); xx += an + 14;
    xx += boton(xx, by, bh, bh, I_DES, 0, g_ndes ? 0 : -1, A_DES, 0, "Deshacer (Ctrl+Z)") + 4; xx += boton(xx, by, bh, bh, I_REH, 0, g_nreh ? 0 : -1, A_REH, 0, "Rehacer (Ctrl+Y)") + 14;
    int xd = x + w - 10; const char *jt = g_monta == M_JUGAR || g_monta == M_NIVEL ? "Montando\342\200\246" : "Jugar"; int jw = 116; xd -= jw; (void)boton(xd, by, jw, bh, I_PLAY, jt, 2, A_JUGAR, 0, "Montarlo y jugar desde el principio (F9)"); xd -= 8;
    if (g_sel.tipo == N_NIVEL) { int q = tw("Este nivel", 13, 0) + 46; xd -= q; (void)boton(xd, by, q, bh, I_PLAY, "Este nivel", 0, A_JUGAR_NIVEL, 0, "Jugar empezando por este nivel (F10)"); xd -= 14; } else xd -= 6;
    xd -= bh; if (!g_desm) (void)boton(xd, by, bh, bh, I_IA, 0, g_ia_ver, A_IA, 0, "El ayudante: le pides algo y lo hace. Usa la IA que tengas puesta en Ajustes"); xd -= 12;   /* SOMA_1418 */
    static const char *const V[] = { "Sencilla", "Completa", "Experta" }; static const char *const VQ[] = { "Solo lo que hace falta para hacer un juego", "Tambi\303\251n los dibujos, el c\303\263digo y lo que gasta de la consola", "Todo: el motor, el ensamblador y el procesador por dentro" };
    for (int i = 2; i >= 0; i--) { int q = tw(V[i], 12, 0) + 20; xd -= q; int on = g_vista == i, b = bajo(A_VISTA, i); rr(xd, by + 3, q - 2, bh - 6, 6, on ? K_CAJA2 : b ? K_CAJA : K_BAR); tx(xd + 9, by, bh, V[i], 12, on ? K_ACC : K_DIM, 0); zona(xd, by, q, bh, A_VISTA, i); if (b) g_ayuda = VQ[i]; }
    xd -= 10;
    if (g_msg[0]) { ico(xx, y + 16, 18, g_msg_mal ? I_AVISO : I_BIEN, g_msg_mal ? K_ERR : K_OK); txc(xx + 24, y, xd - xx - 24, ALTO_BAR, g_msg, 13, g_msg_mal ? K_ERR : K_TXT, 0); }
    else if (g_monta) txc(xx, y, xd - xx, ALTO_BAR, g_monta == M_EXPORTA ? "Exportando\342\200\246" : g_monta == M_PRUEBA ? "Probando el juego\342\200\246" : "Montando\342\200\246", 13, K_DIM, 0);
    else if (g_listo) txc(xx, y, xd - xx, ALTO_BAR, "Los cambios est\303\241n montados: pulsa Jugar para verlos.", 13, K_AVI, 0);
    else if (g_ayuda) txc(xx, y, xd - xx, ALTO_BAR, g_ayuda, 13, K_DIM, 0);
}
static void pinta_izq(int x, int y, int w, int h)
{
    rect(x, y, w, h, K_PANEL); rect(x + w - 1, y, 1, h, K_LINE); corta(x, y, w - 1, h); int fh = 30, yy = y + 8 - g_izq_desp, sel = -1;
    for (int i = 0; i < g_nno; i++) {
        struct nodo *q = &g_no[i]; int a = q->tipo == N_TIT ? 34 : q->tipo == N_PERS || q->tipo == N_DIB ? 34 : fh, es = q->tipo != N_TIT && igual(q->ruta, g_sel.ruta); if (es) sel = yy + g_izq_desp - y;
        if (yy + a > y && yy < y + h) {
            if (q->tipo == N_TIT) { tx(x + 14, yy + 8, 24, q->n, 11, K_DIM, WF_BOLD); if (q->mini) { int b = bajo(A_ANADE, q->i); ico(x + w - 32, yy + 11, 18, I_MAS, b ? K_ACC : K_DIM); zona(x + w - 40, yy + 4, 34, 30, A_ANADE, q->i); if (b) g_ayuda = q->i == N_NIVEL ? "A\303\261adir un nivel" : q->i == N_PERS ? "A\303\261adir un personaje, un enemigo o una cosa" : q->i == N_CANCION ? "A\303\261adir una canci\303\263n" : q->i == N_ESCENA ? "A\303\261adir una escena" : q->i == N_DIB ? "A\303\261adir un dibujo" : "A\303\261adir un archivo de c\303\263digo"; } }
            else {
                if (es || bajo(A_NODO, i)) rr(x + 6, yy + 1, w - 13, a - 2, 7, es ? K_CAJA2 : K_CAJA);
                if (es) rr(x + 6, yy + 6, 3, a - 12, 1, K_ACC);
                if (q->tipo == N_PERS) mini_pers(q->n, x + 14, yy + 3, 28, 28); else if (q->tipo == N_DIB) { struct img *m = im(q->ruta); if (m) pinta_caja(m, 0, 0, m->w > m->h * 4 ? m->h * 4 : m->w, m->h, x + 14, yy + 3, 28, 28); } else ico(x + 18, yy + 6, 18, q->mini, es ? K_ACC : K_DIM);
                txc(x + 50, yy, w - 60, a, q->n, 13, es ? K_TXT : 0x00C3CBDAu, es ? WF_BOLD : 0); zona(x, yy, w, a, A_NODO, i);
            }
        }
        yy += a;
    }
    corta_no(); g_izq_alto = yy + g_izq_desp - y + 10;
    if (g_izq_ver && sel >= 0) { g_izq_ver = 0; if (sel < g_izq_desp + 20) g_izq_desp = sel - 20; else if (sel + 40 > g_izq_desp + h) g_izq_desp = sel + 60 - h; g_ver++; }
    if (g_izq_desp > g_izq_alto - h) g_izq_desp = g_izq_alto - h;
    if (g_izq_desp < 0) g_izq_desp = 0;
    if (g_izq_alto > h) { int t = h * h / g_izq_alto; rr(x + w - 6, y + (int)((int64_t)g_izq_desp * h / g_izq_alto), 3, t, 1, 0x003A475Fu); }
}
static int gra_de(const char *cancion, char *o, uint32_t cap);
#define MB(m) (1u << (m))
#define MB_COSA (MB(17) | MB(18) | MB(19) | MB(20) | MB(21) | MB(22))     /* control, muelle, plataforma, arma, llave y puerta */
static int ins_celdas(int x, int y, int w, int pinta)                     /* las del elegido; devuelve lo alto que son */
{
    int nc = w / 200; if (nc < 2) nc = 2;
    int cw = (w - (nc - 1) * 8) / nc, k = 0; const char *r = g_sel.ruta;
#define C(F) do { if (pinta) { int cx = x + k % nc * (cw + 8), cy = y + k / nc * CEL_H; F; } k++; } while (0)
    if (g_sel.tipo == N_PERS) {
        struct persj *p = pers_lee(g_sel.n); int m = p ? p->modo : 14; uint32_t b = MB(m);
        /* SOMA_1437_NEOGEO_GOLPES */
        if (g_pest == PE_GOL) {
            if (g_gsel >= g_ngo) return 0;
            C(c_elige(cx, cy, cw, "Bot\303\263n", r, gk("boton"), Q_GBOTON, "A", "Con A+B, los dos a la vez"));
            C(c_elige(cx, cy, cw, "Antes del bot\303\263n", r, gk("antes"), Q_GANTES, "nada", "Las direcciones que hay que hacer: hacia adelante es siempre hacia el otro"));
            C(c_elige(cx, cy, cw, "Se hace", r, gk("donde"), Q_GDONDE, "suelo", "De pie, agachado o en el aire. Los de pie que piden direcciones salen tambi\303\251n agachado"));
            C(c_num(cx, cy, cw, "Da\303\261o", r, gk("dano"), 0, 6000, 100, 500, "La vida que quita: un luchador tiene unos 96 puntos"));
            C(c_num(cx, cy, cw, "Empuja", r, gk("empuja"), 0, 1200, 100, 300, "Lo que lo echa hacia atr\303\241s"));
            C(c_num(cx, cy, cw, "Aturde", r, gk("aturde"), 100, 6000, 100, 1400, "Los cuadros que se queda sin poder hacer nada. Si se cubre, una cuarta parte menos"));
            C(c_sino(cx, cy, cw, "Lo tumba", r, gk("tumba"), 0, "Sale volando y cae al suelo"));
            C(c_elige(cx, cy, cw, "C\303\263mo se para", r, gk("para"), Q_GPARA, "igual", "Los de salto se suelen parar de pie, y los barridos, agachado"));
            C(c_elige(cx, cy, cw, "Si da, sigue con", r, gk("sigue"), Q_GSIGUE, "nada", "Los golpes con los que se encadena: al dar, se puede cortar este y hacer uno de esos"));
            C(c_elige(cx, cy, cw, "Lanza", r, gk("lanza"), Q_GLANZA, "nada", "Un personaje de los de bala. Sale de la caja Golpe del luchador, la de Animaciones"));
            C(c_elige(cx, cy, cw, "Suena", r, gk("suena"), Q_EFECTO, "nada", "Al hacerlo, d\303\251 o no d\303\251"));
            C(c_num(cx, cy, cw, "Avanza", r, gk("avanza"), -800, 1200, 25, 0, "Puntos en cada cuadro mientras lo hace. Con menos, hacia atr\303\241s"));
            C(c_num(cx, cy, cw, "Sube", r, gk("sube"), 0, 1200, 25, 0, "Salta al hacerlo, con esa fuerza"));
            C(c_num(cx, cy, cw, "Veces que puede dar", r, gk("veces"), 0, 900, 100, 100, "Una por cada dibujo con golpe. Con 0, no da"));
            C(c_num(cx, cy, cw, "Fuerza que gasta", r, gk("cuesta"), 0, 4800, 200, 0, "De la barra azul de abajo, que tiene 48. Si no hay bastante, no sale"));
            C(c_num(cx, cy, cw, "Fuerza que da", r, gk("da"), 0, 4800, 200, 800, "Lo que llena la barra azul, si da"));
            return k ? (k + nc - 1) / nc * CEL_H : 0;
        }
        C(c_elige(cx, cy, cw, "Qu\303\251 hace", r, "comportamiento", Q_MODO, "decorado", MODOS_QUE[m]));
        if (m == 23) {
            C(c_elige(cx, cy, cw, "Se llama", r, "nombre", Q_TEXTO, g_sel.n, "Como sale en el juego"));
            C(c_num(cx, cy, cw, "Vida", r, "vida", 800, 12000, 400, 9600, "Un golpe suele quitar entre 5 y 15"));
            C(c_num(cx, cy, cw, "Velocidad", r, "velocidad", 25, 600, 25, 100, "Hacia adelante: puntos en cada cuadro"));
            C(c_num(cx, cy, cw, "Hacia atr\303\241s", r, "atras", 25, 600, 25, 100, "Suele andar m\303\241s despacio hacia atr\303\241s"));
            C(c_num(cx, cy, cw, "Salto", r, "salto", 400, 1200, 25, 850, "La fuerza con la que salta"));
            C(c_num(cx, cy, cw, "Tama\303\261o, por ciento", r, "tamano", 500, 10000, 500, 10000, "La consola encoge, pero no agranda: dib\303\272jalo al tama\303\261o m\303\241s grande que vaya a tener"));
            return k ? (k + nc - 1) / nc * CEL_H : 0;
        }
        if (b & (MB(0) | MB(1) | MB(2) | MB(3) | MB(4) | MB(5) | MB(7) | MB(13) | MB(15) | MB(16) | MB(19))) C(c_num(cx, cy, cw, "Velocidad", r, "velocidad", 0, 800, 10, 100, "Puntos que avanza en cada cuadro (hay 60 por segundo)"));
        if (b & (MB(0) | MB(3) | MB(4) | MB(13) | MB(18))) C(c_num(cx, cy, cw, m == 18 ? "Fuerza" : m == 4 ? "Tama\303\261o de la onda" : "Salto", r, "salto", 0, 1200, 10, 0, m == 4 ? "Lo que sube y baja al volar" : "La fuerza con la que salta"));
        if (b & ~(MB(7) | MB(8) | MB(9) | MB(10) | MB(11) | MB(14) | MB_COSA)) C(c_num(cx, cy, cw, "Vida", r, "vida", 100, m == 13 ? 6000 : 2000, 100, 100, m <= 1 ? "Los golpes que aguanta (salen como corazones)" : "Los golpes que aguanta"));
        if (b & (MB(0) | MB(2) | MB(3) | MB(4) | MB(5) | MB(6) | MB(7) | MB(13) | MB(15) | MB(16))) C(c_num(cx, cy, cw, "Da\303\261o", r, "dano", 0, 1000, 100, 100, "La vida que quita al tocar"));
        if (b & ~(MB(0) | MB(1) | MB(7) | MB(9) | MB(11) | MB(14) | MB(17) | MB(18) | MB(19))) C(c_num(cx, cy, cw, "Puntos", r, "puntos", 0, m == 13 ? 2000000 : 200000, 1000, 0, "Los que da al cogerlo o vencerlo"));
        if (b & (MB(0) | MB(1) | MB(2) | MB(4) | MB(6) | MB(13) | MB(16) | MB(20))) C(c_elige(cx, cy, cw, m == 20 ? "Da para disparar" : "Dispara", r, "dispara", Q_BALA, "nada", "Qu\303\251 personaje es la bala"));
        if (b & (MB(0) | MB(1) | MB(2) | MB(3) | MB(4) | MB(6) | MB(13))) C(c_num(cx, cy, cw, m == 3 ? "Espera entre saltos" : "Espera entre disparos", r, "cadencia", 100, 18000, 100, 2000, "En cuadros: 60 son un segundo"));
        /* SOMA_1416_NEOGEO_HISTORIA: lo del 1415 */
        if (b & (MB(2) | MB(4) | MB(6) | MB(13))) C(c_elige(cx, cy, cw, "Ataque", r, "ataque", Q_ATAQUE, "suyo", "C\303\263mo dispara, o si embiste"));
        if (b & (MB(2) | MB(3) | MB(4) | MB(5) | MB(6) | MB(12) | MB(13) | MB(16))) C(c_elige(cx, cy, cw, "Suelta", r, "suelta", Q_SUELTA, "nada", "Lo que deja al vencerlo o romperlo"));
        if (b & MB(14)) C(c_elige(cx, cy, cw, "Dice", r, "dice", Q_ESCENA, "nada", "La escena que cuenta si el jugador se acerca y pulsa arriba"));
        if (b & MB(19)) { C(c_num(cx, cy, cw, "Recorrido", r, "recorrido", 1600, 80000, 800, 6400, "Los cuadros que tarda en dar la vuelta")); C(c_sino(cx, cy, cw, "De arriba abajo", r, "vertical", 0, "Si no, va de lado a lado")); }
        /* SOMA_1436_NEOGEO_ENCOGE */
        C(c_num(cx, cy, cw, "Tama\303\261o, por ciento", r, "tamano", 500, 10000, 500, 10000, "La consola encoge, pero no agranda: dib\303\272jalo al tama\303\261o m\303\241s grande que vaya a tener"));
        if (g_vista >= 1) {
            C(c_num(cx, cy, cw, "Crece al salir", r, "crece", 0, 12000, 500, 0, "En cu\303\241ntos cuadros llega a su tama\303\261o, como si viniera de lejos. Mientras, no hace nada. 0: sale entero"));
            if (b & ~(MB(7) | MB(11) | MB(14) | MB(17) | MB(18) | MB(19))) C(c_sino(cx, cy, cw, m >= 8 && m <= 22 && m != 12 && m != 13 && m != 15 && m != 16 ? "Se encoge al cogerlo" : "Se encoge al morir", r, "encoge", 0, "Se va haciendo peque\303\261o hasta que desaparece"));
            C(c_num(cx, cy, cw, "Late hasta, por ciento", r, "late", 500, 10000, 500, 10000, "Se encoge hasta ah\303\255 y vuelve, sin parar. Con 100, no late"));
            if (p && p->late < 100) C(c_num(cx, cy, cw, "Late cada", r, "late_cada", 400, 24000, 400, 4000, "En cuadros: 60 son un segundo"));
        }
        if (b & MB(0)) C(c_sino(cx, cy, cw, "Mata al pisar", r, "pisa", 1, "Cayendo encima de un enemigo, lo vence"));
        if (b & (MB(2) | MB(5) | MB(7) | MB(13) | MB(16))) C(c_sino(cx, cy, cw, "Vuela", r, "vuela", modo_def(m, 1), "No se cae"));
        if (b & (MB(0) | MB(18))) C(c_elige(cx, cy, cw, m == 18 ? "Suena" : "Suena al saltar", r, "suena salta", Q_EFECTO, "nada", "Un efecto de Efectos"));
        if (b & (MB(0) | MB(1) | MB(2) | MB(4) | MB(6) | MB(13))) C(c_elige(cx, cy, cw, "Suena al atacar", r, "suena ataca", Q_EFECTO, "nada", "Un efecto de Efectos"));
        if (b & ~(MB(7) | MB(8) | MB(9) | MB(10) | MB(11) | MB(14) | MB_COSA)) C(c_elige(cx, cy, cw, "Suena al herirlo", r, "suena herido", Q_EFECTO, "nada", "Un efecto de Efectos"));
        if (b & ~(MB(7) | MB(14) | MB(18) | MB(19))) C(c_elige(cx, cy, cw, m >= 17 ? "Suena al tocarlo" : m >= 8 && m <= 11 ? "Suena al cogerlo" : "Suena al morir", r, "suena muere", Q_EFECTO, "nada", "Un efecto de Efectos"));
    } else if (g_sel.tipo == N_NIVEL) {
        char q[40]; (void)dt(r, "camara#0", q, sizeof q);
        C(c_elige(cx, cy, cw, "T\303\255tulo", r, "titulo", Q_TEXTO, g_sel.n, "Sale al empezar el nivel"));
        idi_lee(); for (int i = 1; i < g_nidi; i++) { char cl[16] = "titulo ", nm[40] = "En "; cat(cl, IDI[g_idi[i]], sizeof cl); cat(nm, IDI_N[g_idi[i]], sizeof nm); C(c_elige(cx, cy, cw, nm, r, cl, Q_TEXTO, "falta", "El t\303\255tulo en ese idioma")); }
        C(c_elige(cx, cy, cw, "M\303\272sica", r, "musica", Q_MUSICA, "nada", "La canci\303\263n que suena"));
        C(c_elige(cx, cy, cw, "Antes de empezar", r, "escena", Q_ESCENA, "nada", "La escena que se cuenta antes"));
        C(c_elige(cx, cy, cw, "Suelo", r, "casillas", Q_DIBUJO, "", "El dibujo con las casillas de 16x16 con las que se hace"));
        C(c_elige(cx, cy, cw, "Fondo", r, "fondo", Q_DIBUJO, "nada", "El dibujo de detr\303\241s: se repite, y se mueve m\303\241s despacio"));
        C(c_num(cx, cy, cw, "Velocidad del fondo", r, "fondo_velocidad", 0, 200, 5, 50, "Lo que se mueve respecto a lo de delante: 0 quieto, 1 igual"));
        C(c_elige(cx, cy, cw, "C\303\241mara", r, "camara", Q_CAMARA, "sigue al jugador", "Sigue al jugador o avanza sola"));
        if (igual(q, "avanza")) C(c_num(cx, cy, cw, "Puntos por segundo", r, "camara#1", 500, 25500, 500, 6000, "Lo que avanza la c\303\241mara"));
        static const char *const CO[] = { "Color de detr\303\241s: rojo", "Verde", "Azul" }; static const char *const CC[] = { "color#0", "color#1", "color#2" };
        /* SOMA_1422_NEOGEO_LINEAS */
        char ci[60]; int hci = dt(r, "cielo", ci, sizeof ci) && ci[0] && !igual(ci, "no"); C(c_elige(cx, cy, cw, "Cielo en degradado", r, "cielo", Q_CIELO, "nada", "Un color distinto cada cuatro l\303\255neas, detr\303\241s de todo. No gasta paletas"));
        if (hci && g_vista >= 1) { static const char *const A_[] = { "Arriba: rojo", "Arriba: verde", "Arriba: azul", "Abajo: rojo", "Abajo: verde", "Abajo: azul" }; static const char *const K_[] = { "cielo#0", "cielo#1", "cielo#2", "cielo#3", "cielo#4", "cielo#5" }; for (int i = 0; i < 6; i++) C(c_num(cx, cy, cw, A_[i], r, K_[i], 0, 3100, 100, 0, "De 0 a 31")); }
        C(c_num(cx, cy, cw, "Ondas en el fondo", r, "ondas#0", 0, 800, 100, 0, "El fondo se mueve como el agua: cu\303\241ntos puntos")); if (dt(r, "ondas#0", ci, sizeof ci) && ci[0] && !igual(ci, "0")) C(c_num(cx, cy, cw, "Ondas desde la l\303\255nea", r, "ondas#1", 0, 22000, 400, 0, "Lo de encima se queda quieto"));
        /* SOMA_1432_NEOGEO_SUELO */
        C(c_elige(cx, cy, cw, "Suelo en perspectiva", r, "suelo", Q_DIBUJO, "nada", "Un dibujo de 16, 32, 64 o 128 de ancho que se repite: cada l\303\255nea se mueve a su velocidad, m\303\241s deprisa cuanto m\303\241s abajo"));
        if (dt(r, "suelo", ci, sizeof ci) && ci[0] && !igual(ci, "no")) { C(c_num(cx, cy, cw, "El suelo, desde la l\303\255nea", r, "suelo_linea", 6400, 21600, 400, 16000, "De la pantalla, que tiene 224")); C(c_num(cx, cy, cw, "Arriba se mueve", r, "suelo_velocidad#0", 0, 400, 5, 60, "1: como lo de delante")); C(c_num(cx, cy, cw, "Abajo se mueve", r, "suelo_velocidad#1", 0, 400, 5, 140, "1: como lo de delante")); }
        for (int i = 0; i < 3; i++) C(c_num(cx, cy, cw, CO[i], r, CC[i], 0, 3100, 100, i == 0 ? 600 : i == 1 ? 1000 : 1800, "Lo que se ve donde no hay nada dibujado"));
    } else if (g_sel.tipo == N_JUEGO && !g_desm) {
        C(c_elige(cx, cy, cw, "Nombre", r, "nombre", Q_TEXTO, "Mi juego", "Sale en el t\303\255tulo y en el cartucho"));
        C(c_elige(cx, cy, cw, "Autor", r, "autor", Q_TEXTO, "", "Sale debajo del t\303\255tulo"));
        C(c_elige(cx, cy, cw, "A\303\261o", r, "anio", Q_NUMERO, "2026", "El a\303\261o del juego"));
        C(c_elige(cx, cy, cw, "N\303\272mero de juego", r, "numero", Q_NUMERO, "8001", "De una a cuatro cifras. Los de los juegos de siempre van del 1 al 300"));
        C(c_elige(cx, cy, cw, "G\303\251nero", r, "genero", Q_GENERO, "otro", "Lo usan las fichas de los emuladores"));
        C(c_elige(cx, cy, cw, "M\303\272sica del t\303\255tulo", r, "musica_titulo", Q_MUSICA, "nada", "La que suena en la pantalla del t\303\255tulo"));
        /* SOMA_1416 */
        char q[20]; int dos = dt(r, "jugadores", q, sizeof q) && q[0] == '2';
        C(c_num(cx, cy, cw, "Jugadores", r, "jugadores", 100, 200, 100, 100, "Dos a la vez: el segundo entra con su Start"));
        if (dos) C(c_elige(cx, cy, cw, "El segundo es", r, "segundo", Q_SEGUNDO, "el mismo, otros colores", "El personaje del segundo jugador"));
        C(c_num(cx, cy, cw, "Vidas", r, "vidas", 100, 900, 100, 300, "Con cu\303\241ntas se empieza")); C(c_num(cx, cy, cw, "Se puede continuar", r, "continuar", 0, 900, 100, 0, "Cu\303\241ntas veces, al acabarse las vidas"));
        C(c_elige(cx, cy, cw, "Al perder una vida", r, "al_morir", Q_MORIR, "vuelve al control", "De d\303\263nde se sigue")); C(c_num(cx, cy, cw, "Vida extra cada", r, "vida_extra", 0, 10000000, 500000, 2000000, "Puntos. Con 0, nunca"));
        C(c_sino(cx, cy, cw, "Men\303\272 al empezar", r, "menu", 0, "Jugar, seguir, opciones, r\303\251cords y cr\303\251ditos. En la recreativa no sale")); C(c_elige(cx, cy, cw, "Imagen del t\303\255tulo", r, "imagen_titulo", Q_FONDO, "nada", "De 320x224 por lo menos, con el nombre del juego dibujado"));
        C(c_elige(cx, cy, cw, "Escena del principio", r, "escena_inicio", Q_ESCENA, "nada", "Se cuenta al empezar la partida")); C(c_elige(cx, cy, cw, "Escena del final", r, "escena_final", Q_ESCENA, "nada", "Se cuenta al acabar el juego"));
        C(c_elige(cx, cy, cw, "M\303\272sica de los cr\303\251ditos", r, "musica_creditos", Q_MUSICA, "nada", "La que suena con los cr\303\251ditos"));
    } else if (g_sel.tipo == N_CANCION && gra_de(g_sel.n, (char[96]){ 0 }, 96)) {       /* SOMA_1441_NEOGEO_GRABA */
        C(c_elige(cx, cy, cw, "Calidad, en Hz", r, "hz", Q_HZ, "22050", "Cu\303\241ntas muestras por segundo. Con el doble, ocupa el doble"));
        C(c_num(cx, cy, cw, "Volumen de la grabaci\303\263n", r, "volumen", 0, 1500, 100, 1500, "Respecto a los efectos"));
        C(c_sino(cx, cy, cw, "Se repite al acabar", r, "vuelve", 1, "Si no, suena una vez"));
    } else if (g_sel.tipo == N_ESCENA) {
        C(c_elige(cx, cy, cw, "M\303\272sica", r, "musica", Q_MUSICA, "nada", "La canci\303\263n que suena"));
    }
#undef C
    return k ? (k + nc - 1) / nc * CEL_H : 0;
}

/* ---------------------------------------------------------------- el juego */
static void barrita(int x, int y, int w, const char *n, int v, int max, const char *t, const char *ay)
{
    int p = max > 0 ? (int)((int64_t)v * w / max) : 0; if (p > w) p = w; uint32_t c = v * 100 > max * 100 ? K_ERR : v * 100 > max * 85 ? K_AVI : K_OK;
    txc(x, y, w - tw(t, 12, 0) - 6, 18, n, 12, K_DIM, 0); tx(x + w - tw(t, 12, 0), y, 18, t, 12, K_TXT, 0); rr(x, y + 20, w, 5, 2, K_CAJA); if (p > 2) rr(x, y + 20, p, 5, 2, c); if (g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + 28) g_ayuda = ay;
}
static void segundos(char *o, uint32_t cap, uint32_t c) { num(o, cap, c / 60); cat(o, ".", cap); num(o, cap, c % 60 / 6); cat(o, " s", cap); }
static void pinta_juego_en(int x, int y, int w, int h, int grande)
{
    rr(x, y, w, h, 4, 0x00000000u); int r[4] = { x, y, w, h };
    if (!nj_pinta(x + 2, y + 2, w - 4, h - 4, r)) {
        const char *t = g_monta || g_j.cargando ? "Montando\342\200\246" : g_nerr ? "No se ha podido montar" : "Pulsa Jugar"; if (!g_monta) ico(x + w / 2 - 22, y + h / 2 - 44, 44, g_nerr ? I_AVISO : I_PLAY, g_nerr ? K_ERR : 0x003A475Fu); txcen(x, y + h / 2 + 6, w, 28, t, 15, K_DIM, 0);
    }
    if (g_foco_juego && g_j.jugando && !g_j.pausa) borde(x, y, w, h, 4, K_ACC);
    else if (g_j.jugando && g_j.pausa) { rr(x + 10, y + 10, tw("En pausa", 12, 0) + 20, 24, 6, 0x00141C2Bu); tx(x + 20, y + 10, 24, "En pausa", 12, K_ACC, 0); }
    if (g_j.repite) { rr(x + 10, y + 10, tw("Repitiendo", 12, 0) + 20, 24, 6, 0x00141C2Bu); tx(x + 20, y + 10, 24, "Repitiendo", 12, K_AZUL, 0); }
    zona(x, y, w, h, g_j.jugando ? A_JUEGO : A_JUGAR, 0); g_rjuego.x = x; g_rjuego.y = y; g_rjuego.w = w; g_rjuego.h = h; (void)grande;
}
static struct rc g_rtiempo;
static void pinta_mandos_(int x, int y, int w)                            /* pausa, atras, repetir... y el tiempo */
{
    int h = 32, xx = x, si = g_j.jugando ? 0 : -1, p = g_j.jugando && g_j.pausa;
    xx += boton(xx, y, h + 10, h, p || !g_j.jugando ? I_PLAY : I_PAUSA, 0, si, A_PAUSA, 0, p ? "Seguir desde aqu\303\255 (F6)" : "Parar (F6)") + 5;
    xx += boton(xx, y, h, h, I_PASO, 0, si, A_PASO, 0, "Un cuadro m\303\241s, y parar (F7)") + 5; xx += boton(xx, y, h, h, I_REPITE, 0, g_j.jugando && g_j.ultimo > g_j.cuadro + 1 ? 0 : -1, A_REPITE, 0, "Repetir lo que has jugado desde aqu\303\255, con los cambios que hayas hecho (F8)") + 5;
    xx += boton(xx, y, h, h, I_REINI, 0, si, A_REINI, 0, "Empezar otra vez") + 5; int xd = x + w; xd -= h; (void)boton(xd, y, h, h, I_GRANDE, 0, g_grande, A_GRANDE, 0, g_grande ? "Volver a los editores" : "Verlo en grande"); xd -= h + 5; (void)boton(xd, y, h, h, g_j.sonido ? I_SON : I_MUDO, 0, 0, A_SONIDO, 0, g_j.sonido ? "Quitar el sonido" : "Poner el sonido");
    y += h + 10; uint32_t a = g_j.primero, b = g_j.ultimo > a ? g_j.ultimo : a + 1; int q = (int)((uint64_t)(g_j.cuadro > a ? g_j.cuadro - a : 0) * (uint32_t)w / (b - a)); if (q > w) q = w;
    rr(x, y + 6, w, 6, 3, K_CAJA); if (g_j.jugando) { rr(x, y + 6, q, 6, 3, g_j.repite ? K_AZUL : K_ACC); rr(x + q - 7, y + 2, 14, 14, 7, g_j.repite ? K_AZUL : K_ACC); zona(x - 6, y - 4, w + 12, 28, A_TIEMPO, 0); if (bajo(A_TIEMPO, 0)) g_ayuda = "Arrastra para volver atr\303\241s: hasta un minuto"; }
    g_rtiempo.x = x; g_rtiempo.y = y; g_rtiempo.w = w; g_rtiempo.h = 20;
    if (g_j.jugando) { char t[40]; t[0] = 0; if (g_j.cuadro + 6 < g_j.ultimo) { cat(t, "-", sizeof t); segundos(t, sizeof t, g_j.ultimo - g_j.cuadro); } else { num(t, sizeof t, g_j.fps); cat(t, " cuadros por segundo", sizeof t); } tx(x, y + 18, 18, t, 11, K_DIM, 0); }
}
static const char *funcion_de(uint32_t pc) { static char o[48]; static uint32_t ult; static uint64_t t0; if (ult == pc && o[0]) return o; if (ahora() - t0 < 150) return o; t0 = ahora(); ult = pc; o[0] = 0; struct fich *f = fi("salida/simbolos.txt"); if (!f) return o; const char *m = 0; for (const char *p = (const char *)f->d; *p; ) { uint32_t v = 0; int k = 0; for (; k < 8 && p[k] > ' '; k++) { int c = p[k]; v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } if (p[k] == ' ' && p[k + 1] == 'p' && v <= pc) { const char *q = salta(p + k + 2); int pt = empieza(q, "_fin_") || (q[0] == '_' && q[1] == 'L' && cifra(q[2])); for (const char *z = q; *z && *z != '\n'; z++) pt |= *z == '.'; if (!pt) m = q; } while (*p && *p != '\n') p++; if (*p) p++; } if (m) { uint32_t k = 0; while (m[k] && m[k] != '\n' && k + 1 < sizeof o) { o[k] = m[k]; k++; } o[k] = 0; } return o; }
static void pinta_der(int x, int y, int w, int h)
{
    rect(x, y, w, h, K_PANEL); rect(x, y, 1, h, K_LINE); int m = 12, jw = w - 2 * m, jh = jw * 3 / 4; pinta_juego_en(x + m, y + m, jw, jh, 0); int yy = y + m + jh + 10; pinta_mandos_(x + m, yy, jw); yy += 88;
    if (g_ia_ver && yy + 150 < y + h) { rect(x + m, yy - 6, jw, 1, K_LINE); pinta_ia(x + m, yy, jw, y + h - yy - 10); return; }   /* SOMA_1418 */
    if (g_vista >= 1 && yy + 100 < y + h) {
        const struct ng_medida *q = &g_j.med; char t[40]; tx(x + m, yy, 20, "LO QUE GASTA DE LA CONSOLA", 11, K_DIM, WF_BOLD); yy += 24; int bw = (jw - 16) / 2;
        t[0] = 0; num(t, sizeof t, q->peor_n); cat(t, " de 96", sizeof t); barrita(x + m, yy, bw, "Sprites en una l\303\255nea", (int)q->peor_n, 96, t, "La l\303\255nea con m\303\241s. A partir de 96, la consola no los pinta");
        t[0] = 0; num(t, sizeof t, q->sprites_max); cat(t, " de 381", sizeof t); barrita(x + m + bw + 16, yy, bw, "En pantalla", (int)q->sprites_max, 381, t, "Tiras de sprites a la vez"); yy += 36;
        int c = (int)((uint64_t)q->cpu_ult * 100 / NGM_CUADRO); t[0] = 0; num(t, sizeof t, c); cat(t, " %", sizeof t); barrita(x + m, yy, bw, "Procesador", c, 100, t, "Lo que tarda cada cuadro. Si llega al 100 %, el juego va m\303\241s despacio");
        t[0] = 0; num(t, sizeof t, q->paletas_max); cat(t, " de 256", sizeof t); barrita(x + m + bw + 16, yy, bw, "Paletas", (int)q->paletas_max, 256, t, "Juegos de 15 colores a la vez"); yy += 42;
    }
    if ((g_vista == 2 || g_desm) && g_j.hay_cpu && yy + 150 < y + h) {
        char t[120]; tx(x + m, yy, 20, "EL PROCESADOR", 11, K_DIM, WF_BOLD); yy += 22; t[0] = 0; cat(t, "PC ", sizeof t); hex(t, sizeof t, g_j.pc, 6); cat(t, "  ", sizeof t); cat(t, funcion_de(g_j.pc), sizeof t); txc(x + m, yy, jw, 18, t, 12, K_TXT, WF_FAM_MONO); yy += 20;
        for (int i = 0; i < 8; i += 2) { t[0] = 0; for (int k = 0; k < 2; k++) { cat(t, k ? "  D" : "D", sizeof t); num(t, sizeof t, i + k); cat(t, " ", sizeof t); hex(t, sizeof t, g_j.d[i + k], 8); } tx(x + m, yy, 16, t, 11, K_DIM, 0); t[0] = 0; for (int k = 0; k < 2; k++) { cat(t, k ? "  A" : "A", sizeof t); num(t, sizeof t, i + k); cat(t, " ", sizeof t); hex(t, sizeof t, g_j.a[i + k], 6); } tx(x + m + jw * 11 / 20, yy, 16, t, 11, K_DIM, 0); yy += 17; }
        yy += 8;
    }
    if (yy + 60 < y + h && !g_nerr) { char ge[16]; int lu = g_foco_juego && dt("proyecto.txt", "genero", ge, sizeof ge) && igual(ge, "lucha"); const char *t = lu ? "Flechas: mover  \302\267  A, S, D y Q: los botones A, B, C y D. Hacia atr\303\241s te cubres. Esc: volver a los editores." : g_foco_juego ? "Flechas: mover  \302\267  A: saltar  \302\267  S: disparar  \302\267  Intro: Start. Esc: volver a los editores." : g_sala ? "Aqu\303\255 suena lo que tocas en los editores, con el sonido de la consola. Para volver al juego, pulsa Jugar." : "Pulsa en la imagen para jugar. Lo que cambies se ve en la partida, sin empezar de nuevo."; (void)parrafo(x + m, yy, jw, 18, t, 12, K_DIM, 3); }
}

/* ---------------------------------------------------------------- en medio */
static int g_cx, g_cy, g_zoom = 8, g_txt_desp;                            /* el nivel: donde se mira y a que tamano (en cuartos) */
#include "neo_est_map.inc"
static void ed_cambia_dib(void); static void ed_cambia_son(void);
static void ed_cambia(void) { g_cx = g_cy = 0; g_txt_desp = 0; g_zauto = 1; g_osel = -1; g_cur = 0; g_traz = 0; g_capa = 0; ed_cambia_dib(); ed_cambia_son(); }
static void pinta_texto_largo(int x, int y, int w, int h, const char *t)
{
    corta(x, y, w, h); int l = 0, yy = y - g_txt_desp; for (const char *p = t; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (yy > y - 22 && yy < y + h) txn(x, yy, 20, p, (uint32_t)(e - p), 13, *p == ' ' ? 0x00B9C3D4u : K_TXT, 0); yy += 20; l++; p = *e ? e + 1 : e; }
    corta_no(); int tot = l * 20 + 20; if (g_txt_desp > tot - h) g_txt_desp = tot - h;
    if (g_txt_desp < 0) g_txt_desp = 0;
}
static int pinta_lista(int x, int y, int w, int h);
static void pinta_curso(int x, int y, int w, int h);
static void pinta_resumen(int x, int y, int w, int h, int cart)
{
    int yy = y + 6;
    if (!cart && g_desm) {                                                 /* SOMA_1434_NEOGEO_DESMONTADO */
        static const char *const T[] = { "Cambiar un dibujo", "Saber qui\303\251n hace algo", "Cambiar el programa" };
        static const char *const Q[] = { "Juega, para, y en \302\253Por dentro\302\273, V\303\255deo, pulsa en un personaje y luego en \302\253Dibujar en esta figura\302\273. Lo que dibujes sale en el juego, sin parar la partida.",
            "En \302\253Por dentro\302\273 est\303\241n las variables que usa el programa, con lo que valen ahora. Con el ojo, el juego se para en cuanto cambie una, en la l\303\255nea que la cambia.",
            "En PROGRAMA est\303\241 en ensamblador. Puedes poner nombre a una rutina (cambia su L_ en todos los sitios) y a una variable: vidas equ $100234. Si quitas o pones instrucciones, lo de detr\303\241s se mueve." };
        int cw = (w - 24) / 3; for (int i = 0; i < 3; i++) { int px = x + i * (cw + 12); rr(px, yy, cw, 206, 10, K_CAJA); txc(px + 14, yy + 10, cw - 28, 24, T[i], 14, K_ACC, WF_BOLD); (void)parrafo(px + 14, yy + 38, cw - 28, 19, Q[i], 13, 0x00C3CBDAu, 8); }
        yy += 220; struct fich *f = fi("juego.txt"); if (f && y + h - yy > 60) pinta_texto_largo(x, yy, w, y + h - yy, (const char *)f->d);
    } else if (!cart) {
        static const char *const Q[] = { "Niveles", "Personajes", "Canciones", "Efectos" }; int v[4] = { g_lni.k, g_lpe.k, g_lca.k, g_lef.k }, cw = (w - 36) / 4; for (int i = 0; i < 4; i++) { char t[12]; t[0] = 0; num(t, sizeof t, v[i]); rr(x + i * (cw + 12), yy, cw, 66, 10, K_CAJA); tx(x + i * (cw + 12) + 14, yy + 6, 34, t, 24, K_ACC, WF_BOLD); tx(x + i * (cw + 12) + 14, yy + 38, 20, Q[i], 13, K_DIM, 0); }
        yy += 82; pinta_curso(x, yy, w, y + h - yy);
    } else {
        int bw = boton(x, yy, 0, 36, I_CART, "Exportar el cartucho", 2, A_EXPORTA, 0, "Lo monta sin nada de pruebas y guarda juego.neo y un archivo por chip"); (void)boton(x + bw + 10, yy, 0, 36, I_ABAJO, "Abrir su carpeta", 0, A_ABRE_CARPETA, 0, "En Archivos"); yy += 50;
        yy += pinta_lista(x, yy, w, y + h - yy) + 10;
        struct fich *f = fi("salida/informe.txt"); if (f) pinta_texto_largo(x, yy, w, y + h - yy, (const char *)f->d); else (void)parrafo(x, yy, w, 20, "Aqu\303\255 sale lo que ocupa cada cosa cuando se monta el juego.", 14, K_DIM, 2);
    }
}
#include "neo_est_ani.inc"
#include "neo_est_gol.inc"
#include "neo_est_pix.inc"
#include "neo_est_son.inc"
#include "neo_est_sac.inc"
#include "neo_est_gra.inc"
#include "neo_est_mar.inc"                                              /* SOMA_1443_NEOGEO_MARCADOR */
#include "neo_est_mid.inc"                                              /* SOMA_1431_NEOGEO_MIDI */
#include "neo_est_his.inc"
#include "neo_est_pru.inc"
#include "neo_est_lis.inc"
#include "neo_est_ia.inc"
#include "neo_est_dep.inc"
#include "neo_est_cop.inc"
#include "neo_est_idx.inc"
#include "neo_est_bus.inc"
#include "neo_est_sug.inc"
static void pinta_errores(int x, int y, int w, int n)
{
    rr(x, y, w, 34 + n * 24, 10, 0x003A1620u); ico(x + 12, y + 9, 18, I_AVISO, K_ERR); tx(x + 38, y + 5, 26, g_nerr == 1 ? "Hay una cosa que arreglar" : "Hay cosas que arreglar", 14, K_TXT, WF_BOLD); { int q = tw("Que lo arregle la IA", 12, 0) + 40; if (!g_desm) (void)boton(x + w - 42 - q, y + 5, q, 26, I_IA, "Que lo arregle la IA", 0, A_IA, 11, "Se lo pide al ayudante, y te ense\303\261a el cambio antes de hacerlo"); }
    ico(x + w - 28, y + 10, 16, I_CIERRA, K_DIM); zona(x + w - 36, y, 36, 34, A_ERR_CIERRA, 0);
    for (int i = 0; i < n; i++) { int b = bajo(A_ERROR, i); txc(x + 38, y + 30 + i * 24, w - 50, 24, g_err_t[i], 13, b ? K_ACC : 0x00F3C6CDu, 0); zona(x, y + 30 + i * 24, w, 24, A_ERROR, i); if (b) g_ayuda = "Ir a ese sitio"; }
}
static void pinta_centro(int x, int y, int w, int h)
{
    int p[8]; const char *t[8]; int n = pestanas(g_sel.tipo, p, t), m = 16; rect(x, y, w, h, K_WIN); int xx = x + m; char ti[60]; cpy(ti, g_sel.n, sizeof ti); int an = tw(ti, 17, WF_BOLD); if (an > w / 3) an = w / 3; txc(xx, y + 8, an + 2, 34, ti, 17, K_TXT, WF_BOLD); xx += an + 18;
    if (n > 1) for (int i = 0; i < n; i++) { int on = p[i] == g_pest, q = tw(t[i], 13, on ? WF_BOLD : 0) + 22; tx(xx + 11, y + 8, 34, t[i], 13, on ? K_TXT : bajo(A_PEST, p[i]) ? 0x00C3CBDAu : K_DIM, on ? WF_BOLD : 0); if (on) rr(xx + 8, y + 40, q - 16, 3, 1, K_ACC); zona(xx, y + 6, q, 38, A_PEST, p[i]); xx += q; }
    int xd = x + w - m, bh = 30; if (!g_desm && g_sel.tipo != N_JUEGO && g_sel.tipo != N_EFECTOS && g_sel.tipo != N_INSTR && g_sel.tipo != N_TEXTOS && g_sel.tipo != N_CRED && !(g_sel.tipo == N_COD && g_sel.i >= 100)) {
        xd -= bh; (void)boton(xd, y + 10, bh, bh, I_BORRA, 0, 0, A_BORRA, 0, "Quitarlo del juego"); xd -= bh + 5; (void)boton(xd, y + 10, bh, bh, I_COPIA, 0, 0, A_COPIA, 0, "Hacer otro igual"); xd -= bh + 5; (void)boton(xd, y + 10, bh, bh, I_LAPIZ, 0, 0, A_RENOM, 0, "Cambiarle el nombre");
        if (g_sel.tipo == N_NIVEL) { xd -= bh + 5; (void)boton(xd, y + 10, bh, bh, I_ABAJO, 0, g_sel.i + 1 < g_lni.k ? 0 : -1, A_BAJA_N, 0, "Que vaya despu\303\251s"); xd -= bh + 5; (void)boton(xd, y + 10, bh, bh, I_ARRIBA, 0, g_sel.i > 0 ? 0 : -1, A_SUBE, 0, "Que vaya antes"); }
    }
    int cy = y + 52, ch = h - 52, ne = g_nerr > 5 ? 5 : g_nerr; if (ne) { int eh = 34 + ne * 24 + 10; pinta_errores(x + m, y + h - eh, w - 2 * m, ne); ch -= eh + 6; }
    if (g_sel.tipo == N_NADA || ch < 40) return;
    switch (g_pest) {
    case PE_TEXTO: case PE_GEN: { int de = g_pest == PE_TEXTO && (g_vista == 2 || g_desm) && g_sel.tipo == N_COD ? 34 : 0; ch -= de; int bu = g_pest == PE_TEXTO ? bus_alto(ch) : 0; ch -= bu; ce_render(x, cy, w, ch, !g_foco_juego && !g_dlg.si); if (bu) pinta_bus(x, cy + ch, w, bu); if (bu && de) { g_red.x = x; g_red.y = cy; g_red.w = w; g_red.h = ch; pinta_dep_linea(x, cy + ch + bu, w); break; } if (de) pinta_dep_linea(x, cy + ch, w); }   /* SOMA_1419 */
        g_red.x = x; g_red.y = cy; g_red.w = w; g_red.h = ch; break;
    case PE_VER: case PE_CART: pinta_resumen(x + m, cy, w - 2 * m, ch - 8, g_pest == PE_CART); break;
    case PE_ANIM: case PE_GOL: pinta_animaciones(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_MAPA: pinta_mapa(x, cy, w, ch); break;
    case PE_DIB: pinta_dibujo(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_SON: if (g_sel.tipo == N_CANCION) pinta_cancion(x + m, cy, w - 2 * m, ch - 8); else if (g_sel.tipo == N_EFECTOS) pinta_efectos(x + m, cy, w - 2 * m, ch - 8); else pinta_instrumentos(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_COP: pinta_copias(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_DEP: pinta_dentro(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_MARCA: pinta_marca(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_PRU: pinta_pruebas(x + m, cy, w - 2 * m, ch - 8); break;
    case PE_HIS: if (g_sel.tipo == N_ESCENA) pinta_escena_ed(x + m, cy, w - 2 * m, ch - 8); else if (g_sel.tipo == N_TEXTOS) pinta_textos(x + m, cy, w - 2 * m, ch - 8); else pinta_creditos(x + m, cy, w - 2 * m, ch - 8); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- encima de todo */
static void pinta_pop(void)
{
    int fh = 28, max = (g_h - 60) / fh, n = g_pop.n < max ? g_pop.n : max, h = n * fh + 10; if (g_pop.desp > g_pop.n - n) g_pop.desp = g_pop.n - n;
    if (g_pop.desp < 0) g_pop.desp = 0;
    if (g_pop.y + h > g_y + g_h - 8) g_pop.y = g_y + g_h - 8 - h;
    if (g_pop.x + g_pop.w > g_x + g_w - 8) g_pop.x = g_x + g_w - 8 - g_pop.w;
    zona(g_x, g_y, g_w, g_h, A_POP_CIERRA, 0); rr(g_pop.x - 1, g_pop.y - 1, g_pop.w + 2, h + 2, 10, 0x003A475Fu); rr(g_pop.x, g_pop.y, g_pop.w, h, 9, 0x00182133u);
    for (int i = 0; i < n; i++) { int k = i + g_pop.desp, y = g_pop.y + 5 + i * fh, b = bajo(A_POP, k); if (b) rr(g_pop.x + 4, y, g_pop.w - 8, fh, 6, K_CAJA2); char t[48]; cpy(t, g_pop.it[k], sizeof t); const char *d = 0; for (char *q = t; *q; q++) if (*q == '|') { *q = 0; d = q + 1; break; } tx(g_pop.x + 14, y, fh, t, 13, b ? K_ACC : K_TXT, 0); if (d) { int a = tw(t, 13, 0); txc(g_pop.x + 26 + a, y, g_pop.w - a - 36, fh, d, 12, K_DIM, 0); } zona(g_pop.x, y, g_pop.w, fh, A_POP, k); }
}
static void pinta_dlg(void)
{
    int w = 440, h = g_dlg.campo ? 196 : 176, x = g_x + (g_w - w) / 2, y = g_y + (g_h - h) / 3; fb_fill_rect_alpha(g_x, g_y, g_w, g_h, 0x90060A12u); zona(g_x, g_y, g_w, g_h, A_DLG_NADA, 0);
    rr(x - 1, y - 1, w + 2, h + 2, 14, 0x003A475Fu); rr(x, y, w, h, 13, 0x00182133u); txc(x + 22, y + 16, w - 44, 28, g_dlg.tit, 17, K_TXT, WF_BOLD); (void)parrafo(x + 22, y + 50, w - 44, 20, g_dlg.txt, 13, K_DIM, g_dlg.campo ? 2 : 3);
    if (g_dlg.campo) tf_render(&g_dtf, x + 22, y + 94, w - 44, 34, 1, "", K_TXT);
    int bw = tw(g_dlg.ok, 13, WF_BOLD) + 40; (void)boton(x + w - 22 - bw, y + h - 52, bw, 34, 0, g_dlg.ok, 2, A_DLG_OK, 0, 0); (void)boton(x + w - 32 - bw - 100, y + h - 52, 100, 34, 0, "Cancelar", 0, A_DLG_NO, 0, 0);
}
static void busca_bajo(void)                                              /* que hay bajo el raton, con lo de la vez anterior */
{
    int a = 0, v = 0; if (g_foco_z >= 0 && g_foco_z < g_nz) { a = g_z[g_foco_z].a; v = g_z[g_foco_z].v; }
    else for (int i = g_nz - 1; i >= 0; i--) if (g_mx >= g_z[i].x && g_my >= g_z[i].y && g_mx < g_z[i].x + g_z[i].w && g_my < g_z[i].y + g_z[i].h) { a = g_z[i].a; v = g_z[i].v; break; }
    if (a != g_bajo_a || v != g_bajo_v) { g_bajo_a = a; g_bajo_v = v; g_ver++; }
}
static uint32_t g_pint_ver; static int g_pint[5];                          /* lo ultimo que se pinto entero: para repintar solo el juego */
static int est_render_rapido(int x, int y, int w, int h, int32_t *o)
{
    if (!hay_proy() || g_pint_ver != g_ver || g_pint[0] != x || g_pint[1] != y || g_pint[2] != w || g_pint[3] != h || g_pop.si || g_dlg.si || selector_activo(&g_selc) || g_foco_z >= 0 || !g_rjuego.w || !g_pint[4]) return 0;
    nj_estado(&g_j); if (!g_j.jugando || g_j.pausa || g_j.repite) return 0;
    int r[4]; if (!nj_pinta(g_rjuego.x + 2, g_rjuego.y + 2, g_rjuego.w - 4, g_rjuego.h - 4, r)) return 0;
    o[0] = g_rjuego.x; o[1] = g_rjuego.y; o[2] = g_rjuego.w; o[3] = g_rjuego.h; return 1;
}
static void est_render(uint32_t x_, uint32_t y_, uint32_t w_, uint32_t h_, int focused)
{
    neo_est_init(); (void)focused; int x = (int)x_, y = (int)y_, w = (int)w_, h = (int)h_; g_x = x; g_y = y; g_w = w; g_h = h; nj_estado(&g_j); if (g_arbol_mal && hay_proy()) arbol();
    const char *ay = g_ayuda; g_nz = 0; g_nbar = 0; g_ncam = 0; g_corte.w = 0; g_ayuda = 0; g_rcen.w = g_rizq.w = g_rder.w = g_rins.w = g_rjuego.w = g_red.w = g_rha.w = g_rtiempo.w = g_rmini.w = g_rpal.w = g_rlien.w = g_rtira.w = g_ravis.w = g_rgrid.w = g_rroll.w = g_renv.w = 0;
    if (!hay_proy()) { rect(x, y, w, h, K_WIN); pinta_inicio(x, y, w, h); if (g_msg[0]) { int a = tw(g_msg, 14, 0) + 40; if (a > w - 40) a = w - 40; rr(x + (w - a) / 2, y + h - 54, a, 36, 10, g_msg_mal ? 0x004A1A26u : K_CAJA2); txcen(x + (w - a) / 2 + 10, y + h - 54, a - 20, 36, g_msg, 14, K_TXT, 0); } }
    else {
        int cy = y + ALTO_BAR, ch = h - ALTO_BAR;
        if (g_grande) { rect(x, cy, w, ch, 0x00070A12u); int jh = ch - 104, jw = jh * 4 / 3; if (jw > w - 40) { jw = w - 40; jh = jw * 3 / 4; } pinta_juego_en(x + (w - jw) / 2, cy + 10, jw, jh, 1); int mw = jw > 520 ? 520 : jw; pinta_mandos_(x + (w - mw) / 2, cy + 18 + jh, mw); }
        else {
            int iz = w < 1200 ? 190 : 224, de = w * 29 / 100; if (de < 300) de = 300;
            if (de > 480) de = 480;
            if (g_pest == PE_TEXTO || g_pest == PE_GEN) de = de * 85 / 100;
            int cw = w - iz - de, ih = ins_celdas(0, 0, cw - 32, 0); g_rizq.x = x; g_rizq.y = cy; g_rizq.w = iz; g_rizq.h = ch; g_rcen.x = x + iz; g_rcen.y = cy; g_rcen.w = cw; g_rcen.h = ch; g_rder.x = x + iz + cw; g_rder.y = cy; g_rder.w = de; g_rder.h = ch;
            if (g_pest == PE_TEXTO || g_pest == PE_GEN || g_pest == PE_DIB || g_pest == PE_PRU || g_pest == PE_CART || g_pest == PE_DEP || g_pest == PE_COP || g_pest == PE_MARCA) ih = 0;
            if (ih > ch / 2) ih = ch / 2 / CEL_H * CEL_H;
            if (g_pest == PE_GOL && ih > 4 * CEL_H) ih = 4 * CEL_H;           /* SOMA_1437_NEOGEO_GOLPES: que se vea grande el dibujo; lo demas, con la rueda */
            int ch1 = ih ? ch - ih - 20 : ch; pinta_centro(x + iz, cy, cw, ch1);
            if (ih) { int iy = cy + ch1; rect(x + iz, iy, cw, ih + 20, K_PANEL); rect(x + iz, iy, cw, 1, K_LINE); g_rins.x = x + iz; g_rins.y = iy; g_rins.w = cw; g_rins.h = ih + 20; corta(x + iz, iy + 1, cw, ih + 19); int real = ins_celdas(0, 0, cw - 32, 0); if (g_ins_desp > real - ih) g_ins_desp = real - ih; if (g_ins_desp < 0) g_ins_desp = 0; (void)ins_celdas(x + iz + 16, iy + 12 - g_ins_desp, cw - 32, 1); corta_no(); if (real > ih) { int t = ih * ih / real; rr(x + iz + cw - 7, iy + 10 + g_ins_desp * ih / real, 3, t, 1, 0x003A475Fu); } }
            pinta_izq(x, cy, iz, ch); pinta_der(x + iz + cw, cy, de, ch);
        }
        if (!g_ayuda && (bajo(A_NODO, g_bajo_v) || g_grande)) g_ayuda = 0;
        if (!g_ayuda && ay && 0) g_ayuda = ay;
        pinta_barra(x, y, w);
    }
    if (hay_proy() && !g_grande) pinta_sug();                             /* SOMA_1440_NEOGEO_SUGIERE */
    g_pint_ver = g_ver; g_pint[0] = x; g_pint[1] = y; g_pint[2] = w; g_pint[3] = h; g_pint[4] = g_j.jugando;
    g_nz_pop = g_nz; if (g_pop.si) pinta_pop(); if (g_dlg.si) pinta_dlg(); if (selector_activo(&g_selc)) selector_dibuja(&g_selc, x, y, w, h, g_mx, g_my);
    if (g_foco_z >= g_nz) g_foco_z = -1;
    if (g_foco_z >= 0) { struct zona *z = &g_z[g_foco_z]; borde(z->x - 2, z->y - 2, z->w + 4, z->h + 4, 8, K_AZUL); borde(z->x - 3, z->y - 3, z->w + 6, z->h + 6, 9, K_AZUL); }
}
