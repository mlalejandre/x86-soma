/* SOMA_1011_LIENZO: lo que un dibujo de un canvas necesita del maquetador (incluido en web_layout.c): el filtro, la sombra y como se junta con lo que ya
 * hay. s: lo recien dibujado, en un lienzo aparte del mismo tamano (alfa sin premultiplicar), sucio solo en z. */
static uint32_t cv_despre(uint32_t p)
{
    uint32_t a = p >> 24; if (a == 255 || !a) return a ? p : 0;
    uint32_t o = a << 24; for (int k = 0; k < 24; k += 8) { uint32_t v = (((p >> k) & 255) * 255 + a / 2) / a; o |= (v > 255 ? 255 : v) << k; } return o;
}
/* op: 0 source-over, 1 destination-over, 2 copy, 3 destination-out, 4 lighter, 5 source-in, 6 source-out, 7 source-atop, 8 destination-in, 9 destination-atop,
 * 10 xor, 11 a 25: los de mezcla, en el orden de mix-blend-mode */
static uint32_t cv_op(int op, uint32_t d, uint32_t s)
{
    uint32_t sa = s >> 24, da = d >> 24;
    switch (op) {
    case 0: return pre_sobre(d, s);
    case 1: return pre_sobre(s, d);
    case 2: return s;
    case 3: return pre_por(d, 255 - sa);
    case 4: { uint32_t o = 0; for (int k = 0; k < 32; k += 8) { uint32_t v = ((d >> k) & 255) + ((s >> k) & 255); o |= (v > 255 ? 255 : v) << k; } return o; }
    case 5: return pre_por(s, da);
    case 6: return pre_por(s, 255 - da);
    case 7: return pre_por(s, da) + pre_por(d, 255 - sa);
    case 8: return pre_por(d, sa);
    case 9: return pre_por(d, sa) + pre_por(s, 255 - da);
    case 10: return pre_por(s, 255 - da) + pre_por(d, 255 - sa);
    default: { if (!sa) return d; if (!da) return s;
        uint32_t m = mezcla_px(op - 10, cv_despre(d) | 0xFF000000u, s); if (da < 255) m = pre_por(m, da) + pre_por(s, 255 - da);
        return pre_sobre(d, m); }
    }
}
static const void *cv_filtro(struct wdoc *d, const char *t) { return d && d->css_de ? wc_filtro((struct wcss *)d->css_de, t) : 0; }
static int cv_junta(uint32_t *dst, uint32_t *s, int W, int H, const int *z, const uint8_t *mk, int op, const void *fil, uint32_t scol, int sig)
{
    struct wzona r = { z[0], z[1], z[2], z[3] }; int m = (fil ? fil_margen((const struct wfilt *)fil) : 0) + (scol ? sig * 3 / 16 + 2 : 0); if (r.x0 >= r.x1 || r.y0 >= r.y1) r.x0 = r.x1 = r.y0 = r.y1 = 0; else { r.x0 -= m; r.y0 -= m; r.x1 += m; r.y1 += m; zona_corta(&r, 0, 0, W, H); }
    int w = r.x1 - r.x0, h = r.y1 - r.y0; uint32_t *A = 0;
    if (w > 0 && h > 0) {
        A = (uint32_t *)kmalloc((size_t)w * (size_t)h * 4u); if (!A) return 0;
        for (int y = 0; y < h; y++) { const uint32_t *q = s + (size_t)(y + r.y0) * W + r.x0; uint32_t *o = A + (size_t)y * w; for (int x = 0; x < w; x++) o[x] = premul(q[x]); }
        if (fil) filtra(A, w, h, (const struct wfilt *)fil);
        if (scol) { uint32_t c = premul(scol); size_t n = (size_t)w * (size_t)h; for (size_t i = 0; i < n; i++) A[i] = (A[i] >> 24) * 0x01010101u; desenfoca(A, w, h, sig); for (size_t i = 0; i < n; i++) A[i] = pre_por(c, A[i] >> 24); }
    }
    int todo = op == 2 || op == 5 || op == 6 || op == 8 || op == 9; struct wzona t = r; if (todo) { t.x0 = t.y0 = 0; t.x1 = W; t.y1 = H; }   /* estas tocan tambien lo que queda fuera de la figura */
    for (int y = t.y0; y < t.y1; y++) {
        uint32_t *o = dst + (size_t)y * W; const uint32_t *f = y >= r.y0 && y < r.y1 && A ? A + (size_t)(y - r.y0) * w : 0; const uint8_t *q = mk ? mk + (size_t)y * W : 0;
        for (int x = t.x0; x < t.x1; x++) {
            uint32_t v = f && x >= r.x0 && x < r.x1 ? f[x - r.x0] : 0; int k = q ? q[x] : 255; if (!k || (!v && !todo)) continue;
            if (!v && !o[x]) continue;
            if (!op && k == 255 && o[x] >> 24 == 255) { o[x] = pre_sobre(o[x], v); continue; }      /* SOMA_1300: sobre algo opaco sale opaco */
            uint32_t a = premul(o[x]), b = cv_op(op, a, v); if (k < 255) b = pre_mez(a, b, (uint32_t)(k + (k >> 7)));
            o[x] = cv_despre(b);
        }
    }
    if (A) kfree(A);
    return 1;
}
