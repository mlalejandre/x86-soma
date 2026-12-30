/* SOMA_1320_FOTOS (incluido en web_layout.c): fotos a otro tamano. Hasta ahora, al agrandar (y al encoger a menos de la mitad) cada punto se cogia del mas cercano: escalones en
 * las letras y en los bordes, y lineas finas que desaparecian. Ahora, como Chrome: al agrandar, entre los dos vecinos de cada eje; al encoger, la media de lo que tapa cada punto.
 * Primero a lo ancho, fila a fila (cada fila del original se hace una sola vez: hay sitio para las ultimas), y luego a lo alto. Los cuatro componentes van en una palabra de 64 bits,
 * en huecos de 16: una multiplicacion por muestra. La transparencia va premultiplicada, para que el color de lo transparente no se cuele. image-rendering: pixelated: el mas cercano. */
#define EK 4                                                             /* muestras por eje, como mucho */
#define EL64 0x00FF00FF00FF00FFull
struct eeje { int32_t *s; uint16_t *p; int k; };                         /* k muestras por punto: cual y con que peso (suman 256) */
static int eeje_haz(struct eeje *E, int de, int a, int x0, int n, int cerca)
{
    const int k = cerca || de == a ? 1 : de < a ? 2 : de > 2 * a ? 4 : 3;
    E->k = k; E->s = (int32_t *)kmalloc((size_t)n * (size_t)k * (sizeof(int32_t) + sizeof(uint16_t))); if (!E->s) return 0;
    E->p = (uint16_t *)(void *)(E->s + (size_t)n * (size_t)k);
    for (int i = 0; i < n; i++) {
        const int64_t x = x0 + i; int32_t *s = E->s + (size_t)i * (size_t)k; uint16_t *p = E->p + (size_t)i * (size_t)k;
        if (k == 1) { int64_t c = (2 * x + 1) * de / (2 * (int64_t)a); s[0] = (int32_t)(c >= de ? de - 1 : c); p[0] = 256; continue; }
        if (k == 2) {                                                    /* entre centro y centro */
            int64_t c = ((2 * x + 1) * de * 128 + a / 2) / a - 128; int64_t b = c >> 8; const int f = (int)(c & 255);
            s[0] = (int32_t)(b < 0 ? 0 : b >= de ? de - 1 : b); b++; s[1] = (int32_t)(b < 0 ? 0 : b >= de ? de - 1 : b); p[0] = (uint16_t)(256 - f); p[1] = (uint16_t)f; continue;
        }
        const int64_t u = x * de * 256 / a, v = (x + 1) * de * 256 / a, l = v - u;      /* lo que tapa, en 1/256 */
        if (de > 3 * (int64_t)a) { for (int j = 0; j < k; j++) { int64_t c = (u + (2 * j + 1) * l / (2 * k)) >> 8; s[j] = (int32_t)(c >= de ? de - 1 : c); p[j] = 64; } continue; }
        int q = 256; int64_t c = u >> 8; int mayor = 0;
        for (int j = 0; j < k; j++, c++) {
            const int64_t d = c * 256 > u ? c * 256 : u, h = (c + 1) * 256 < v ? (c + 1) * 256 : v; const int w = h > d ? (int)((h - d) * 256 / l) : 0;
            s[j] = (int32_t)(c >= de ? de - 1 : c); p[j] = (uint16_t)w; q -= w; if (w > p[mayor]) mayor = j;
        }
        p[mayor] = (uint16_t)(p[mayor] + q);
    }
    return 1;
}
PX_INL uint64_t el_abre(uint32_t c) { return (c & PX_RB) | (uint64_t)(c & 0xFF00FF00u) << 24; }      /* azul, rojo, verde y alfa, cada uno en 16 bits */
PX_INL uint32_t el_cierra(uint64_t v) { return (uint32_t)(v & PX_RB) | ((uint32_t)(v >> 24) & 0xFF00FF00u); }
PX_INL uint32_t el_premul(uint32_t c) { const uint32_t a = c >> 24; return a == 255u ? c : !a ? 0 : px_255((c & PX_RB) * a) | (px_255((((c >> 8) & 0xFFu) | 0xFF0000u) * a) << 8); }
struct esc { const uint32_t *px; int iw, ih, w, h, n, radio, alfa, transp; struct eeje X, Y; uint32_t *fila[EK + 1]; int de[EK + 1]; uint32_t uso[EK + 1], tick; };
static void esc_fuera(struct esc *S) { if (S->X.s) kfree(S->X.s); if (S->Y.s) kfree(S->Y.s); if (S->fila[0]) kfree(S->fila[0]); }
/* n columnas desde px0 y nf filas desde py0 de la imagen puesta a w x h */
static int esc_haz(struct esc *S, const struct wimginfo *ii, int w, int h, int radio, int alfa, int cerca, int px0, int n, int py0, int nf)
{
    memset(S, 0, sizeof *S); S->px = ii->px; S->iw = ii->pw > 0 ? ii->pw : ii->w; S->ih = ii->ph > 0 ? ii->ph : ii->h; S->w = w; S->h = h; S->n = n; S->alfa = alfa; S->transp = ii->has_alpha != 0;
    S->radio = wmin(radio, wmin(w / 2, h / 2));
    uint32_t *m = (uint32_t *)kmalloc((size_t)(EK + 1) * (size_t)n * 4u); if (!m) return 0;
    for (int i = 0; i <= EK; i++) { S->fila[i] = m + (size_t)i * (size_t)n; S->de[i] = -1; }
    if (!eeje_haz(&S->X, S->iw, w, px0, n, cerca) || !eeje_haz(&S->Y, S->ih, h, py0, nf, cerca)) { esc_fuera(S); return 0; }
    return 1;
}
static const uint32_t *esc_ancho(struct esc *S, int y)                   /* la fila y del original, ya a lo ancho */
{
    int v = 0; S->tick++;
    for (int i = 0; i <= EK; i++) { if (S->de[i] == y) { S->uso[i] = S->tick; return S->fila[i]; } if (S->uso[i] < S->uso[v]) v = i; }
    S->de[v] = y; S->uso[v] = S->tick; uint32_t *o = S->fila[v]; const uint32_t *f = S->px + (size_t)y * (size_t)S->iw; const int32_t *s = S->X.s; const uint16_t *p = S->X.p; const int n = S->n, k = S->X.k;
    if (S->transp) for (int i = 0; i < n; i++, s += k, p += k) { uint64_t a = 0; if (k == 1) { o[i] = el_premul(f[s[0]]); continue; } for (int j = 0; j < k; j++) if (p[j]) a += el_abre(el_premul(f[s[j]])) * p[j]; o[i] = el_cierra((a + 0x0080008000800080ull) >> 8 & EL64); }
    else if (k == 1) for (int i = 0; i < n; i++) o[i] = f[s[i]];
    else if (k == 2) for (int i = 0; i < n; i++, s += 2, p += 2) o[i] = el_cierra((el_abre(f[s[0]]) * p[0] + el_abre(f[s[1]]) * p[1] + 0x0080008000800080ull) >> 8 & EL64);
    else if (k == 3) for (int i = 0; i < n; i++, s += 3, p += 3) o[i] = el_cierra((el_abre(f[s[0]]) * p[0] + el_abre(f[s[1]]) * p[1] + el_abre(f[s[2]]) * p[2] + 0x0080008000800080ull) >> 8 & EL64);
    else for (int i = 0; i < n; i++, s += 4, p += 4) o[i] = el_cierra((el_abre(f[s[0]]) * p[0] + el_abre(f[s[1]]) * p[1] + el_abre(f[s[2]]) * p[2] + el_abre(f[s[3]]) * p[3] + 0x0080008000800080ull) >> 8 & EL64);
    return o;
}
/* la fila j de las pedidas (py en la imagen puesta), desde la columna px0; 1 si han salido todos opacos */
static int esc_fila(struct esc *S, int j, int py, int px0, uint32_t *o)
{
    const int k = S->Y.k, n = S->n; const int32_t *s = S->Y.s + (size_t)j * (size_t)k; const uint16_t *p = S->Y.p + (size_t)j * (size_t)k; const uint32_t *f[EK]; uint64_t q[EK]; int m = 0; uint32_t y = 0xFF000000u;
    for (int i = 0; i < k; i++) if (p[i]) { f[m] = esc_ancho(S, s[i]); q[m++] = p[i]; }
    if (m == 1) memcpy(o, f[0], (size_t)n * 4u);
    else if (m == 2) for (int i = 0; i < n; i++) o[i] = el_cierra((el_abre(f[0][i]) * q[0] + el_abre(f[1][i]) * q[1] + 0x0080008000800080ull) >> 8 & EL64);
    else if (m == 3) for (int i = 0; i < n; i++) o[i] = el_cierra((el_abre(f[0][i]) * q[0] + el_abre(f[1][i]) * q[1] + el_abre(f[2][i]) * q[2] + 0x0080008000800080ull) >> 8 & EL64);
    else for (int i = 0; i < n; i++) o[i] = el_cierra((el_abre(f[0][i]) * q[0] + el_abre(f[1][i]) * q[1] + el_abre(f[2][i]) * q[2] + el_abre(f[3][i]) * q[3] + 0x0080008000800080ull) >> 8 & EL64);
    const int r = S->radio, cy = r <= 0 ? 0 : py < r ? r - py : py >= S->h - r ? py - (S->h - r - 1) : 0;
    if (!S->transp && !cy && S->alfa >= 255) { for (int i = 0; i < n; i++) y &= o[i]; return y == 0xFF000000u; }
    for (int i = 0; i < n; i++) {                                        /* quien pinta quiere el color sin premultiplicar */
        const uint32_t c = o[i]; uint32_t a = c >> 24, z = a;
        if (!a) { o[i] = 0; y = 0; continue; }
        const int px = px0 + i, cx = !cy ? 0 : px < r ? r - px : px >= S->w - r ? px - (S->w - r - 1) : 0;
        if (cx) { const int d2 = cx * cx + cy * cy, r2 = r * r; if (d2 > r2 + r) a = 0; else if (d2 > r2 - r) a = a * (uint32_t)(r2 + r - d2) / (uint32_t)(2 * r + 1); }
        a = a * (uint32_t)S->alfa / 255u; y &= a << 24;
        if (z == 255u) { o[i] = (c & 0xFFFFFFu) | a << 24; continue; }
        const uint32_t R = ((c >> 16 & 255u) * 255u + z / 2) / z, G = ((c >> 8 & 255u) * 255u + z / 2) / z, B = ((c & 255u) * 255u + z / 2) / z;
        o[i] = a << 24 | (R > 255u ? 255u : R) << 16 | (G > 255u ? 255u : G) << 8 | (B > 255u ? 255u : B);
    }
    return y == 0xFF000000u;
}
