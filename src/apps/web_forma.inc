/* SOMA_996_PARES (incluido en web_font.c): dar forma a una palabra. De los signos salen los dibujos: ligaduras y sustituciones (GSUB: "fi", los iconos
 * que se escriben con palabras, cifras del mismo ancho...) y lo que se acerca cada par (GPOS o kern: "AV", "To"). Se hace por palabras y se guarda.
 * Solo con el contenido de las webs (WF_WEB): los editores del sistema miden signo a signo. */
#define FO_N 48                                                          /* signos por palabra; las mas largas, a trozos */
struct fo_g { uint16_t g; int16_t ax, dx, dy; uint8_t b; };              /* dibujo, avance y desplazamiento en unidades de la letra; bytes del texto */
struct wf_run { uint64_t h; uint16_t nb; uint8_t ng, face; struct fo_g q[FO_N]; };
#define FO_CACHE 512
static struct wf_run *fo_c;                                             /* SOMA_1324: 254 KB: en el monton */
/* ---- los rasgos pedidos (font-feature-settings, font-variant-numeric...): juegos numerados de 1 a 127; 0 = los de siempre */
struct fo_ras { int n; uint32_t tag[12]; uint8_t v[12]; };
static struct fo_ras fo_r[128]; static int fo_nr = 1;
int wf_rasgos(const uint32_t *tag, const uint8_t *v, int n)
{
    if (n <= 0) return 0;
    if (n > 12) n = 12;
    for (int i = 1; i < fo_nr; i++) if (fo_r[i].n == n && !memcmp(fo_r[i].tag, tag, sizeof *tag * (size_t)n) && !memcmp(fo_r[i].v, v, (size_t)n)) return i;
    if (fo_nr >= 128) return 0;
    struct fo_ras *r = &fo_r[fo_nr]; r->n = n; memcpy(r->tag, tag, sizeof *tag * (size_t)n); memcpy(r->v, v, (size_t)n); return fo_nr++;
}
static int ras_de(int fl) { return (fl >> 3 & 7) | (fl >> 12 & 15) << 3; }
/* ---- lectura con limites: fuera, cero */
static const uint8_t *fo_d; static uint32_t fo_n;                        /* la tabla que se lee */
static uint32_t F16(uint32_t o) { return o + 2 <= fo_n ? (uint32_t)fo_d[o] << 8 | fo_d[o + 1] : 0; }
static uint32_t F32(uint32_t o) { return F16(o) << 16 | F16(o + 2); }
static int fo_tabla(const struct vf_font *f, uint32_t tag, const uint8_t **d, uint32_t *n)
{
    if (f->len < 12) return 0;
    uint32_t nt = (uint32_t)f->d[4] << 8 | f->d[5];
    for (uint32_t i = 0; i < nt && 28 + 16 * i <= f->len; i++) { const uint8_t *r = f->d + 12 + 16 * i; if (((uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3]) != tag) continue; uint32_t o = (uint32_t)r[8] << 24 | (uint32_t)r[9] << 16 | (uint32_t)r[10] << 8 | r[11], l = (uint32_t)r[12] << 24 | (uint32_t)r[13] << 16 | (uint32_t)r[14] << 8 | r[15]; if (o > f->len || l > f->len - o || l < 4) return 0; *d = f->d + o; *n = l; return 1; }
    return 0;
}
/* lo que se aplica de cada cara con cada juego de rasgos: las busquedas en orden, con su valor */
#define FO_L 120
struct fo_plan { const uint8_t *cara; int ras, ns, np; uint32_t uso; const uint8_t *sd, *pd, *kd; uint32_t sn, pn, kn; uint16_t s[FO_L], p[16]; uint8_t sv[FO_L]; };
static struct fo_plan fo_p[24]; static uint32_t fo_uso;
static int ras_valor(uint32_t t, int ras)                                /* -1: no se pide */
{
    const struct fo_ras *r = &fo_r[ras]; for (int i = r->n - 1; i >= 0; i--) if (r->tag[i] == t) return r->v[i];
    static const char SI[][5] = { "ccmp", "locl", "rlig", "liga", "clig", "calt", "rclt", "kern" };
    for (unsigned i = 0; i < sizeof SI / 5; i++) if (t == ((uint32_t)SI[i][0] << 24 | (uint32_t)SI[i][1] << 16 | (uint32_t)SI[i][2] << 8 | (uint32_t)SI[i][3])) return 1;
    return 0;
}
static int plan_mete(uint16_t *l, uint8_t *v, int n, int max, uint32_t x, int val) { int i = n; while (i > 0 && l[i - 1] > x) i--; if (i > 0 && l[i - 1] == x) return n; if (n >= max) return n; for (int j = n; j > i; j--) { l[j] = l[j - 1]; if (v) v[j] = v[j - 1]; } l[i] = (uint16_t)x; if (v) v[i] = (uint8_t)val; return n + 1; }
static int plan_lee(const uint8_t *d, uint32_t n, int ras, int solo_kern, uint16_t *l, uint8_t *v, int max)
{
    fo_d = d; fo_n = n;
    if (solo_kern) {                                                     /* los pares, los de todas las escrituras: cada busqueda mira sus dibujos */
        uint32_t fe = F16(6), q = F16(fe); int k = 0; if (ras_valor(0x6B65726Eu, ras) <= 0) return 0;
        for (uint32_t x = 0; x < q && x < 400; x++) if (F32(fe + 2 + 6 * x) == 0x6B65726Eu) { uint32_t fo = fe + F16(fe + 6 + 6 * x), nl = F16(fo + 2); for (uint32_t j = 0; j < nl && j < 64; j++) k = plan_mete(l, v, k, max, F16(fo + 4 + 2 * j), 1); }
        return k;
    }
    uint32_t sl = F16(4), fe = F16(6), ns = F16(sl), so = 0; int k = 0;
    for (uint32_t i = 0; i < ns && i < 200; i++) { uint32_t t = F32(sl + 2 + 6 * i), o = sl + F16(sl + 6 + 6 * i); if (t == 0x6C61746Eu) { so = o; break; } if (t == 0x44464C54u || !so) so = o; }
    if (!so) return 0;
    uint32_t ls = F16(so); if (!ls) { if (!F16(so + 2)) return 0; ls = F16(so + 8); }
    ls += so; uint32_t nf = F16(ls + 4), rq = F16(ls + 2);
    for (uint32_t i = 0; i <= nf && i < 400; i++) {
        uint32_t x = i == nf ? rq : F16(ls + 6 + 2 * i); if (x == 0xFFFF || x >= F16(fe)) continue;
        uint32_t t = F32(fe + 2 + 6 * x), fo = fe + F16(fe + 6 + 6 * x); int val = i == nf ? 1 : ras_valor(t, ras); if (val <= 0) continue;
        uint32_t nl = F16(fo + 2); for (uint32_t j = 0; j < nl && j < 200; j++) k = plan_mete(l, v, k, max, F16(fo + 4 + 2 * j), val);
    }
    return k;
}
static struct fo_plan *plan_de(const struct vf_font *f, int ras)
{
    struct fo_plan *p = &fo_p[0]; for (int i = 0; i < 24; i++) { if (fo_p[i].cara == f->d && fo_p[i].ras == ras) { fo_p[i].uso = ++fo_uso; return &fo_p[i]; } if (fo_p[i].uso < p->uso) p = &fo_p[i]; }
    memset(p, 0, sizeof *p); p->cara = f->d; p->ras = ras; p->uso = ++fo_uso;
    if (fo_tabla(f, 0x47535542u, &p->sd, &p->sn)) p->ns = plan_lee(p->sd, p->sn, ras, 0, p->s, p->sv, FO_L); else p->sd = 0;
    if (fo_tabla(f, 0x47504F53u, &p->pd, &p->pn)) p->np = plan_lee(p->pd, p->pn, ras, 1, p->p, 0, 16); else p->pd = 0;
    if (!p->np && ras_valor(0x6B65726Eu, ras) > 0) { if (!fo_tabla(f, 0x6B65726Eu, &p->kd, &p->kn)) p->kd = 0; }
    return p;
}
static int cobertura(uint32_t o, uint32_t g)                             /* en que puesto esta el dibujo g, -1 = no esta */
{
    uint32_t f = F16(o), n = F16(o + 2), a = 0, b = n;
    if (f == 1) { while (a < b) { uint32_t m = (a + b) / 2, v = F16(o + 4 + 2 * m); if (v == g) return (int)m; if (v < g) a = m + 1; else b = m; } return -1; }
    if (f == 2) while (a < b) { uint32_t m = (a + b) / 2, r = o + 4 + 6 * m; if (g < F16(r)) b = m; else if (g > F16(r + 2)) a = m + 1; else return (int)(F16(r + 4) + g - F16(r)); }
    return -1;
}
static uint32_t clase(uint32_t o, uint32_t g)
{
    uint32_t f = F16(o); if (f == 1) { uint32_t s = F16(o + 2), n = F16(o + 4); return g >= s && g - s < n ? F16(o + 6 + 2 * (g - s)) : 0; }
    if (f == 2) { uint32_t a = 0, b = F16(o + 2); while (a < b) { uint32_t m = (a + b) / 2, r = o + 4 + 6 * m; if (g < F16(r)) b = m; else if (g > F16(r + 2)) a = m + 1; else return F16(r + 4); } }
    return 0;
}
/* ---- sustituciones */
static struct fo_g *fo_q; static int fo_nq, fo_pasos;
static int sus_una(uint32_t lk, int i, int val, int prof);
static int sus_reglas(uint32_t o, uint32_t n, int i, int ng, int prof)   /* los cambios de un contexto: que busqueda en que puesto */
{
    int n0 = fo_nq; for (uint32_t k = 0; k < n && k < 32; k++) { int s = (int)F16(o + 4 * k); if (s < ng && i + s < fo_nq) (void)sus_una(F16(o + 4 * k + 2), i + s, 1, prof + 1); }
    int r = ng + fo_nq - n0; return r > 0 ? r : 1;
}
/* casa el dibujo j con el valor v: tipo 0 el mismo dibujo, 1 su clase en la tabla c, 2 esta en la cobertura base + v */
static int casa(int j, uint32_t v, int tipo, uint32_t c) { if (j < 0 || j >= fo_nq) return 0; uint32_t g = fo_q[j].g; return tipo == 0 ? g == v : tipo == 1 ? clase(c, g) == v : cobertura(c + v, g) >= 0; }
static int contexto(uint32_t o, int i, int enc, int tipo, uint32_t cb, uint32_t ci, uint32_t cl, int prof)     /* una regla; devuelve cuantos avanza, 0 = no casa */
{
    uint32_t nb = 0, ni, nl = 0; uint32_t p = o;
    if (enc) { nb = F16(p); p += 2; if (nb > 64) return 0; for (uint32_t k = 0; k < nb; k++) if (!casa(i - 1 - (int)k, F16(p + 2 * k), tipo, cb)) return 0; p += 2 * nb; }
    ni = F16(p); p += 2; if (!ni || ni > 64) return 0;
    uint32_t nr = 0, pr = 0; if (!enc) { nr = F16(p); p += 2; }
    if (tipo == 2) { for (uint32_t k = 0; k < ni; k++) if (!casa(i + (int)k, F16(p + 2 * k), 2, ci)) return 0; p += 2 * ni; }
    else { for (uint32_t k = 1; k < ni; k++) if (!casa(i + (int)k, F16(p + 2 * (k - 1)), tipo, ci)) return 0; p += 2 * (ni - 1); }
    if (enc) { nl = F16(p); p += 2; if (nl > 64) return 0; for (uint32_t k = 0; k < nl; k++) if (!casa(i + (int)ni + (int)k, F16(p + 2 * k), tipo, cl)) return 0; p += 2 * nl; nr = F16(p); p += 2; }
    pr = p; return sus_reglas(pr, nr, i, (int)ni, prof);
}
static int sus_una(uint32_t lk, int i, int val, int prof)                /* aplica la busqueda lk en el puesto i: cuantos dibujos avanza, 0 = nada */
{
    uint32_t ll = F16(8); if (lk >= F16(ll) || prof > 6 || i >= fo_nq || ++fo_pasos > 20000) return 0;
    uint32_t L = ll + F16(ll + 2 + 2 * lk), ty0 = F16(L), ns = F16(L + 4); if (ns > 400) ns = 400;
    for (uint32_t s = 0; s < ns; s++) {
        uint32_t o = L + F16(L + 6 + 2 * s), ty = ty0; if (ty == 7) { ty = F16(o + 2); o += F32(o + 4); }
        uint32_t f = F16(o), g = fo_q[i].g; int c;
        if (ty <= 4) {
            if ((c = cobertura(o + F16(o + 2), g)) < 0) continue;
            if (ty == 1) { uint32_t ng = f == 1 ? (g + F16(o + 4)) & 0xFFFF : (uint32_t)c < F16(o + 4) ? F16(o + 6 + 2 * (uint32_t)c) : g; fo_q[i].g = (uint16_t)ng; return 1; }
            if ((uint32_t)c >= F16(o + 4)) continue;
            uint32_t t = o + F16(o + 6 + 2 * (uint32_t)c), n = F16(t);
            if (ty == 3) { uint32_t k = (uint32_t)(val > 0 ? val - 1 : 0); if (k >= n) return 0; fo_q[i].g = (uint16_t)F16(t + 2 + 2 * k); return 1; }
            if (ty == 2) {
                if (!n || n > 8 || fo_nq + (int)n - 1 > FO_N) return 0;
                for (int j = fo_nq - 1; j > i; j--) fo_q[j + (int)n - 1] = fo_q[j];
                fo_nq += (int)n - 1; for (uint32_t k = 0; k < n; k++) { fo_q[i + (int)k].g = (uint16_t)F16(t + 2 + 2 * k); if (k) fo_q[i + (int)k].b = 0; }
                return (int)n;
            }
            for (uint32_t k = 0; k < n && k < 2000; k++) {               /* ligaduras, por orden */
                uint32_t q = t + F16(t + 2 + 2 * k), nc = F16(q + 2), j = 1; if (nc < 1 || (int)nc > fo_nq - i) continue;
                while (j < nc && fo_q[i + (int)j].g == F16(q + 2 + 2 * j)) j++;
                if (j < nc) continue;
                fo_q[i].g = (uint16_t)F16(q); int b = 0; for (j = 0; j < nc; j++) b += fo_q[i + (int)j].b;
                fo_q[i].b = (uint8_t)(b > 255 ? 255 : b); for (int m = i + 1; m + (int)nc - 1 < fo_nq; m++) fo_q[m] = fo_q[m + (int)nc - 1];
                fo_nq -= (int)nc - 1; return 1;
            }
            continue;
        }
        if (ty != 5 && ty != 6) continue;
        int enc = ty == 6;
        if (f == 3) { int r; if (enc) r = contexto(o + 2, i, 1, 2, o, o, o, prof);
            else { uint32_t ni = F16(o + 2), nr = F16(o + 4), k = 0; if (!ni || ni > 64) continue; while (k < ni && casa(i + (int)k, F16(o + 6 + 2 * k), 2, o)) k++; r = k == ni ? sus_reglas(o + 6 + 2 * ni, nr, i, (int)ni, prof) : 0; }
            if (r) return r;
            continue; }
        if ((c = cobertura(o + F16(o + 2), g)) < 0) continue;
        uint32_t cb = 0, ci = 0, cl = 0, h = o + 4; if (f == 2) { if (enc) { cb = o + F16(o + 4); ci = o + F16(o + 6); cl = o + F16(o + 8); h = o + 10; } else { ci = o + F16(o + 4); h = o + 6; } c = (int)clase(ci, g); }
        if ((uint32_t)c >= F16(h) || !F16(h + 2 + 2 * (uint32_t)c)) continue;
        uint32_t t = o + F16(h + 2 + 2 * (uint32_t)c), n = F16(t);
        for (uint32_t k = 0; k < n && k < 500; k++) { int r = contexto(t + F16(t + 2 + 2 * k), i, enc, f == 2, cb, ci, cl, prof); if (r) return r; }
    }
    return 0;
}
/* ---- pares */
static int v_bytes(uint32_t f) { int n = 0; for (; f; f >>= 1) n += (int)(f & 1); return n * 2; }
/* en una fuente variable, lo que cambia un par con los ejes: indice (o, i) del almacen de variaciones de GDEF */
static const uint8_t *fo_gd; static uint32_t fo_gn; static const int32_t *fo_ej; static int fo_ne;
static int var_de(uint32_t t)                                            /* t: tabla de dispositivo, en la tabla actual */
{
    if (!fo_gd || F16(t + 4) != 0x8000) return 0;
    uint32_t ex = F16(t), in = F16(t + 2); const uint8_t *d0 = fo_d; uint32_t n0 = fo_n; fo_d = fo_gd; fo_n = fo_gn; int64_t s = 0;
    uint32_t vs = F16(2) >= 3 ? F32(14) : 0;
    if (vs && F16(vs) == 1 && ex < F16(vs + 6)) {
        uint32_t rl = vs + F32(vs + 2), dt = vs + F32(vs + 8 + 4 * ex), ni = F16(dt), nw = F16(dt + 2), nr = F16(dt + 4), na = F16(rl), wl = nw & 0x7FFF, lg = nw >> 15;
        if (in < ni && wl <= nr && nr < 200 && (int)na == fo_ne) {
            uint32_t p = dt + 6 + 2 * nr + in * ((nr + wl) << lg);
            for (uint32_t k = 0; k < nr; k++) {
                int32_t v; if (lg) { v = k < wl ? (int32_t)F32(p) : (int16_t)F16(p); p += k < wl ? 4 : 2; } else if (k < wl) { v = (int16_t)F16(p); p += 2; } else { v = p < fo_n ? (int8_t)fo_d[p] : 0; p++; }
                uint32_t r = rl + 4 + F16(dt + 6 + 2 * k) * na * 6; int64_t w = 65536;
                for (uint32_t a = 0; a < na && w; a++, r += 6) { int32_t x = (int16_t)F16(r), y = (int16_t)F16(r + 2), z = (int16_t)F16(r + 4), c = fo_ej[a]; if (!y || c == y || x > y || y > z || (x < 0 && z > 0)) continue; w = c <= x || c >= z ? 0 : c < y ? w * (c - x) / (y - x) : w * (z - c) / (z - y); }
                s += v * w;
            }
        }
    }
    fo_d = d0; fo_n = n0; return (int)((s + 32768) >> 16);
}
static void v_suma(uint32_t o, uint32_t f, struct fo_g *q, uint32_t base) { if (f & 1) { q->dx = (int16_t)(q->dx + (int16_t)F16(o)); o += 2; } if (f & 2) { q->dy = (int16_t)(q->dy + (int16_t)F16(o)); o += 2; } if (f & 4) { q->ax = (int16_t)(q->ax + (int16_t)F16(o)); o += 2; } if (f & 8) o += 2; if (f & 0x10) o += 2; if (f & 0x20) o += 2; if ((f & 0x40) && fo_gd) { uint32_t t = F16(o); if (t) q->ax = (int16_t)(q->ax + var_de(base + t)); } }
static int par(uint32_t lk, int i)                                       /* 1 = ya: esta busqueda ha dado con el par i, i + 1 */
{
    uint32_t ll = F16(8); if (lk >= F16(ll)) return 0;
    uint32_t L = ll + F16(ll + 2 + 2 * lk), ty0 = F16(L), ns = F16(L + 4), g = fo_q[i].g, h = fo_q[i + 1].g; if (ns > 400) ns = 400;
    for (uint32_t s = 0; s < ns; s++) {
        uint32_t o = L + F16(L + 6 + 2 * s), ty = ty0; if (ty == 9) { ty = F16(o + 2); o += F32(o + 4); }
        if (ty != 2) continue;
        int c = cobertura(o + F16(o + 2), g); if (c < 0) continue;
        uint32_t f1 = F16(o + 4), f2 = F16(o + 6); int b1 = v_bytes(f1), b2 = v_bytes(f2);
        if (F16(o) == 1) {
            if ((uint32_t)c >= F16(o + 8)) continue;
            uint32_t t = o + F16(o + 10 + 2 * (uint32_t)c), a = 0, b = F16(t), z = 2 + (uint32_t)(b1 + b2);
            while (a < b) { uint32_t m = (a + b) / 2, v = F16(t + 2 + m * z); if (v == h) { v_suma(t + 4 + m * z, f1, &fo_q[i], t); v_suma(t + 4 + m * z + (uint32_t)b1, f2, &fo_q[i + 1], t); return 1; } if (v < h) a = m + 1; else b = m; }
        } else if (F16(o) == 2) {
            uint32_t k1 = clase(o + F16(o + 8), g), k2 = clase(o + F16(o + 10), h), n1 = F16(o + 12), n2 = F16(o + 14); if (k1 >= n1 || k2 >= n2) continue;
            uint32_t v = o + 16 + (k1 * n2 + k2) * (uint32_t)(b1 + b2); v_suma(v, f1, &fo_q[i], o); v_suma(v + (uint32_t)b1, f2, &fo_q[i + 1], o); return 1;
        }
    }
    return 0;
}
static int par_kern(uint32_t g, uint32_t h)                              /* la tabla kern de antes (formato 0, horizontal) */
{
    uint32_t nt = F16(2), o = 4; if (F16(0)) return 0;
    for (uint32_t t = 0; t < nt && t < 8; t++) {
        uint32_t l = F16(o + 2), cv = F16(o + 4); if ((cv & 0xFF07) == 1) {
            uint32_t n = F16(o + 6), a = 0, b = n, k = g << 16 | h;
            while (a < b) { uint32_t m = (a + b) / 2, v = F32(o + 14 + 6 * m); if (v == k) return (int16_t)F16(o + 18 + 6 * m); if (v < k) a = m + 1; else b = m; }
        }
        if (l < 6) break;
        o += l;
    }
    return 0;
}
static int cara_forma(int fl, uint32_t cp, uint32_t *g)                  /* la cara que va a pintar el signo, si admite que se le de forma; 0 = no */
{
    int f = wf_web_glifo(fl, cp, g); if (f) return f;
    if (wf_webface(fl) && ((cp >= 0xE000 && cp <= 0xF8FF) || cp >= 0xF0000)) return 0;
    if ((fl & WF_MONO) || cp < 0x21 || cp == 0xA0 || cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || cp == 0xFEFF || wf_xfam(fl) >= 0 || wf_emoji(cp)) return 0;
    if (!wf_web_serif(fl) && !wf_web_arial(fl)) return 0;
    *g = wf_pick(cp, fl, &f); return f == 1 || f == 2 || f == 5 || f == 6 ? f : 0;
}
/* la palabra que empieza en s: sus dibujos (0 = esta no; signo a signo, como siempre) */
static const struct wf_run *wf_forma(const char *s, uint32_t n, int fl)
{
    if (!(fl & WF_WEB) || !n || (uint8_t)*s <= ' ') return 0;
    uint32_t e = 0; int c = 0; uint64_t h = (1469598103934665603ull ^ (uint32_t)(fl & ~(WF_RAW | WF_ITALIC)) ^ (uint64_t)wf_trozos << 32 ^ (uint64_t)(g_wf182_on != 0) << 63) * 1099511628211ull; h ^= h >> 31;
    while (e < n && (uint8_t)s[e] > ' ' && (c < FO_N || ((uint8_t)s[e] & 0xC0) == 0x80)) { if (((uint8_t)s[e] & 0xC0) != 0x80) c++; h = (h ^ (uint8_t)s[e++]) * 1099511628211ull; }
    h ^= h >> 29; h = h * 0x9E3779B97F4A7C15ull | 1; if (!fo_c) { fo_c = (struct wf_run *)kmalloc(FO_CACHE * sizeof *fo_c); if (!fo_c) return 0; memset(fo_c, 0, FO_CACHE * sizeof *fo_c); }
    struct wf_run *r = &fo_c[h >> 55 & (FO_CACHE - 1)];
    if (r->h == h) { if (!r->ng) return 0; wf_use(r->face); return r; }      /* SOMA_1107: quien mide usa la escala (vf.upem) de la cara puesta: sin ponerla, un icono de una fuente de 300 unidades media 3 px en vez de 20 si lo ultimo habia sido texto (openstreetmap.org) */
    r->h = h; r->ng = 0; r->nb = 0; r->face = 0; uint32_t i = 0; int nq = 0;
    while (i < e && nq < FO_N) {
        uint32_t adv, g = 0, cp; if (em_quiza(s + i, e - i)) { uint32_t cc[16]; int k, u; (void)em_grupo(s + i, e - i, cc, &k); if (em_dibujo(cc, k, &u)) break; }
        cp = wu_utf8_next(s + i, &adv); int f = cara_forma(fl, cp, &g); if (!adv || !f || (r->face && f != r->face)) break;
        r->face = (uint8_t)f; memset(&r->q[nq], 0, sizeof r->q[nq]); r->q[nq].g = (uint16_t)g; r->q[nq++].b = (uint8_t)adv; i += adv;
    }
    if (!nq) return 0;
    wf_use(r->face); struct fo_plan *p = plan_de(&vf, ras_de(fl)); fo_q = r->q; fo_nq = nq; fo_pasos = 0;
    if (p->ns) { fo_d = p->sd; fo_n = p->sn; for (int k = 0; k < p->ns; k++) for (int j = 0; j < fo_nq;) { int a = sus_una(p->s[k], j, p->sv[k], 0); j += a > 0 ? a : 1; } }
    { uint32_t bo = 0; for (int k = 0; k < fo_nq; k++) { r->q[k].ax = (int16_t)(r->q[k].g < vf.nglyphs && !(r->q[k].b && wf_nulo(s + bo)) ? vf_adv(r->q[k].g) : 0); bo += r->q[k].b; } }
    fo_gd = 0; if (r->face >= WF_WEB0 && wf_base[r->face] != r->face) { fo_ne = wf_ejs[wf_base[r->face]].n; fo_ej = wf_ejs[r->face].c; if (!fo_tabla(&vf, 0x47444546u, &fo_gd, &fo_gn)) fo_gd = 0; }
    if (p->np) { fo_d = p->pd; fo_n = p->pn; for (int k = 0; k < p->np; k++) for (int j = 0; j + 1 < fo_nq; j++) (void)par(p->p[k], j); }
    else if (p->kd) { fo_d = p->kd; fo_n = p->kn; for (int j = 0; j + 1 < fo_nq; j++) r->q[j].ax = (int16_t)(r->q[j].ax + par_kern(r->q[j].g, r->q[j + 1].g)); }
    r->ng = (uint8_t)fo_nq; r->nb = (uint16_t)i; return r;
}
static int fo_av(const struct fo_g *q, int px) { int64_t v = (int64_t)q->ax * px * 64, u = vf.upem; return (int)((v >= 0 ? v + u / 2 : v - u / 2) / u); }
