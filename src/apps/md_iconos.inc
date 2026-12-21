/* SOMA_722_ICONOS: los iconos vectoriales de Consolas (lo incluye md_app.c).
 * Trazos suavizados (fb_line_aa) sobre una rejilla de 24 x 24 que se escala al tamano pedido, al estilo de los iconos de linea
 * (Lucide): grosor 2/24 del icono, puntas redondas, sin rellenos salvo los puntos. Sin imagenes ni tablas grandes: cada icono son
 * unas pocas lineas y arcos, nitidos a cualquier tamano y con el color del tema. Los botones de icono llevan su nombre en un
 * globo al pasar el raton (iboton y g_tip). */
enum { I_BIBLIO, I_PLAY, I_PAUSA, I_REINICIA, I_GUARDA, I_CARGA, I_MENOS, I_MAS, I_GLOBO, I_IMAGEN, I_AJUSTA, I_PIXEL, I_SONIDO, I_MUDO,
       I_MANDO, I_TECLADO, I_CARPETA, I_BUSCA, I_BAJA, I_FOTO, I_ATRAS, I_ADELANTE, I_ESTRELLA, I_CERRAR, I_FILTRO, I_ORDEN, I_ETIQUETA,
       I_ABRIR, I_ORDENA, I_CHIP, I_BOT3, I_BOT6, I_CREA, I_DECO, I_VISTO, I_CAJA_FIS, I_COLECCION, I_COMPLETA, I_N };   /* SOMA_931: I_COMPLETA, pantalla completa (dos flechas a las esquinas) */   /* SOMA_835: I_CAJA_FIS, un cartucho; SOMA_853: I_COLECCION, tu coleccion (dos cajas) */
/* coseno y seno de 0, 15, 30... 345 grados, por 1000 */
static const int16_t ICO_COS[24] = { 1000, 966, 866, 707, 500, 259, 0, -259, -500, -707, -866, -966, -1000, -966, -866, -707, -500, -259, 0, 259, 500, 707, 866, 966 };
static int g_ico_x, g_ico_y, g_ico_s, g_ico_w; static uint32_t g_ico_c;
static int32_t ico_px(int u) { return (int32_t)g_ico_x * 16 + (int32_t)u * g_ico_s * 16 / 240; }   /* u en decimas de la rejilla */
static int32_t ico_py(int v) { return (int32_t)g_ico_y * 16 + (int32_t)v * g_ico_s * 16 / 240; }
static void L(int u0, int v0, int u1, int v1) { fb_line_aa(ico_px(u0 * 10), ico_py(v0 * 10), ico_px(u1 * 10), ico_py(v1 * 10), g_ico_w, g_ico_c); }
static void Ld(int u0, int v0, int u1, int v1) { fb_line_aa(ico_px(u0), ico_py(v0), ico_px(u1), ico_py(v1), g_ico_w, g_ico_c); }   /* en decimas */
static void poli(const int8_t *p, int n, int cerrada) { for (int i = 0; i + 1 < n; i++) L(p[i * 2], p[i * 2 + 1], p[i * 2 + 2], p[i * 2 + 3]); if (cerrada) L(p[n * 2 - 2], p[n * 2 - 1], p[0], p[1]); }
/* arco de centro (cu, cv) y radio r (en decimas), de a0 a a1 (en pasos de 15 grados, 0 = derecha, crece en el sentido del reloj) */
static void arco(int cu, int cv, int r, int a0, int a1)
{
    for (int a = a0; a < a1; a++) {
        int i = ((a % 24) + 24) % 24, j = ((a + 1) % 24 + 24) % 24;
        Ld(cu + ICO_COS[i] * r / 1000, cv + ICO_COS[(i + 18) % 24] * r / 1000, cu + ICO_COS[j] * r / 1000, cv + ICO_COS[(j + 18) % 24] * r / 1000);
    }
}
static void punto(int u, int v, int r) { fb_fill_circle((g_ico_x * 240 + u * 10 * g_ico_s) / 240, (g_ico_y * 240 + v * 10 * g_ico_s) / 240, r * g_ico_s / 24 > 1 ? r * g_ico_s / 24 : 1, g_ico_c & 0xFFFFFF); }
static void caja(int u, int v, int w, int h)                             /* rectangulo con esquinas redondeadas (trazo) */
{
    int r = 2;
    L(u + r, v, u + w - r, v); L(u + w, v + r, u + w, v + h - r); L(u + w - r, v + h, u + r, v + h); L(u, v + h - r, u, v + r);
    arco((u + r) * 10, (v + r) * 10, r * 10, 12, 18); arco((u + w - r) * 10, (v + r) * 10, r * 10, 18, 24);
    arco((u + w - r) * 10, (v + h - r) * 10, r * 10, 0, 6); arco((u + r) * 10, (v + h - r) * 10, r * 10, 6, 12);
}
static void icono(int ico, int x, int y, int s, uint32_t col)
{
    if (pp_fuera(x - 8, y - 8, 2 * s + 16, 2 * s + 16)) return;           /* SOMA_802_JUEGOTECA_PARCIAL */
    g_ico_x = x; g_ico_y = y; g_ico_s = s; g_ico_c = 0xFF000000u | (col & 0xFFFFFF); g_ico_w = s * 16 / 12 < 16 ? 16 : s * 16 / 12;
    switch (ico) {
    case I_BIBLIO: caja(3, 3, 7, 7); caja(14, 3, 7, 7); caja(3, 14, 7, 7); caja(14, 14, 7, 7); break;
    case I_PLAY: { static const int8_t P[] = { 7, 4, 19, 12, 7, 20 }; poli(P, 3, 1); break; }
    case I_PAUSA: fb_fill_rrect_aa(x + 6 * s / 24, y + 4 * s / 24, 4 * s / 24 > 2 ? 4 * s / 24 : 2, 16 * s / 24, 1, g_ico_c); fb_fill_rrect_aa(x + 14 * s / 24, y + 4 * s / 24, 4 * s / 24 > 2 ? 4 * s / 24 : 2, 16 * s / 24, 1, g_ico_c); break;
    case I_REINICIA: arco(120, 120, 85, 8, 26); L(4, 4, 4, 9); L(4, 9, 9, 9); break;       /* la flecha que vuelve al principio */
    case I_GUARDA: { caja(3, 3, 18, 18); static const int8_t P[] = { 7, 3, 7, 8, 15, 8, 15, 3 }; poli(P, 4, 0); caja(7, 13, 10, 8); break; }
    case I_CARGA: { static const int8_t P[] = { 3, 6, 3, 19, 21, 19, 21, 8, 12, 8, 10, 6 }; poli(P, 6, 1); L(12, 17, 12, 11); L(9, 14, 12, 11); L(15, 14, 12, 11); break; }
    case I_MENOS: L(5, 12, 19, 12); break;
    case I_MAS: L(5, 12, 19, 12); L(12, 5, 12, 19); break;
    case I_GLOBO: arco(120, 120, 95, 0, 24); L(3, 12, 21, 12); Ld(120, 25, 120, 215);
                  { /* los meridianos: dos arcos */ int r = 95; for (int a = 18; a < 30; a++) { int i = a % 24, j = (a + 1) % 24;
                        Ld(120 + ICO_COS[i] * 45 / 1000, 120 + ICO_COS[(i + 18) % 24] * r / 1000, 120 + ICO_COS[j] * 45 / 1000, 120 + ICO_COS[(j + 18) % 24] * r / 1000);
                        Ld(120 - ICO_COS[i] * 45 / 1000, 120 + ICO_COS[(i + 18) % 24] * r / 1000, 120 - ICO_COS[j] * 45 / 1000, 120 + ICO_COS[(j + 18) % 24] * r / 1000); } }
                  break;
    case I_IMAGEN: caja(2, 4, 20, 13); L(8, 21, 16, 21); L(12, 17, 12, 21); L(6, 13, 10, 9); L(10, 9, 13, 12); L(13, 12, 15, 10); L(15, 10, 18, 13); break;
    case I_AJUSTA: { static const int8_t A[] = { 3, 8, 3, 3, 8, 3 }, B[] = { 16, 3, 21, 3, 21, 8 }, C[] = { 21, 16, 21, 21, 16, 21 }, D[] = { 8, 21, 3, 21, 3, 16 };
                     poli(A, 3, 0); poli(B, 3, 0); poli(C, 3, 0); poli(D, 3, 0); break; }
    case I_COMPLETA: { static const int8_t A[] = { 14, 3, 21, 3, 21, 10 }, B[] = { 10, 21, 3, 21, 3, 14 };   /* SOMA_931_CONSOLAS_COMPLETA */
                       poli(A, 3, 0); poli(B, 3, 0); L(21, 3, 14, 10); L(3, 21, 10, 14); break; }
    case I_PIXEL: for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if ((i + j) % 2 == 0) caja(3 + i * 6, 3 + j * 6, 5, 5); break;
    case I_SONIDO: case I_MUDO: { static const int8_t P[] = { 11, 5, 6, 9, 2, 9, 2, 15, 6, 15, 11, 19 }; poli(P, 6, 1);
                     if (ico == I_SONIDO) { arco(110, 120, 50, 21, 27); arco(110, 120, 90, 21, 27); } else { L(16, 9, 22, 15); L(22, 9, 16, 15); } break; }
    case I_MANDO: { static const int8_t P[] = { 6, 6, 18, 6, 21, 9, 23, 17, 21, 19, 17, 18, 15, 15, 9, 15, 7, 18, 3, 19, 1, 17, 3, 9 }; poli(P, 12, 1);
                    L(6, 10, 10, 10); L(8, 8, 8, 12); punto(16, 9, 1); punto(18, 11, 1); break; }
    case I_TECLADO: caja(2, 6, 20, 12); for (int i = 0; i < 5; i++) punto(6 + i * 3, 10, 1); L(7, 14, 17, 14); break;
    case I_CARPETA: { static const int8_t P[] = { 3, 6, 3, 19, 21, 19, 21, 8, 12, 8, 10, 6 }; poli(P, 6, 1); break; }
    case I_BUSCA: arco(110, 110, 70, 0, 24); L(16, 16, 21, 21); break;
    case I_BAJA: L(12, 3, 12, 15); L(7, 10, 12, 15); L(17, 10, 12, 15); L(4, 20, 20, 20); break;
    case I_FOTO: caja(3, 3, 18, 18); arco(90, 90, 20, 0, 24); L(21, 15, 16, 10); L(16, 10, 5, 21); break;
    case I_ATRAS: L(15, 18, 9, 12); L(9, 12, 15, 6); break;
    case I_ADELANTE: L(9, 18, 15, 12); L(15, 12, 9, 6); break;
    case I_ESTRELLA: { static const int8_t P[] = { 12, 2, 15, 9, 22, 9, 16, 14, 18, 21, 12, 17, 6, 21, 8, 14, 2, 9, 9, 9 }; poli(P, 10, 1); break; }
    case I_CERRAR: L(6, 6, 18, 18); L(18, 6, 6, 18); break;
    case I_FILTRO: { static const int8_t P[] = { 3, 4, 21, 4, 14, 12, 14, 20, 10, 18, 10, 12 }; poli(P, 6, 1); break; }
    case I_ORDEN: L(7, 4, 7, 20); L(4, 17, 7, 20); L(10, 17, 7, 20); L(17, 20, 17, 4); L(14, 7, 17, 4); L(20, 7, 17, 4); break;
    case I_ETIQUETA: { static const int8_t P[] = { 3, 3, 12, 3, 21, 12, 12, 21, 3, 12 }; poli(P, 5, 1); punto(8, 8, 1); break; }
    case I_ABRIR: { static const int8_t P[] = { 14, 2, 6, 2, 4, 4, 4, 20, 6, 22, 18, 22, 20, 20, 20, 8 }; poli(P, 8, 0); L(14, 2, 20, 8); L(14, 2, 14, 8); L(14, 8, 20, 8); break; }
    case I_ORDENA: { static const int8_t P[] = { 3, 6, 3, 19, 21, 19, 21, 8, 12, 8, 10, 6 }; poli(P, 6, 1); L(8, 13, 16, 13); L(13, 10, 16, 13); L(13, 16, 16, 13); break; }
    case I_CHIP: caja(6, 6, 12, 12); for (int i = 0; i < 3; i++) { L(9 + i * 3, 2, 9 + i * 3, 6); L(9 + i * 3, 18, 9 + i * 3, 22); L(2, 9 + i * 3, 6, 9 + i * 3); L(18, 9 + i * 3, 22, 9 + i * 3); } break;
    case I_BOT3: arco(50, 150, 25, 0, 24); arco(120, 105, 25, 0, 24); arco(190, 60, 25, 0, 24); break;           /* los botones A B C */
    case I_BOT6: for (int f = 0; f < 2; f++) { arco(50, 90 + f * 70, 22, 0, 24); arco(120, 70 + f * 70, 22, 0, 24); arco(190, 50 + f * 70, 22, 0, 24); } break;   /* X Y Z encima */
    case I_CREA: L(4, 20, 15, 9); L(15, 9, 17, 11); L(17, 11, 6, 22); L(6, 22, 4, 20);                     /* la varita, con chispas */
                 L(18, 2, 18, 6); L(16, 4, 20, 4); L(21, 9, 21, 12); L(20, 10, 22, 10); L(10, 3, 10, 5); L(9, 4, 11, 4); break;
    case I_DECO: caja(3, 3, 7, 7); caja(13, 2, 7, 7); caja(4, 14, 7, 7); caja(14, 13, 7, 7);                   /* SOMA_731: un bloque desmontado */
                 L(11, 11, 12, 12); break;
    case I_VISTO: L(5, 12, 10, 17); L(10, 17, 19, 7); break;                                           /* SOMA_731: hecho */
    case I_COLECCION: caja(3, 6, 12, 15); caja(9, 3, 12, 15); break;   /* SOMA_853_DUPLICADOS: dos cajas, una detras de otra */
    case I_CAJA_FIS: caja(4, 3, 16, 18); caja(7, 6, 10, 8); for (int i = 0; i < 4; i++) L(7 + i * 3, 18, 7 + i * 3, 21); break;   /* SOMA_835_FISICO: un cartucho con su etiqueta */
    default: break;
    }
}
/* el globo con el nombre del boton bajo el raton (g_tip va con g_hit, en md_app.c) */
static const char *tip_bajo(void)
{
    for (int i = g_nh - 1; i >= 0; i--) { const struct hit *t = &g_hit[i]; if (g_tip[i] && g_mx >= t->x && g_mx < t->x + t->w && g_my >= t->y && g_my < t->y + t->h) return g_tip[i]; }
    return 0;
}
/* un boton con icono: solo el icono (texto 0, con su nombre en el globo) o el icono y un texto corto */
static int ibtn(int x, int y, int w, int ico, const char *texto, const char *tip, int on, int val, uint32_t col)
{
    int tt = texto && texto[0];
    if (!w) w = tt ? 18 + 8 + tw(texto, 13, 0) + 24 : 34;
    int encima = g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + 30;
    zs_pon(x, y, w, 30, x, y, w, 30, 0);                                 /* SOMA_802_JUEGOTECA_PARCIAL */
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : encima ? 0xFF1E2A3Fu : 0xFF151E2Eu);
    uint32_t c = col ? col : on ? K_ACC2 : K_TXT;
    if (tt) { int iw = 18 + 7 + tw(texto, 13, 0), ix = x + (w - iw) / 2; icono(ico, ix, y + 6, 18, c); tx(ix + 25, y, 30, texto, 13, c, 0); }
    else icono(ico, x + (w - 18) / 2, y + 6, 18, c);
    if (hit(x, y, w, 30, H_BOTON, val)) g_tip[g_nh - 1] = tip ? tip : texto;
    return w;
}
static void pinta_tip(int wx, int wy, int ww, int wh)
{
    const char *t = tip_bajo();
    if (!t || !t[0]) return;
    int w = tw(t, 12, 0) + 20, h = 26, x = g_mx + 14, y = g_my + 20;
    if (x + w > wx + ww - 4) x = wx + ww - 4 - w;
    if (y + h > wy + wh - 4) y = g_my - h - 8;
    fb_draw_shadow(x, y, w, h, 6, 10, 3, 0x80000000u);
    fb_fill_rrect_aa(x, y, w, h, 6, 0xF0242F44u);
    tx(x + 10, y, h, t, 12, 0x00F1F5F9u, 0);
}
