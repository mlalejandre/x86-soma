/* SOMA_1423_NEOGEO_GENEROS: el puzle y la lucha, jugados por la prueba; y que el motor no se confunde con los nombres de las variables de uno. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static void foto_(const char *n) { const char *d = getenv("FOTO"); if (!d) return; char b[300]; snprintf(b, sizeof b, "%s/%s.ppm", d, n); FILE *f = fopen(b, "wb"); if (!f) return; fprintf(f, "P6 %d %d 255\n", NG_ANCHO, NG_ALTO); for (int i = 0; i < NG_ANCHO * NG_ALTO; i++) { uint32_t c = N->pantalla[i]; fputc((int)(c >> 16 & 255), f); fputc((int)(c >> 8 & 255), f); fputc((int)(c & 255), f); } fclose(f); }
static int monta_(const char *pl) { snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/%s", pl); int x = neo_proy_nuevo(&T_ES, pl, pl, &r_, err_, sizeof err_); if (!x) x = neo_proy_hace(5, &T_ES, &r_, err_, sizeof err_); CK(!x, "%s: %s", pl, err_); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return !x && t_carga(ne); }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b, uint16_t b2) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; N->mandos[1] = b2; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
/* el tablero del puzle: 6 filas de 7 piezas de 6 bytes */
static uint32_t TAB; static int cl(int f, int c) { return f < 0 || c < 0 || f > 5 || c > 6 ? 0 : (int)l_(TAB + (uint32_t)(f * 7 + c) * 6, 1); }
static int G[6][7]; static int g_(int f, int c) { return f < 0 || c < 0 || f > 5 || c > 6 ? 0 : G[f][c]; }
static int linea3(int f, int c) { int k = G[f][c], a = 1, b = 1; for (int i = 1; g_(f, c + i) == k; i++) a++; for (int i = 1; g_(f, c - i) == k; i++) a++; for (int i = 1; g_(f + i, c) == k; i++) b++; for (int i = 1; g_(f - i, c) == k; i++) b++; return a >= 3 || b >= 3; }
static void puzle(void)
{
    if (!monta_("puzle")) return; cua(200, 0, 0); foto_("190_marea"); cua(3, NG_START, 0); cua(120, 0, 0); TAB = sim_("tablero"); uint32_t P = sim_("puntos"), X = sim_("cur_x"), Y = sim_("cur_y"), Q = sim_("queda"), PE = sim_("perdidos"); int jug = 0, malas = 0; uint32_t p0 = 0, pe = l_(PE, 2);
    for (int v = 0; v < 14; v++) {
        for (int i = 0; i < 400; i++) { int quieto = 1; for (int f = 0; f < 6; f++) for (int c = 0; c < 7; c++) { uint32_t d = TAB + (uint32_t)(f * 7 + c) * 6; if (!l_(d, 1) || l_(d + 1, 1) || l_(d + 2, 1) || l_(d + 4, 2)) quieto = 0; } if (quieto && i > 4) break; cua(1, 0, 0); }
        for (int f = 0; f < 6; f++) for (int c = 0; c < 7; c++) { G[f][c] = cl(f, c); malas += G[f][c] < 1 || G[f][c] > 6; }
        for (int f = 0; f < 6; f++) for (int c = 0; c < 7; c++) malas += linea3(f, c);         /* no puede quedar ninguna hecha */
        int bf = -1, bc = 0, bd = 0; for (int f = 0; f < 6 && bf < 0; f++) for (int c = 0; c < 7 && bf < 0; c++) for (int d = 0; d < 2; d++) { int f2 = f + d, c2 = c + 1 - d; if (f2 > 5 || c2 > 6) continue; int t = G[f][c]; G[f][c] = G[f2][c2]; G[f2][c2] = t; if (linea3(f, c) || linea3(f2, c2)) { bf = f; bc = c; bd = d; } t = G[f][c]; G[f][c] = G[f2][c2]; G[f2][c2] = t; if (bf >= 0) break; }
        if (bf < 0) { malas++; break; }
        for (int i = 0; i < 20 && ((int)l_(X, 2) != bc || (int)l_(Y, 2) != bf); i++) { cua(2, (int)l_(X, 2) < bc ? NG_DCHA : (int)l_(X, 2) > bc ? NG_IZQ : (int)l_(Y, 2) < bf ? NG_ABAJO : NG_ARRIBA, 0); cua(3, 0, 0); }
        p0 = l_(P, 4); cua(2, NG_A, 0); cua(2, (uint16_t)(NG_A | (bd ? NG_ABAJO : NG_DCHA)), 0); cua(12, NG_A, 0); if (v == 3) { cua(8, 0, 0); foto_("191_marea"); } cua(80, 0, 0); jug += l_(P, 4) >= p0 + 30;
    }
    CK(!malas, "el tablero siempre esta bien: %d", malas); CK(jug >= 13, "las jugadas dan puntos: %d de 14, %u puntos", jug, l_(P, 4)); CK(l_(PE, 2) - pe < 40, "como mucho, dos o tres cuadros al juntar: %u", l_(PE, 2) - pe); foto_("192_marea");
    int i = 0; uint32_t pu = l_(P, 4); for (; i < 5000 && l_(Q, 2); i++) cua(1, 0, 0); CK(i < 5000 && i > 300, "se acaba el tiempo: %d", i); cua(400, 0, 0); CK(l_(sim_("guardado"), 4) == pu && pu > 400, "el record: %u %u", l_(sim_("guardado"), 4), pu);
}
/* la lucha. struct Luchador: x 0, y 4, vida 16, mira 18, est 19, golpe 21, maquina 25, asaltos 26, fuerza 31 */
static uint32_t LU; static uint32_t lu(int j, int o, int k) { return l_(LU + (uint32_t)(j * 40) + (uint32_t)o, k); }
static void lucha(void)
{
    if (!monta_("lucha")) return; char v[300]; snprintf(v, sizeof v, "%s/salida/variables.txt", t_carp); const char *z = strstr(T(v), "s Luchador "); int tam = z ? atoi(z + 11) : 0; static const struct { const char *n; int o; } C[] = { { "vida", 16 }, { "est", 19 }, { "golpe", 21 }, { "maquina", 25 }, { "asaltos", 26 }, { "fuerza", 31 }, { "ola_v", 36 } }; for (int i = 0; i < 7; i++) { char b[40]; snprintf(b, sizeof b, "c %s %d ", C[i].n, C[i].o); CK(z && strstr(z, b), "%s ha cambiado de sitio", b); } CK(tam == 38 || tam == 40, "mide %d", tam);
    cua(120, 0, 0); foto_("193_duelo"); LU = sim_("quien"); uint32_t H = sim_("habla_"), PE = sim_("perdidos"); cua(3, NG_START, 0);
#define L(j, o, k) l_(LU + (uint32_t)((j) * tam + (o)), k)
    /* contra la maquina: se mueve, pega y se cubre; y si no se hace nada, gana ella */
    for (int i = 0; i < 400 && !l_(H, 1); i++) cua(1, 0, 0); CK(l_(H, 1) && L(1, 25, 1) == 1 && L(0, 16, 2) == 96, "empieza"); uint32_t vis = 0, pe = l_(PE, 2); int t = 0; for (; t < 3700 && l_(H, 1); t++) { cua(1, 0, 0); vis |= 1u << L(1, 19, 1); if (t == 200) foto_("194_duelo"); } CK(L(0, 16, 2) == 0 && t < 3000, "te gana en %d cuadros, vida %u", t, L(0, 16, 2)); CK((vis & 8) && __builtin_popcount(vis) >= 3, "hace cosas distintas: %X", vis); CK(l_(PE, 2) - pe < 3, "perdidos %u", l_(PE, 2) - pe);
    /* llega otro con su Start: de dos en dos, y con los dos mandos */
    for (int i = 0; i < 600 && !l_(H, 1); i++) cua(1, 0, 0); cua(3, 0, NG_START); cua(20, 0, 0); CK(L(1, 25, 1) == 0 && L(0, 26, 1) == 0, "entra el segundo, y se empieza de cero"); for (int i = 0; i < 400 && !l_(H, 1); i++) cua(1, 0, 0);
    int cub = 0, ola_ = 0, gol = 0; uint32_t v1 = 96; for (int g = 0; g < 60 && l_(H, 1); g++) { int x0 = (int16_t)L(0, 0, 2), x1 = (int16_t)L(1, 0, 2), d = x1 - x0; if (d > 58) { cua(6, NG_DCHA, 0); continue; } if (g % 3 == 0) { cua(3, NG_B, NG_DCHA); cua(22, 0, NG_DCHA); cub += L(1, 19, 1) == 5 || L(1, 16, 2) == v1 - 1; v1 = L(1, 16, 2); } else { cua(2, NG_A, 0); cua(16, 0, 0); gol += L(1, 16, 2) < v1; v1 = L(1, 16, 2); } if (L(0, 31, 1) >= 24 && !ola_) { cua(3, NG_IZQ, 0); cua(2, NG_C, 0); cua(14, 0, 0); ola_ = (int16_t)L(0, 36, 2) != 0 || L(0, 19, 1) == 3; foto_("195_ola"); } }
    CK(cub >= 1 && gol >= 3 && ola_, "cubrirse %d, pegar %d, la ola %d", cub, gol, ola_);
    /* hasta el final: el segundo, quieto */
    int g = 0; for (; g < 9000 && L(0, 26, 1) < 2; g++) { int d = (int16_t)L(1, 0, 2) - (int16_t)L(0, 0, 2); uint16_t ha = d > 0 ? NG_DCHA : NG_IZQ; cua(1, (d < 0 ? -d : d) > 56 ? ha : g % 14 < 2 ? NG_A : 0, 0); } CK(g < 9000, "gana dos asaltos: %d", g); cua(120, 0, 0); foto_("196_gana");
}
int main(void)
{
    prepara(); pinta(); foto("189_inicio"); for (int i = 0; i < 7; i++) CK(pulsa(A_PLANT, i) && g_plant == i, "la plantilla %d", i); CK(!neo_proy_plantilla(8) && !strcmp(neo_proy_plantilla(7), "calibra"), "la de calibrar no sale");
    puzle(); lucha();
    /* los nombres de uno no estropean el motor */
    (void)monta_("vacio"); { char r[200]; snprintf(r, sizeof r, "%s/codigo/principal.ns", t_carp); const char *t = "import motor\nmarca: u16 = 7\nfila: u16\ncol: u8\nn: u16 = 3\ni: u16\ns: u16\nx: i16\ny: i16\nk: u32\npaso: u16\nalt: u16\nm: u16\ndef principal():\n    pon_paleta(0, paleta(\"motor/letras.png\"))\n    escribe(2, 2, \"HOLA\")\n    escribe_num(2, 4, 1234, 5)\n    while True:\n        n += 1\n        marca = 7\n        fila = n\n        espera_cuadro()\n"; vfs_write(r, t, (int)strlen(t)); int e = neo_proy_hace(5, &T_ES, &r_, err_, sizeof err_); CK(!e, "%s", err_); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); if (!e && t_carga(ne)) { cua(150, 0, 0); CK(l_(sim_("marca"), 2) == 7 && l_(sim_("n"), 2) > 20, "marca %u, n %u", l_(sim_("marca"), 2), l_(sim_("n"), 2)); CK((N->vram[0x7000 + 2 + 2 + 2 * 32] & 255) == 'H' && (N->vram[0x7000 + 2 + 4 + 6 * 32] & 255) == '4', "y escribe"); } }
    printf("%s Neo Geo, los generos (1423): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
