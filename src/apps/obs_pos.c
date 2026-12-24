/* SOMA_1069_OBS_POSICION: donde esta el equipo. El modelo y las formulas, en obs_pos.h. */
#include "obs_pos.h"
#include "obs_nucleo.h"

static void pon0(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static int64_t div_suelo(int64_t a, int64_t b) { int64_t q = a / b; if ((a % b) && ((a < 0) != (b < 0))) q--; return q; }
static int id_igual(const uint8_t a[6], const uint8_t b[6]) { for (int i = 0; i < 6; i++) if (a[i] != b[i]) return 0; return 1; }
uint32_t obs_pos_raiz(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (uint32_t)r;
}
/* e^(-x): x = suma de potencias de dos (en 1/256), y e^(-2^j/256) esta en la tabla (q32) */
uint32_t obs_pos_exp_q24(uint32_t x)
{
    static const uint32_t C[12] = { 4278222805u, 4261543595u, 4228380000u, 4162825044u, 4034748382u, 3790295335u, 3344923893u, 2605029347u, 1580030169u, 581260615u, 78665070u, 1440801u };
    if (x >= 4096) return 0;
    uint64_t v = (uint64_t)1 << 32;
    for (int j = 0; j < 12; j++) if (x >> j & 1) v = v * C[j] >> 32;
    return (uint32_t)(v >> 8);
}
void obs_pos_conf_defecto(struct obs_pos_conf *c)
{
    c->n_q8 = 3 * 256; c->sigma_q8 = 5 * 256; c->sesgo_q8 = 4 * 256; c->faf_q8 = 15 * 256; c->alto_mm = 2800; c->alfa_q8 = 64; c->plantas = 1;
}
void obs_pos_inicia(struct obs_pos *p, const struct obs_pos_conf *c) { pon0(p, sizeof *p); p->conf = *c; p->chi_m_q8 = 256; p->escala_q8 = 256; }

static int vale(const struct obs_ancla *a) { return a->oida && !a->movida; }
/* lo que se espera oir de un ancla desde (x, y) en la planta f */
static int32_t espera(const struct obs_pos *P, const struct obs_ancla *a, int32_t x, int32_t y, int f, uint32_t *d_o)
{
    int64_t dx = (int64_t)x - a->x, dy = (int64_t)y - a->y, dz = (int64_t)P->conf.alto_mm * (f - a->planta);
    uint32_t d = obs_pos_raiz((uint64_t)(dx * dx + dy * dy + dz * dz)); if (d < 300) d = 300;
    int k = f - a->planta, k0 = a->planta; if (k < 0) k = -k;
    if (k0 < 0) k0 = -k0;                                                /* los forjados que P0 ya lleva dentro: los que hay hasta la planta del plano */
    if (d_o) *d_o = d;
    return a->p0_q8 - obs_perdida_q8(d, P->conf.n_q8) - P->conf.faf_q8 * (k - k0);
}
static int64_t sig2_de(const struct obs_pos *P) { int64_t s = P->conf.sigma_q8 < 256 ? 256 : P->conf.sigma_q8; return s * s; }               /* s^2, q16 */
static int64_t isb2_de(const struct obs_pos *P) { int64_t b = P->conf.sesgo_q8; return b < 16 ? ((int64_t)1 << 44) : ((int64_t)1 << 40) / (b * b); }   /* 1/sb^2, q24 */
/* el peso de un ancla vista desde d: 1/(s^2 + lo que anade no saber bien donde esta), en q24 */
static int64_t peso(const struct obs_pos *P, const struct obs_ancla *a, uint32_t d)
{
    int64_t v = sig2_de(P);
    if (a->err_mm) { int64_t t = (int64_t)1112 * P->conf.n_q8 * (a->err_mm > 20000 ? 20000 : a->err_mm) / ((int64_t)256 * d); if (t > 7680) t = 7680; v += t * t; }
    return ((int64_t)1 << 40) / v;
}
/* Q (q8) en ese sitio; *Ao: suma(wi ri) (q32); *Do: suma(wi) + 1/sb^2 (q24); *no: anclas que cuentan */
static int64_t q_de(const struct obs_pos *P, const struct obs_ancla *a, uint32_t na, int32_t x, int32_t y, int f, int64_t *Ao, int64_t *Do, uint32_t *no)
{
    int64_t A = 0, S = 0, D = isb2_de(P); uint32_t n = 0;
    for (uint32_t i = 0; i < na; i++) if (vale(&a[i])) {
        uint32_t d; int64_t r = (int64_t)a[i].rssi_q8 - espera(P, &a[i], x, y, f, &d), w = peso(P, &a[i], d); if (r > 32767) r = 32767; else if (r < -32767) r = -32767;
        A += w * r; S += w * ((r * r) >> 8); D += w; n++;                 /* S: q32 */
    }
    if (Ao) *Ao = A;
    if (Do) *Do = D;
    if (no) *no = n;
    if (!n) return 0;
    int64_t a18 = A >> 14;                                               /* (suma wi ri)^2 / D, sin que el cuadrado se salga: q36/q24 = q12 */
    return (S >> 24) - ((a18 * a18 / D) >> 4);
}

int obs_pos_paso(struct obs_pos *P, struct obs_ancla *a, uint32_t na)
{
    const int G = OBS_POS_G;
    if (na > OBS_POS_ANCLAS) na = OBS_POS_ANCLAS;
    uint32_t nu = 0; int64_t sx = 0, sy = 0; int32_t ax0 = 0, ax1 = 0, ay0 = 0, ay1 = 0;
    for (uint32_t i = 0; i < na; i++) {
        if (!i || a[i].x < ax0) ax0 = a[i].x;
        if (!i || a[i].x > ax1) ax1 = a[i].x;
        if (!i || a[i].y < ay0) ay0 = a[i].y;
        if (!i || a[i].y > ay1) ay1 = a[i].y;
        if (vale(&a[i])) { nu++; sx += a[i].x; sy += a[i].y; }
    }
    P->n_oidas = (uint8_t)nu;
    if (nu < 3) { P->listo = 0; P->pasos = 0; return 0; }
    {   /* que no esten en linea: el menor autovalor de su dispersion (con las medidas reducidas para que los cuadrados quepan) */
        int64_t cx = sx / nu, cy = sy / nu, mxx = 0, myy = 0, mxy = 0, luz = (int64_t)ax1 - ax0 > (int64_t)ay1 - ay0 ? (int64_t)ax1 - ax0 : (int64_t)ay1 - ay0; int sh = 0;
        while ((luz >> sh) > 4000) sh++;
        for (uint32_t i = 0; i < na; i++) if (vale(&a[i])) { int64_t dx = (a[i].x - cx) >> sh, dy = (a[i].y - cy) >> sh; mxx += dx * dx; myy += dy * dy; mxy += dx * dy; }
        int64_t tr = mxx + myy, disc = (mxx - myy) * (mxx - myy) + 4 * mxy * mxy;
        int64_t l2 = (tr - (int64_t)obs_pos_raiz((uint64_t)disc)) / 2; if (l2 < 0) l2 = 0;
        if (((uint64_t)obs_pos_raiz((uint64_t)(l2 / nu)) << sh) < 400) { P->listo = 0; P->pasos = 0; return 0; }
    }
    /* la rejilla: la zona de las anclas y 6 m alrededor */
    int32_t lado = (ax1 - ax0 > ay1 - ay0 ? ax1 - ax0 : ay1 - ay0) + 12000; if (lado > 72000) lado = 72000;
    int32_t celda = (lado / G / 50 + 1) * 50;
    int32_t x0 = (int32_t)div_suelo((int64_t)(ax0 / 2 + ax1 / 2) - (int64_t)celda * G / 2, 250) * 250, y0 = (int32_t)div_suelo((int64_t)(ay0 / 2 + ay1 / 2) - (int64_t)celda * G / 2, 250) * 250;
    int nuevo = !P->pasos || x0 != P->x0 || y0 != P->y0 || celda != P->celda;
    P->x0 = x0; P->y0 = y0; P->celda = celda;
    static const int32_t PRIOR[OBS_POS_F] = { -589, -57, -589 };          /* ln 0,1, ln 0,8, ln 0,1: lo normal es seguir en la planta del plano */
    int f0 = P->conf.plantas ? 0 : 1, f1 = P->conf.plantas ? OBS_POS_F : 2;
    int32_t alfa = nuevo ? 256 : P->conf.alfa_q8, esc = P->escala_q8 < 256 ? 256 : P->escala_q8;
    int64_t gmax = 0, gmaxf[OBS_POS_F] = { 0, 0, 0 }, qmin = 0, mlv = 0; int hay = 0; int32_t mlx = 0, mly = 0;
    for (int f = f0; f < f1; f++) for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
        if (!i && obs_cede) obs_cede();                                 /* SOMA_1075_OBS_HILOS: una vez por fila */
        int32_t x = x0 + i * celda + celda / 2, y = y0 + j * celda + celda / 2;
        int64_t q = q_de(P, a, na, x, y, f - 1, 0, 0, 0), lnl = -(q * 256 / esc) / 2; if (lnl < -(1 << 22)) lnl = -(1 << 22);
        int32_t *g = &P->G[f][j * G + i]; *g = nuevo ? (int32_t)lnl : (int32_t)(*g + (lnl - *g) * alfa / 256);
        int64_t pr = P->conf.plantas ? PRIOR[f] : 0, v = *g + pr, m = lnl + pr;
        if (!hay || v > gmax) { gmax = v; P->mx = x; P->my = y; }
        if (i == 0 && j == 0) gmaxf[f] = *g; else if (*g > gmaxf[f]) gmaxf[f] = *g;
        if (!hay || q < qmin) qmin = q;
        if (!hay || m > mlv) { mlv = m; mlx = x; mly = y; }
        hay = 1;
    }
    /* la probabilidad de cada celda, y sus momentos (en celdas) */
    uint64_t W = 0, Wf[OBS_POS_F] = { 0, 0, 0 }; int64_t si = 0, sj = 0, sii = 0, sjj = 0, sij = 0;
    for (int f = f0; f < f1; f++) for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
        uint64_t w = obs_pos_exp_q24((uint32_t)(gmax - (P->G[f][j * G + i] + (P->conf.plantas ? PRIOR[f] : 0)))); if (!w) continue;
        W += w; Wf[f] += w; si += (int64_t)w * i; sj += (int64_t)w * j; sii += (int64_t)w * i * i; sjj += (int64_t)w * j * j; sij += (int64_t)w * i * j;
    }
    if (!W) { P->listo = 0; P->pasos = 0; return 0; }
    int64_t mi = si * 256 / (int64_t)W, mj = sj * 256 / (int64_t)W, c2 = (int64_t)celda * celda;
    P->x = (int32_t)(x0 + celda / 2 + mi * celda / 256); P->y = (int32_t)(y0 + celda / 2 + mj * celda / 256);
    P->vxx = (sii * 256 / (int64_t)W - mi * mi / 256) * c2 / 256 + c2 / 12; P->vyy = (sjj * 256 / (int64_t)W - mj * mj / 256) * c2 / 256 + c2 / 12;
    P->vxy = (sij * 256 / (int64_t)W - mi * mj / 256) * c2 / 256;
    int fb = 1; for (int f = f0; f < f1; f++) if (Wf[f] > Wf[fb]) fb = f;
    P->planta = (int8_t)(fb - 1); for (int f = 0; f < OBS_POS_F; f++) P->p_planta[f] = (uint16_t)(Wf[f] * 1000 / W);
    /* los radios que encierran el 50, el 68 y el 95 % de la probabilidad, y el mapa de la planta mas probable */
    {
        uint64_t bin[128]; pon0(bin, sizeof bin); int32_t paso = celda / 2;
        for (int f = f0; f < f1; f++) for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
            uint64_t w = obs_pos_exp_q24((uint32_t)(gmax - (P->G[f][j * G + i] + (P->conf.plantas ? PRIOR[f] : 0)))); if (!w) continue;
            int64_t dx = (int64_t)x0 + i * celda + celda / 2 - P->x, dy = (int64_t)y0 + j * celda + celda / 2 - P->y;
            uint32_t b = obs_pos_raiz((uint64_t)(dx * dx + dy * dy)) / (uint32_t)paso; bin[b > 127 ? 127 : b] += w;
        }
        uint64_t ac = 0; P->r50 = P->r68 = P->r95 = 0;
        for (uint32_t b = 0; b < 128; b++) {
            ac += bin[b]; uint32_t r = (b + 1) * (uint32_t)paso;
            if (!P->r50 && ac * 100 >= W * 50) P->r50 = r;
            if (!P->r68 && ac * 100 >= W * 68) P->r68 = r;
            if (!P->r95 && ac * 100 >= W * 95) P->r95 = r;
        }
        for (int k = 0; k < G * G; k++) { uint32_t w = obs_pos_exp_q24((uint32_t)(gmaxf[fb] - P->G[fb][k])) >> 16; P->mapa[k] = (uint8_t)(w > 255 ? 255 : w); }
    }
    /* los residuos en el sitio hallado, y lo comun: b = suma(wi ri) / (suma(wi) + 1/sb^2) */
    int64_t A = 0, D = 1; uint32_t n = 0;
    (void)q_de(P, a, na, P->x, P->y, P->planta, &A, &D, &n);
    int32_t b_est = (int32_t)(A / D); int64_t r2 = 0;
    for (uint32_t i = 0; i < na; i++) {
        a[i].esp_q8 = espera(P, &a[i], P->x, P->y, P->planta, &a[i].d_mm);
        a[i].res_q8 = a[i].oida ? a[i].rssi_q8 - a[i].esp_q8 - b_est : 0;
        if (vale(&a[i])) r2 += (int64_t)a[i].res_q8 * a[i].res_q8;
    }
    P->sesgo_est_q8 = b_est; P->rms_q8 = (int32_t)obs_pos_raiz((uint64_t)(r2 / (n ? n : 1)));
    P->chi2_q8 = (int32_t)(qmin > 0x3FFFFFFF ? 0x3FFFFFFF : qmin); P->gl = (uint8_t)(nu > 2 ? nu - 2 : 1);
    {   /* si el modelo no explica lo que se oye, el margen crece: las varianzas por chi2/(N - 2), suavizado */
        int64_t rz = qmin / P->gl; if (rz > 16 * 256) rz = 16 * 256;
        if (P->chi_n < 16) P->chi_n++;                                   /* al principio, la media de lo visto; despues, memoria de 16 pasos */
        P->chi_m_q8 += (int32_t)((rz - P->chi_m_q8) / P->chi_n);
        P->escala_q8 = P->chi_m_q8 < 256 ? 256 : P->chi_m_q8 > 2304 ? 2304 : P->chi_m_q8;
    }
    /* la cota de Cramer-Rao en el sitio hallado */
    {
        int64_t gxx = 0, gyy = 0, gxy = 0, sgx = 0, sgy = 0, sw = isb2_de(P), c = (int64_t)4343 * P->conf.n_q8 * 256;
        for (uint32_t i = 0; i < na; i++) if (vale(&a[i])) {
            int64_t dx = (int64_t)P->x - a[i].x, dy = (int64_t)P->y - a[i].y, dz = (int64_t)P->conf.alto_mm * (P->planta - a[i].planta), d2 = dx * dx + dy * dy + dz * dz; if (d2 < 90000) d2 = 90000;
            int64_t gx = c * dx / d2, gy = c * dy / d2, w = peso(P, &a[i], obs_pos_raiz((uint64_t)d2)) >> 8;                /* gi: dB por metro, q16; wi: q16 */
            gxx += (w * gx >> 16) * gx >> 16; gyy += (w * gy >> 16) * gy >> 16; gxy += (w * gx >> 16) * gy >> 16; sgx += w * gx >> 16; sgy += w * gy >> 16; sw += w << 8;
        }
        sw >>= 8;                                                        /* suma(wi) + 1/sb^2, q16 */
        int64_t jxx = (gxx - sgx * sgx / sw) * 256 / esc, jyy = (gyy - sgy * sgy / sw) * 256 / esc, jxy = (gxy - sgx * sgy / sw) * 256 / esc;   /* 1/m^2, q16 */
        P->cota_mm = 0;
        if (jxx > 0 && jyy > 0 && jxx < ((int64_t)1 << 30) && jyy < ((int64_t)1 << 30)) {
            int64_t det = jxx * jyy - jxy * jxy;
            if (det > 0) { int64_t tr = ((jxx + jyy) << 32) / det; if (tr < ((int64_t)1 << 40)) P->cota_mm = obs_pos_raiz((uint64_t)(tr * 1000000 >> 16)); }   /* traza de J^-1, en m^2 q16 */
        }
    }
    /* un ancla que ya no encaja. Dentro del ajuste no se veria: una que esta mal arrastra el sitio hacia donde ella dice, y parte de
     * su error se reparte entre las demas. Por eso cada segundo se mira una, por turno, aparte: se busca el sitio SIN ella y se ve
     * cuanto se aparta de lo que deberia oirse alli. Cinco veces seguidas por encima de 3,5 s, y encajando bien las demas: se aparta */
    int cand = -1;
    if (nu >= 4) {
        int t = -1; for (uint32_t k = 1; k <= na && t < 0; k++) { uint32_t i = (P->turno + k) % na; if (vale(&a[i])) t = (int)i; }
        P->turno = (uint8_t)t;
        a[t].movida = 1;
        int64_t qm = 0, sm = 0; int32_t bx = P->x, by = P->y; int h2 = 0;
        for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
            int32_t x = x0 + i * celda + celda / 2, y = y0 + j * celda + celda / 2; int64_t Ab, Db; int64_t q = q_de(P, a, na, x, y, P->planta, &Ab, &Db, 0);
            if (!h2 || q < qm) { qm = q; bx = x; by = y; sm = Ab / Db; h2 = 1; }
        }
        a[t].movida = 0;
        uint32_t dt; int32_t rl = a[t].rssi_q8 - espera(P, &a[t], bx, by, P->planta, &dt) - (int32_t)sm;
        a[t].z_q8 = (int32_t)((int64_t)rl * obs_pos_raiz((uint64_t)peso(P, &a[t], dt)) >> 12);       /* ri raiz(wi): q8 por q12 */
        int32_t az = a[t].z_q8 < 0 ? -a[t].z_q8 : a[t].z_q8;
        if (az > 896 && qm / (int64_t)(n > 3 ? n - 3 : 1) <= 640) { if (a[t].mal_s < 0xFFFF) a[t].mal_s++; } else a[t].mal_s = 0;
        if (a[t].mal_s >= 5) {                                           /* y solo si es la que peor encaja de todas: una mala hace parecer malas a las demas */
            cand = t;
            for (uint32_t i = 0; i < na; i++) if (vale(&a[i]) && (a[i].z_q8 < 0 ? -a[i].z_q8 : a[i].z_q8) > az) cand = -1;
        }
    }
    for (uint32_t i = 0; i < na; i++) {                                    /* las apartadas: lo suyo ya se mide sin ellas. Un minuto encajando, y vuelven */
        struct obs_ancla *e = &a[i]; if (!e->oida || !e->movida) continue;
        e->z_q8 += ((int32_t)((int64_t)e->res_q8 * obs_pos_raiz((uint64_t)peso(P, e, e->d_mm ? e->d_mm : 300)) >> 12) - e->z_q8) / 8;
        if ((e->z_q8 < 0 ? -e->z_q8 : e->z_q8) < 512) { if (e->bien_s < 0xFFFF) e->bien_s++; } else e->bien_s = 0;
        if (e->bien_s >= 60) { e->movida = 0; e->mal_s = 0; e->bien_s = 0; P->pasos = 0; }
    }
    if (cand >= 0) { for (uint32_t i = 0; i < na; i++) { a[i].mal_s = 0; if (!a[i].movida) a[i].z_q8 = 0; } a[cand].movida = 1; a[cand].bien_s = 0; P->pasos = 0; P->listo = 1; return 1; }   /* la rejilla empieza de nuevo sin ella */
    /* si lo de ahora apunta lejos de donde se creia estar varias veces seguidas, es que el equipo se ha movido: se empieza de nuevo */
    {
        int64_t dx = (int64_t)mlx - P->x, dy = (int64_t)mly - P->y;
        if (obs_pos_raiz((uint64_t)(dx * dx + dy * dy)) > P->r95 + 2u * (uint32_t)celda + 2000u) P->salto++; else P->salto = 0;
        if (P->salto >= 4) { P->salto = 0; P->pasos = 0; P->listo = 1; return 1; }
    }
    P->pasos++; P->listo = 1;
    return 1;
}

/* ------------------------------------------------------------------ sitios con nombre */
#define SUELO_Q4  (-92 * 16)                   /* por debajo de esto no se oye */
#define FUERTE_Q4 (-84 * 16)                   /* lo que se oye por encima de esto no puede faltar sin que se note */
static int busca_h(const struct obs_huella *h, uint8_t tipo, const uint8_t id[6]) { for (uint32_t k = 0; k < h->n && k < OBS_SITIO_E; k++) if (h->e[k].tipo == tipo && id_igual(h->e[k].id, id)) return (int)k; return -1; }
static int igual_txt(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int obs_sitio_pon(struct obs_sitios *s, const char *nombre, const struct obs_huella *h, int con_pos, int32_t x, int32_t y)
{
    if (!nombre || !nombre[0] || !h->n) return -1;
    uint32_t k = 0; while (k < s->n && k < OBS_SITIOS && !igual_txt(s->s[k].nombre, nombre)) k++;
    if (k >= OBS_SITIOS) return -1;
    struct obs_sitio *t = &s->s[k];
    if (k == s->n) {
        pon0(t, sizeof *t); uint32_t i = 0; for (; i + 1 < sizeof t->nombre && nombre[i] && nombre[i] != '\n'; i++) t->nombre[i] = nombre[i];
        t->h = *h; if (t->h.n > OBS_SITIO_E) t->h.n = OBS_SITIO_E;
        t->veces = 1; t->con_pos = con_pos != 0; t->x = x; t->y = y; s->n++;
        return (int)k;
    }
    int v = t->veces < 20 ? t->veces : 20;                               /* media con lo anterior (lo viejo acaba pesando 20 veces) */
    for (uint32_t i = 0; i < h->n && i < OBS_SITIO_E; i++) {
        int q = busca_h(&t->h, h->e[i].tipo, h->e[i].id);
        if (q >= 0) t->h.e[q].med_q4 = (int16_t)div_suelo((int64_t)t->h.e[q].med_q4 * v + h->e[i].med_q4, v + 1);
        else if (t->h.n < OBS_SITIO_E) t->h.e[t->h.n++] = h->e[i];
    }
    if (con_pos) { if (t->con_pos) { t->x = (int32_t)div_suelo((int64_t)t->x * v + x, v + 1); t->y = (int32_t)div_suelo((int64_t)t->y * v + y, v + 1); } else { t->x = x; t->y = y; t->con_pos = 1; } }
    if (t->veces < 0xFFFF) t->veces++;
    return (int)k;
}
void obs_sitio_quita(struct obs_sitios *s, uint32_t k)
{
    if (k >= s->n || k >= OBS_SITIOS) return;
    for (uint32_t i = k; i + 1 < s->n && i + 1 < OBS_SITIOS; i++) s->s[i] = s->s[i + 1];
    s->n--;
}
/* Q (q8) de lo de ahora (z) si se estuviera donde se tomo la huella m */
static int64_t q_huella(const struct obs_huella *m, const struct obs_huella *z, int32_t sigma_q8, uint32_t *no, int64_t *s2o)
{
    int64_t s1 = 0, s2 = 0, sig2 = (int64_t)(sigma_q8 < 64 ? 64 : sigma_q8) * (sigma_q8 < 64 ? 64 : sigma_q8); uint32_t n = 0;
    for (uint32_t k = 0; k < m->n && k < OBS_SITIO_E; k++) {
        int q = busca_h(z, m->e[k].tipo, m->e[k].id); int64_t r;
        if (q >= 0) r = ((int64_t)z->e[q].med_q4 - m->e[k].med_q4) * 16;
        else if (m->e[k].med_q4 > FUERTE_Q4) r = ((int64_t)SUELO_Q4 - m->e[k].med_q4) * 16;
        else continue;
        s1 += r; s2 += r * r; n++;
    }
    for (uint32_t k = 0; k < z->n && k < OBS_SITIO_E; k++) if (z->e[k].med_q4 > FUERTE_Q4 && busca_h(m, z->e[k].tipo, z->e[k].id) < 0) { int64_t r = ((int64_t)z->e[k].med_q4 - SUELO_Q4) * 16; s1 += r; s2 += r * r; n++; }
    if (no) *no = n;
    if (s2o) *s2o = s2;
    if (!n) return (int64_t)1 << 30;
    return (s2 - s1 * s1 * 256 / ((int64_t)n * 256 + sig2 * 256 / (768 * 768))) * 256 / sig2;   /* lo comun, con sb = 3 dB */
}
int obs_sitio_reconoce(const struct obs_sitios *s, const struct obs_huella *z, int32_t sigma_q8, int *mil, int32_t *rms_q8)
{
    int64_t q[OBS_SITIOS + 1], qmin; int mejor = -1; uint32_t ns = s->n > OBS_SITIOS ? OBS_SITIOS : s->n;
    if (mil) *mil = 0;
    if (rms_q8) *rms_q8 = 0;
    if (!ns || z->n < 2) return -1;
    q[ns] = (int64_t)(z->n > OBS_SITIO_E ? OBS_SITIO_E : z->n) * 655; qmin = q[ns];    /* ninguno de ellos: 1,6 s de error en cada emisor (8 dB) */
    for (uint32_t k = 0; k < ns; k++) { q[k] = q_huella(&s->s[k].h, z, sigma_q8, 0, 0); if (q[k] < qmin) qmin = q[k]; }
    uint64_t W = 0, wm = 0;
    for (uint32_t k = 0; k <= ns; k++) { int64_t d = (q[k] - qmin) / 2; uint64_t w = d > 4095 ? 0 : obs_pos_exp_q24((uint32_t)d); W += w; if (k < ns && w > wm) { wm = w; mejor = (int)k; } }
    if (mejor < 0 || !W || q[mejor] >= q[ns]) return -1;
    if (mil) *mil = (int)(wm * 1000 / W);
    if (rms_q8) { uint32_t n = 0; int64_t s2 = 0; (void)q_huella(&s->s[mejor].h, z, sigma_q8, &n, &s2); *rms_q8 = (int32_t)obs_pos_raiz((uint64_t)(s2 / (n ? n : 1))); }
    return mejor;
}

/* ------------------------------------------------------------------ el texto que se guarda */
struct sal { char *o; uint32_t cap, p; int mal; };
static void sc(struct sal *s, char c) { if (s->p + 1 < s->cap) s->o[s->p++] = c; else s->mal = 1; }
static void st(struct sal *s, const char *t) { while (*t) sc(s, *t++); }
static void sn(struct sal *s, int64_t v) { char b[24]; int k = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) sc(s, '-'); do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u); while (k) sc(s, b[--k]); }
static void sid(struct sal *s, const uint8_t id[6]) { static const char H[] = "0123456789abcdef"; for (int k = 0; k < 6; k++) { sc(s, H[id[k] >> 4]); sc(s, H[id[k] & 15]); if (k < 5) sc(s, ':'); } }
static char l_tipo(uint8_t t) { return t == OBS_T_WIFI ? 'W' : t == OBS_T_BT_CLASICO ? 'C' : t == OBS_T_BT_LE ? 'L' : 0; }
static uint8_t tipo_l(char c) { return c == 'W' ? OBS_T_WIFI : c == 'C' ? OBS_T_BT_CLASICO : c == 'L' ? OBS_T_BT_LE : 0; }
uint32_t obs_lugar_pos_guarda(const struct obs_lugar_pos *l, char *o, uint32_t cap)
{
    struct sal s = { o, cap, 0, 0 }; if (!cap) return 0;
    for (uint32_t k = 0; k < l->na && k < OBS_ANCLAS_G; k++) {
        const struct obs_ancla_g *a = &l->a[k]; if (!l_tipo(a->tipo)) continue;
        st(&s, "A "); sc(&s, l_tipo(a->tipo)); sc(&s, ' '); sid(&s, a->id); sc(&s, ' '); sn(&s, a->planta); sc(&s, ' '); sn(&s, a->usar != 0); sc(&s, ' '); sn(&s, a->p0_q8); sc(&s, '\n');
    }
    for (uint32_t k = 0; k < l->nz && k < OBS_ALTOS_G; k++) {
        const struct obs_alto_g *a = &l->z[k]; if (!l_tipo(a->tipo) || !a->ok) continue;
        st(&s, "Z "); sc(&s, l_tipo(a->tipo)); sc(&s, ' '); sid(&s, a->id); sc(&s, ' '); sn(&s, a->z); sc(&s, ' '); sn(&s, a->ok); sc(&s, '\n');
    }
    for (uint32_t k = 0; k < l->s.n && k < OBS_SITIOS; k++) {
        const struct obs_sitio *t = &l->s.s[k];
        st(&s, "H "); sn(&s, t->x); sc(&s, ' '); sn(&s, t->y); sc(&s, ' '); sn(&s, t->con_pos != 0); sc(&s, ' '); sn(&s, t->veces); sc(&s, ' ');
        for (uint32_t i = 0; i < sizeof t->nombre && t->nombre[i]; i++) sc(&s, t->nombre[i] == '\n' ? ' ' : t->nombre[i]);
        sc(&s, '\n');
        for (uint32_t i = 0; i < t->h.n && i < OBS_SITIO_E; i++) { if (!l_tipo(t->h.e[i].tipo)) continue; st(&s, "h "); sc(&s, l_tipo(t->h.e[i].tipo)); sc(&s, ' '); sid(&s, t->h.e[i].id); sc(&s, ' '); sn(&s, t->h.e[i].med_q4); sc(&s, '\n'); }
    }
    if (s.mal) { o[0] = 0; return 0; }
    o[s.p] = 0;
    return s.p;
}
struct ent { const char *t; uint32_t n, p; };
static int e_c(struct ent *e, char c) { if (e->p < e->n && e->t[e->p] == c) { e->p++; return 1; } return 0; }
static int e_n(struct ent *e, int64_t lo, int64_t hi, int64_t *v)
{
    int neg = e_c(e, '-'), hay = 0; int64_t u = 0;
    while (e->p < e->n && e->t[e->p] >= '0' && e->t[e->p] <= '9' && u < ((int64_t)1 << 40)) { u = u * 10 + (e->t[e->p++] - '0'); hay = 1; }
    if (!hay) return 0;
    if (neg) u = -u;
    if (u < lo || u > hi) return 0;
    *v = u; return 1;
}
static int e_id(struct ent *e, uint8_t id[6])
{
    for (int k = 0; k < 6; k++) {
        int v = 0;
        for (int j = 0; j < 2; j++) { if (e->p >= e->n) return 0; char c = e->t[e->p++]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return 0; v = v * 16 + d; }
        id[k] = (uint8_t)v; if (k < 5 && !e_c(e, ':')) return 0;
    }
    return 1;
}
struct obs_ancla_g *obs_ancla_g_de(struct obs_lugar_pos *l, uint8_t tipo, const uint8_t id[6], int crea)
{
    for (uint32_t k = 0; k < l->na && k < OBS_ANCLAS_G; k++) if (l->a[k].tipo == tipo && id_igual(l->a[k].id, id)) return &l->a[k];
    if (!crea || l->na >= OBS_ANCLAS_G || !l_tipo(tipo)) return 0;
    struct obs_ancla_g *a = &l->a[l->na++]; pon0(a, sizeof *a); a->tipo = tipo; for (int k = 0; k < 6; k++) a->id[k] = id[k];
    a->usar = 1;
    return a;
}
struct obs_alto_g *obs_alto_g_de(struct obs_lugar_pos *l, uint8_t tipo, const uint8_t id[6], int crea)
{
    for (uint32_t k = 0; k < l->nz && k < OBS_ALTOS_G; k++) if (l->z[k].tipo == tipo && id_igual(l->z[k].id, id)) return &l->z[k];
    if (!crea || l->nz >= OBS_ALTOS_G || !l_tipo(tipo)) return 0;
    struct obs_alto_g *a = &l->z[l->nz++]; pon0(a, sizeof *a); a->tipo = tipo; for (int k = 0; k < 6; k++) a->id[k] = id[k];
    return a;
}
void obs_lugar_pos_lee(struct obs_lugar_pos *l, const char *t, uint32_t n)
{
    pon0(l, sizeof *l); struct obs_sitio *act = 0;
    for (uint32_t p = 0; p < n; ) {
        uint32_t f = p; while (f < n && t[f] != '\n') f++;
        struct ent e = { t + p, f - p, 0 }; int64_t v[5]; uint8_t id[6];
        if (e.n >= 2 && (e.t[0] == 'A' || e.t[0] == 'h' || e.t[0] == 'Z') && e.t[1] == ' ') {
            char q = e.t[0]; e.p = 2; uint8_t tp = e.p < e.n ? tipo_l(e.t[e.p]) : 0; e.p++;
            if (tp && e_c(&e, ' ') && e_id(&e, id) && e_c(&e, ' ')) {
                if (q == 'A') {
                    if (e_n(&e, -1, 1, &v[0]) && e_c(&e, ' ') && e_n(&e, 0, 1, &v[1]) && e_c(&e, ' ') && e_n(&e, -120 * 256, 30 * 256, &v[2]) && e.p == e.n) {
                        struct obs_ancla_g *a = obs_ancla_g_de(l, tp, id, 1); if (a) { a->planta = (int8_t)v[0]; a->usar = (uint8_t)v[1]; a->p0_q8 = (int32_t)v[2]; }
                    }
                } else if (q == 'Z') {
                    if (e_n(&e, -20000, 20000, &v[0]) && e_c(&e, ' ') && e_n(&e, 1, 2, &v[1]) && e.p == e.n) { struct obs_alto_g *a = obs_alto_g_de(l, tp, id, 1); if (a) { a->z = (int32_t)v[0]; a->ok = (uint8_t)v[1]; } }
                } else if (act && act->h.n < OBS_SITIO_E && e_n(&e, -130 * 16, 30 * 16, &v[0]) && e.p == e.n && busca_h(&act->h, tp, id) < 0) {
                    act->h.e[act->h.n].tipo = tp; for (int k = 0; k < 6; k++) act->h.e[act->h.n].id[k] = id[k];
                    act->h.e[act->h.n++].med_q4 = (int16_t)v[0];
                }
            }
        } else if (e.n >= 2 && e.t[0] == 'H' && e.t[1] == ' ') {
            e.p = 2; act = 0;
            if (l->s.n < OBS_SITIOS && e_n(&e, -1000000, 1000000, &v[0]) && e_c(&e, ' ') && e_n(&e, -1000000, 1000000, &v[1]) && e_c(&e, ' ') && e_n(&e, 0, 1, &v[2]) && e_c(&e, ' ') && e_n(&e, 1, 0xFFFF, &v[3]) && e_c(&e, ' ') && e.p < e.n) {
                act = &l->s.s[l->s.n++]; pon0(act, sizeof *act); act->x = (int32_t)v[0]; act->y = (int32_t)v[1]; act->con_pos = (uint8_t)v[2]; act->veces = (uint16_t)v[3];
                uint32_t i = 0; for (; i + 1 < sizeof act->nombre && e.p < e.n; i++) act->nombre[i] = e.t[e.p++];
            }
        }
        p = f + 1;
    }
}

/* ------------------------------------------------------------------ situar en el mapa */
uint32_t obs_geo_pide(const struct obs_geo_ap *a, uint32_t n, char *o, uint32_t cap)
{
    struct sal s = { o, cap, 0, 0 }; if (!cap || n < 2) return 0;
    st(&s, "{\"considerIp\":false,\"wifiAccessPoints\":[");
    for (uint32_t k = 0; k < n; k++) { if (k) sc(&s, ','); st(&s, "{\"macAddress\":\""); sid(&s, a[k].id); st(&s, "\",\"signalStrength\":"); sn(&s, a[k].rssi); sc(&s, '}'); }
    st(&s, "]}");
    if (s.mal) { o[0] = 0; return 0; }
    o[s.p] = 0;
    return s.p;
}
/* el numero que sigue a "clave": con decimales, en millonesimas */
static int geo_num(const char *t, uint32_t n, const char *clave, int64_t *v)
{
    uint32_t lc = 0; while (clave[lc]) lc++;
    for (uint32_t p = 0; p + lc + 2 <= n; p++) {
        if (t[p] != '"') continue;
        uint32_t k = 0; while (k < lc && t[p + 1 + k] == clave[k]) k++;
        if (k < lc || t[p + 1 + lc] != '"') continue;
        uint32_t q = p + lc + 2; while (q < n && (t[q] == ' ' || t[q] == ':' || t[q] == '\t' || t[q] == '\n' || t[q] == '\r')) q++;
        int neg = 0, hay = 0, dec = -1; int64_t u = 0;
        if (q < n && t[q] == '-') { neg = 1; q++; }
        for (; q < n; q++) {
            if (t[q] >= '0' && t[q] <= '9') { if (dec < 6) { if (u > ((int64_t)1 << 40)) return 0; u = u * 10 + (t[q] - '0'); if (dec >= 0) dec++; } hay = 1; }
            else if (t[q] == '.' && dec < 0) dec = 0;
            else break;
        }
        if (!hay) return 0;
        for (int d = dec < 0 ? 0 : dec; d < 6; d++) u *= 10;
        *v = neg ? -u : u; return 1;
    }
    return 0;
}
int obs_geo_lee(const char *t, uint32_t n, int32_t *lat, int32_t *lon, uint32_t *margen)
{
    int64_t a, b, m = 0;
    if (!geo_num(t, n, "lat", &a) || !geo_num(t, n, "lng", &b)) return 0;
    if (a < -90000000 || a > 90000000 || b < -180000000 || b > 180000000 || (!a && !b)) return 0;
    if (!geo_num(t, n, "accuracy", &m) || m < 0) m = 0;
    *lat = (int32_t)a; *lon = (int32_t)b; *margen = m / 1000000 > 1000000 ? 1000000u : (uint32_t)(m / 1000000);
    return 1;
}
