/* SOMA_617_TACTIL: pantallas tactiles por USB HID (ver tactil.h). Descriptor de informe: HID 1.11, 6.2.2; uso de los
 * digitalizadores: HID Usage Tables, pagina 0x0D (Touch Screen 0x04, Finger 0x22, Tip Switch 0x42, Contact Identifier 0x51,
 * Contact Count 0x54, Device Configuration 0x0E, Input Mode 0x52). */
#include "tactil.h"

#define U(p, u) (((uint32_t)(p) << 16) | (u))
#define U_TOUCHSCREEN U(0x0D, 0x04)
#define U_DEVCONF     U(0x0D, 0x0E)
#define U_FINGER      U(0x0D, 0x22)
#define U_TIP         U(0x0D, 0x42)
#define U_CID         U(0x0D, 0x51)
#define U_CCOUNT      U(0x0D, 0x54)
#define U_INMODE      U(0x0D, 0x52)
#define U_POINTER     U(0x01, 0x01)
#define U_MOUSE       U(0x01, 0x02)
#define U_X           U(0x01, 0x30)
#define U_Y           U(0x01, 0x31)
#define U_WHEEL       U(0x01, 0x38)

static void cero(void *p, uint32_t n) { uint8_t *q = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) q[i] = 0; }

int tactil_mapa(const uint8_t *d, uint32_t n, struct tactil_mapa *m)
{
    cero(m, sizeof *m);
    struct glob { uint32_t page; int32_t lmin, lmax; uint32_t rsize, rcount, rid; } g = { 0, 0, 0, 0, 0, 0 }, pila[4];
    int np = 0;
    uint32_t us[32]; int nu = 0; uint32_t umin = 0, umax = 0; int rango = 0;
    uint32_t col_uso[8]; int nc = 0;
    static uint16_t off[256], foff[256];
    for (int i = 0; i < 256; i++) { off[i] = 0; foff[i] = 0; }
    int dedo = -1, ndedos = 0, touch_rid = -1, abs_rid = -1;
    struct tactil_mapa ab; cero(&ab, sizeof ab);        /* el puntero absoluto, aparte (si no hay dedos) */
    int32_t axmin = 0, axmax = 0, aymin = 0, aymax = 0; int ax = 0, ay = 0;
    uint32_t i = 0;
    while (i < n) {
        uint8_t b = d[i];
        if (b == 0xFE) { if (i + 2 >= n) break; i += 3u + d[i + 1]; continue; }   /* elemento largo: no se usa */
        uint32_t sz = b & 3; if (sz == 3) sz = 4;
        if (i + 1 + sz > n) break;
        uint32_t v = 0; for (uint32_t k = 0; k < sz; k++) v |= (uint32_t)d[i + 1 + k] << (8 * k);
        int32_t sv = sz == 1 ? (int8_t)v : sz == 2 ? (int16_t)v : (int32_t)v;
        uint8_t tipo = (b >> 2) & 3, tag = b >> 4;
        i += 1 + sz;
        if (tipo == 1) {                                                  /* global */
            switch (tag) {
            case 0: g.page = v; break;
            case 1: g.lmin = sv; break;
            case 2: g.lmax = sv; if (g.lmax < g.lmin) g.lmax = (int32_t)v; break;   /* maximos sin signo (0..4095 en 12 bits, etc.) */
            case 7: g.rsize = v; break;
            case 8: g.rid = v & 0xFF; break;
            case 9: g.rcount = v; break;
            case 10: if (np < 4) pila[np++] = g; break;
            case 11: if (np) g = pila[--np]; break;
            }
            continue;
        }
        if (tipo == 2) {                                                  /* local */
            uint32_t u = sz == 4 ? v : U(g.page, v);
            if (tag == 0) { if (nu < 32) us[nu++] = u; }
            else if (tag == 1) { umin = u; rango = 1; }
            else if (tag == 2) { umax = u; rango = 1; }
            continue;
        }
        if (tipo != 0) continue;
        uint32_t uso0 = nu ? us[0] : rango ? umin : 0;
        if (tag == 10) {                                                  /* Collection */
            if (nc < 8) col_uso[nc++] = uso0;
            if (uso0 == U_FINGER && nc >= 2 && col_uso[0] == U_TOUCHSCREEN) dedo = ndedos < TAC_DEDOS ? ndedos++ : -1;
        } else if (tag == 12) {                                           /* End Collection */
            if (nc) { nc--; if (col_uso[nc] == U_FINGER) dedo = -1; }
        } else if (tag == 8 || tag == 11) {                               /* Input / Feature */
            uint16_t *o = tag == 8 ? off : foff;
            uint32_t app = nc ? col_uso[0] : 0;
            for (uint32_t k = 0; k < g.rcount && k < 64; k++) {
                uint32_t u = rango ? (umin + k > umax ? umax : umin + k) : nu ? us[k < (uint32_t)nu ? k : (uint32_t)nu - 1] : 0;
                uint16_t fo = (uint16_t)(o[g.rid] + k * g.rsize); uint8_t fs = (uint8_t)(g.rsize > 32 ? 32 : g.rsize);
                if (v & 1) {                                              /* constante: relleno... salvo los campos de un dedo con su uso */
                    /* SOMA_637_TACTIL_REAL: la Melfas/LG de los ThinkPad declara el Contact ID constante (firmware mal escrito; Linux:
                     * MT_QUIRK_FIX_CONST_CONTACT_ID). Si un campo de un dedo tiene uso de dedo, se lee como variable. */
                    int de_dedo = tag == 8 && app == U_TOUCHSCREEN && (dedo >= 0 || u == U_CCOUNT) && (u == U_TIP || u == U_CID || u == U_X || u == U_Y || u == U_CCOUNT);
                    if (!de_dedo) continue;
                    if (u == U_CID) m->cid_cte = 1;
                }
                if (tag == 11) {
                    if (u == U_INMODE && app == U_DEVCONF && !m->modo_ok) { m->modo_ok = 1; m->modo_id = (uint8_t)g.rid; m->modo_off = fo; m->modo_sz = fs; }
                    continue;
                }
                if (app == U_TOUCHSCREEN) {
                    if (dedo >= 0 && (touch_rid < 0 || (int)g.rid == touch_rid)) {
                        struct tac_campo c = { fo, fs, 1 };
                        if (u == U_TIP && !m->d[dedo].tip.ok) m->d[dedo].tip = c;
                        else if (u == U_CID && !m->d[dedo].cid.ok) m->d[dedo].cid = c;
                        else if (u == U_X && !m->d[dedo].x.ok) { m->d[dedo].x = c; if (!dedo) { m->xmin = g.lmin; m->xmax = g.lmax; } touch_rid = (int)g.rid; }
                        else if (u == U_Y && !m->d[dedo].y.ok) { m->d[dedo].y = c; if (!dedo) { m->ymin = g.lmin; m->ymax = g.lmax; } }
                    } else if (u == U_CCOUNT && !m->cuenta.ok && (touch_rid < 0 || (int)g.rid == touch_rid)) { m->cuenta.off = fo; m->cuenta.sz = fs; m->cuenta.ok = 1; }
                } else if ((app == U_MOUSE || app == U_POINTER) && (abs_rid < 0 || (int)g.rid == abs_rid)) {
                    struct tac_campo c = { fo, fs, 1 };
                    if (u == U_X && !(v & 4) && !ab.d[0].x.ok) { ab.d[0].x = c; axmin = g.lmin; axmax = g.lmax; ax = 1; abs_rid = (int)g.rid; }
                    else if (u == U_Y && !(v & 4) && !ab.d[0].y.ok) { ab.d[0].y = c; aymin = g.lmin; aymax = g.lmax; ay = 1; }
                    else if (u == U_WHEEL && (v & 4) && !ab.rueda.ok) ab.rueda = c;
                    else if ((u >> 16) == 9 && fs == 1 && !ab.bt.ok) { ab.bt.off = fo; ab.bt.sz = (uint8_t)(g.rcount - k > 8 ? 8 : g.rcount - k); ab.bt.ok = 1; }
                }
            }
            o[g.rid] = (uint16_t)(o[g.rid] + g.rsize * g.rcount);
        }
        nu = 0; rango = 0; umin = umax = 0;                               /* los locales acaban con cada elemento principal */
    }
    /* dedos completos (con X e Y) */
    int k = 0;
    for (int j = 0; j < ndedos; j++) if (m->d[j].x.ok && m->d[j].y.ok) { if (k != j) m->d[k] = m->d[j]; k++; }
    m->n = (uint8_t)k;
    if (k && touch_rid >= 0 && m->xmax > m->xmin && m->ymax > m->ymin) {
        m->tipo = TAC_MULTI; m->id = (uint8_t)touch_rid; m->bytes = (uint16_t)((off[touch_rid] + 7) / 8);
        if (m->modo_ok) m->modo_bytes = (uint16_t)((foff[m->modo_id] + 7) / 8);
        if (ax && ay && axmax > axmin && aymax > aymin && abs_rid > 0 && abs_rid != touch_rid) {   /* SOMA_637: y su raton de emulacion */
            m->alt_ok = 1; m->alt_id = (uint8_t)abs_rid; m->alt_x = ab.d[0].x; m->alt_y = ab.d[0].y; m->alt_bt = ab.bt;
            m->alt_xmin = axmin; m->alt_xmax = axmax; m->alt_ymin = aymin; m->alt_ymax = aymax; m->alt_bytes = (uint16_t)((off[abs_rid] + 7) / 8);
        }
        return 1;
    }
    if (ax && ay && axmax > axmin && aymax > aymin) {
        uint8_t mo = m->modo_ok, mi = m->modo_id; uint16_t moff = m->modo_off; uint8_t ms = m->modo_sz;
        *m = ab; m->modo_ok = mo; m->modo_id = mi; m->modo_off = moff; m->modo_sz = ms; m->modo_ok = 0;   /* sin dedos no hace falta el modo */
        m->tipo = TAC_ABS; m->n = 1; m->id = (uint8_t)abs_rid; m->xmin = axmin; m->xmax = axmax; m->ymin = aymin; m->ymax = aymax;
        m->bytes = (uint16_t)((off[abs_rid] + 7) / 8);
        return 1;
    }
    cero(m, sizeof *m);
    return 0;
}

uint32_t tactil_informe_modo(const struct tactil_mapa *m, uint8_t *o, uint32_t cap)
{
    if (!m->modo_ok || !m->modo_bytes) return 0;
    uint32_t pre = m->modo_id ? 1u : 0u, n = pre + m->modo_bytes;
    if (n > cap) return 0;
    for (uint32_t i = 0; i < n; i++) o[i] = 0;
    if (pre) o[0] = m->modo_id;
    uint32_t v = 2;                                                       /* 2 = multitactil (0 = raton, 3 = panel tactil) */
    for (uint32_t b = 0; b < m->modo_sz && b < 32; b++) if (v & (1u << b)) { uint32_t p = m->modo_off + b; o[pre + p / 8] |= (uint8_t)(1u << (p % 8)); }
    return n;
}

static uint32_t bits(const uint8_t *r, uint32_t len, struct tac_campo c)
{
    uint32_t v = 0;
    for (uint32_t b = 0; b < c.sz; b++) { uint32_t p = c.off + b; if (p / 8 >= len) break; if (r[p / 8] & (1u << (p % 8))) v |= 1u << b; }
    return v;
}
static uint16_t norm(uint32_t v, int32_t mn, int32_t mx)
{
    int64_t x = (int64_t)(int32_t)v; if (x < mn) x = mn; if (x > mx) x = mx;
    return (uint16_t)(((x - mn) * 65535 + (mx - mn) / 2) / (mx - mn));
}

int tactil_informe(const struct tactil_mapa *m, struct tactil_acum *a, const uint8_t *r, uint32_t len, struct tactil_marco *f)
{
    if (!m->tipo) return 0;
    if (m->tipo == TAC_MULTI && m->alt_ok && m->id && len && r[0] == m->alt_id) {   /* SOMA_637: el raton de emulacion de la pantalla */
        if (len - 1 < m->alt_bytes) return 0;
        r++; len--;
        cero(f, sizeof *f);
        f->absoluto = 1; f->n = 1; f->c[0].toca = 1;
        f->c[0].x = norm(bits(r, len, m->alt_x), m->alt_xmin, m->alt_xmax); f->c[0].y = norm(bits(r, len, m->alt_y), m->alt_ymin, m->alt_ymax);
        if (m->alt_bt.ok) f->botones = (uint8_t)bits(r, len, (struct tac_campo){ m->alt_bt.off, m->alt_bt.sz, 1 });
        return 1;
    }
    if (m->id) { if (!len || r[0] != m->id) return 0; r++; len--; }
    if (len < m->bytes) return 0;
    if (m->tipo == TAC_ABS) {
        cero(f, sizeof *f);
        f->absoluto = 1; f->n = 1; f->c[0].toca = 1;
        f->c[0].x = norm(bits(r, len, m->d[0].x), m->xmin, m->xmax); f->c[0].y = norm(bits(r, len, m->d[0].y), m->ymin, m->ymax);
        if (m->bt.ok) f->botones = (uint8_t)bits(r, len, (struct tac_campo){ m->bt.off, m->bt.sz, 1 });
        if (m->rueda.ok) { uint32_t w = bits(r, len, m->rueda); int32_t s = (m->rueda.sz < 32 && (w >> (m->rueda.sz - 1)) & 1) ? (int32_t)(w | ~((1u << m->rueda.sz) - 1)) : (int32_t)w; f->rueda = (int8_t)(s > 7 ? 7 : s < -7 ? -7 : s); }
        return 1;
    }
    uint32_t cuenta = m->cuenta.ok ? bits(r, len, m->cuenta) : 0;
    if (cuenta || !a->esperados) {                                        /* empieza un fotograma */
        cero(&a->f, sizeof a->f);
        a->esperados = (uint8_t)(cuenta > TAC_DEDOS ? TAC_DEDOS : cuenta);
    }
    uint32_t toma = m->n;
    if (a->esperados) { uint32_t faltan = a->esperados > a->f.n ? a->esperados - a->f.n : 0; if (toma > faltan) toma = faltan; }
    for (uint32_t k = 0; k < toma && a->f.n < TAC_DEDOS; k++) {
        struct tactil_contacto *c = &a->f.c[a->f.n];
        c->toca = m->d[k].tip.ok ? (uint8_t)(bits(r, len, m->d[k].tip) & 1) : 1;
        c->id = m->d[k].cid.ok ? (uint16_t)bits(r, len, m->d[k].cid) : (uint16_t)k;
        c->x = norm(bits(r, len, m->d[k].x), m->xmin, m->xmax); c->y = norm(bits(r, len, m->d[k].y), m->ymin, m->ymax);
        a->f.n++;
    }
    if (a->esperados && a->f.n < a->esperados) return 0;                  /* faltan informes de este fotograma (modo hibrido) */
    cero(f, sizeof *f);
    for (uint32_t k = 0; k < a->f.n; k++) if (a->f.c[k].toca) f->c[f->n++] = a->f.c[k];
    a->esperados = 0; a->f.n = 0;
    return 1;
}

/* ---------------------------------------------------------------- gestos */
#define T_LARGO   600u    /* ms: mantener pulsado = clic derecho */
#define T_DOS     350u    /* ms: un toque con dos dedos */
#define MUEVE     14      /* px: a partir de aqui ya no es un toque sino un arrastre */
#define PASO      40      /* px por muesca de rueda */
/* SOMA_910_TACTIL_DESLIZA: desplazar con un dedo */
#define V_MIN     (250 * 16)    /* px/s * 16: soltar mas despacio no deja inercia */
#define V_MAX     (6000 * 16)   /* px/s * 16: tope de la inercia */
#define V_PARA    (25 * 16)     /* px/s * 16: la inercia se acaba */
#define T_QUIETO  90u           /* ms: si el dedo llevaba esto parado al soltar, no hay inercia */
enum { G_NADA = 0, G_ESPERA, G_ARRASTRE, G_LARGO, G_DOS, G_FIN, G_DESLIZA, G_LARGO_DES, G_INERCIA, G_PINZA };
/* SOMA_1334_PINZA: dos dedos son una pinza cuando lo que los separa cambia PINZA_MIN px y mas de lo que se han movido los dos juntos; o el doble, si a la vez se
 * llevan la pagina (entonces vale con que cambie la mitad de lo que se han movido). Por debajo es el temblor de un toque o de un desplazamiento con dos dedos */
#define PINZA_MIN 16

void tactil_gesto_init(struct tactil_gesto *g, uint32_t ancho, uint32_t alto)
{
    cero(g, sizeof *g);
    g->ancho = ancho ? ancho : 1; g->alto = alto ? alto : 1;
}
static void pon_d(struct tactil_gesto *g, int32_t x, int32_t y, uint8_t bt, int8_t rueda, int32_t dx, int32_t dy)
{
    uint32_t f = (g->fin + 1) % TAC_COLA;
    if (f == g->ini) {                                                    /* llena: un desplazamiento se suma al ultimo; lo demas se pierde */
        uint32_t u = (g->fin + TAC_COLA - 1) % TAC_COLA;
        if ((dx || dy) && (g->cola[u].desx || g->cola[u].desy) && !bt && !g->cola[u].botones) {
            int32_t ax = g->cola[u].desx + dx, ay = g->cola[u].desy + dy;
            g->cola[u].desx = (int16_t)(ax > 32767 ? 32767 : ax < -32767 ? -32767 : ax);
            g->cola[u].desy = (int16_t)(ay > 32767 ? 32767 : ay < -32767 ? -32767 : ay);
        }
        return;
    }
    if (dx > 32767) dx = 32767;
    if (dx < -32767) dx = -32767;
    if (dy > 32767) dy = 32767;
    if (dy < -32767) dy = -32767;
    g->cola[g->fin].x = x; g->cola[g->fin].y = y; g->cola[g->fin].botones = bt; g->cola[g->fin].rueda = rueda;
    g->cola[g->fin].desx = (int16_t)dx; g->cola[g->fin].desy = (int16_t)dy; g->cola[g->fin].pin = 0; g->cola[g->fin].zoom = 0; g->fin = f;
}
static void pon(struct tactil_gesto *g, int32_t x, int32_t y, uint8_t bt, int8_t rueda) { pon_d(g, x, y, bt, rueda, 0, 0); }
/* SOMA_1334_PINZA: un aviso de pinza. Si la cola esta llena, el ultimo "sigue" se cambia por este (lo que cuenta es donde van los dedos ahora); el final no se pierde nunca */
static void pon_pin(struct tactil_gesto *g, int32_t x, int32_t y, uint8_t pin, int32_t zoom)
{
    uint32_t f = (g->fin + 1) % TAC_COLA, u = (g->fin + TAC_COLA - 1) % TAC_COLA;
    if (g->ini != g->fin && g->cola[u].pin == 2 && pin >= 2) { g->cola[u].x = x; g->cola[u].y = y; g->cola[u].pin = pin; g->cola[u].zoom = zoom; return; }
    if (f == g->ini) { if (pin != 3) return; g->ini = (g->ini + 1) % TAC_COLA; }
    cero(&g->cola[g->fin], sizeof g->cola[0]); g->cola[g->fin].x = x; g->cola[g->fin].y = y; g->cola[g->fin].pin = pin; g->cola[g->fin].zoom = zoom; g->fin = f;
}
static int32_t raiz(int64_t v) { int64_t r = 0, b = (int64_t)1 << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int32_t)r; }

int tactil_gesto_saca(struct tactil_gesto *g, struct tactil_ev *e)
{
    if (g->ini == g->fin) return 0;
    *e = g->cola[g->ini]; g->ini = (g->ini + 1) % TAC_COLA;
    return 1;
}
int tactil_gesto_pinza(const struct tactil_gesto *g) { return g->estado == G_PINZA; }
int tactil_gesto_activo(const struct tactil_gesto *g) { return g->estado != G_NADA; }
static int32_t px(const struct tactil_gesto *g, uint16_t v, int eje) { uint32_t t = eje ? g->alto : g->ancho; return (int32_t)(((uint32_t)v * (t - 1) + 32767u) / 65535u); }
static int32_t ab(int32_t v) { return v < 0 ? -v : v; }
static int32_t dist(int32_t ax, int32_t ay, int32_t bx, int32_t by) { int32_t dx = ab(ax - bx), dy = ab(ay - by); return dx > dy ? dx : dy; }
static int32_t tope(int32_t v, int32_t m) { return v > m ? m : v < -m ? -m : v; }

/* SOMA_910_TACTIL_DESLIZA: un dedo empieza (o vuelve a empezar tras parar la inercia) */
static void empieza(struct tactil_gesto *g, int32_t x, int32_t y, uint16_t id, uint64_t ms, int parar)
{
    g->estado = G_ESPERA; g->t0 = ms; g->x0 = g->ux = x; g->y0 = g->uy = y; g->idp = id;
    g->zdes = g->zona ? (uint8_t)(g->zona(x, y) ? 1 : 0) : 0;
    g->parar = (uint8_t)parar; g->eje = 0; g->vx = g->vy = 0; g->pdx = g->pdy = 0; g->tv = ms;
    pon(g, x, y, 0, 0);
}
/* el dedo se ha movido (dx, dy) desde la ultima vez: el contenido lo sigue, y se mide la velocidad */
static void desliza(struct tactil_gesto *g, int32_t dx, int32_t dy, uint64_t ms)
{
    if (g->eje == 1) dy = 0;
    if (g->eje == 2) dx = 0;
    g->pdx += dx; g->pdy += dy;
    if (ms > g->tv) {                                                     /* velocidad: media movil (pesa mas lo ultimo) */
        uint64_t dt = ms - g->tv; if (dt > 200) dt = 200;
        int32_t ix = tope((int32_t)((int64_t)g->pdx * 16000 / (int64_t)dt), V_MAX), iy = tope((int32_t)((int64_t)g->pdy * 16000 / (int64_t)dt), V_MAX);
        g->vx = (g->vx + ix * 3) / 4; g->vy = (g->vy + iy * 3) / 4;
        g->pdx = g->pdy = 0; g->tv = ms;
    }
    if (dx || dy) pon_d(g, g->x0, g->y0, 0, 0, dx, dy);                   /* el puntero se queda donde empezo: se desplaza lo de debajo */
}

void tactil_gesto_marco(struct tactil_gesto *g, const struct tactil_marco *f, uint64_t ms)
{
    if (f->absoluto) {                                                    /* puntero absoluto: tal cual */
        pon(g, px(g, f->c[0].x, 0), px(g, f->c[0].y, 1), (uint8_t)(f->botones & 7), f->rueda);
        return;
    }
    int n = f->n;
    int32_t x = 0, y = 0;
    if (n >= 1) {                                                         /* el dedo principal (el primero que se puso), o el primero */
        int k = 0; for (int i = 0; i < n; i++) if (f->c[i].id == g->idp) k = i;
        x = px(g, f->c[k].x, 0); y = px(g, f->c[k].y, 1);
    }
    int32_t cy = 0, cx = 0; for (int i = 0; i < n; i++) { cy += px(g, f->c[i].y, 1); cx += px(g, f->c[i].x, 0); }
    if (n) { cy /= n; cx /= n; }
    int32_t sep = 0; if (n >= 2) { const int64_t ex = px(g, f->c[0].x, 0) - px(g, f->c[1].x, 0), ey = px(g, f->c[0].y, 1) - px(g, f->c[1].y, 1); sep = raiz(ex * ex + ey * ey); if (sep < 1) sep = 1; }      /* SOMA_1334 */
    switch (g->estado) {
    case G_INERCIA:                                                       /* SOMA_910_TACTIL_DESLIZA: un dedo la para */
        if (n == 0) break;
        g->estado = G_NADA;
        if (n == 1) { empieza(g, px(g, f->c[0].x, 0), px(g, f->c[0].y, 1), f->c[0].id, ms, 1); break; }
        g->estado = G_DOS; g->t0 = ms; g->cy0 = g->cuy = cy; g->acc = 0; g->movido = 1; g->x0 = cx; g->y0 = cy; g->sep0 = sep; g->rodado = 0;   /* sin clic derecho */
        break;
    case G_NADA:
        if (n == 1) empieza(g, x, y, f->c[0].id, ms, 0);
        else if (n >= 2) { g->estado = G_DOS; g->t0 = ms; g->cy0 = g->cuy = cy; g->acc = 0; g->movido = 0; g->x0 = cx; g->y0 = cy; g->sep0 = sep; g->rodado = 0; }
        break;
    case G_ESPERA:
        if (n == 0) {
            if (!g->parar) { pon(g, g->x0, g->y0, 1, 0); pon(g, g->x0, g->y0, 0, 0); g->toques++; }   /* SOMA_910: el toque que paro la inercia no es un clic */
            g->estado = G_NADA;
        }
        else if (n >= 2) { g->estado = G_DOS; g->t0 = ms; g->cy0 = g->cuy = cy; g->acc = 0; g->movido = 0; g->x0 = cx; g->y0 = cy; g->sep0 = sep; g->rodado = 0; }
        else if (dist(x, y, g->x0, g->y0) > MUEVE) {
            if (g->zdes) {                                                /* SOMA_910_TACTIL_DESLIZA: desplazar; si va claramente en un eje, solo en ese */
                int32_t ax = ab(x - g->x0), ay = ab(y - g->y0);
                g->eje = (uint8_t)(ax > ay * 2 ? 1 : ay > ax * 2 ? 2 : 0);
                g->estado = G_DESLIZA; g->deslizes++; g->tv = g->t0;
                desliza(g, x - g->x0, y - g->y0, ms); g->ux = x; g->uy = y;
            } else {                                                      /* arrastre: se pulsa donde empezo y se sigue al dedo */
                pon(g, g->x0, g->y0, 1, 0); pon(g, x, y, 1, 0); g->ux = x; g->uy = y; g->arrastres++; g->estado = G_ARRASTRE;
            }
        }
        break;
    case G_DESLIZA:                                                       /* SOMA_910_TACTIL_DESLIZA */
        if (n == 1) { desliza(g, x - g->ux, y - g->uy, ms); g->ux = x; g->uy = y; }
        else if (n == 0) {
            if (ms > g->tv + T_QUIETO) g->vx = g->vy = 0;                 /* se paro antes de soltar */
            int32_t v = ab(g->vx) > ab(g->vy) ? ab(g->vx) : ab(g->vy);
            if (v >= V_MIN) { g->estado = G_INERCIA; g->ti = ms; g->frx = g->fry = 0; }
            else g->estado = G_NADA;
        } else { g->estado = G_DOS; g->t0 = ms; g->cy0 = g->cuy = cy; g->acc = 0; g->movido = 1; g->x0 = cx; g->y0 = cy; g->sep0 = sep; g->rodado = 0; }      /* otro dedo: se acaba el desplazamiento con uno; SOMA_1334: y puede empezar una pinza */
        break;
    case G_LARGO_DES:                                                     /* SOMA_910: mantenido en zona que desplaza */
        if (n == 0) { pon(g, g->x0, g->y0, 2, 0); pon(g, g->x0, g->y0, 0, 0); g->derechos++; g->estado = G_NADA; }
        else if (n >= 2) g->estado = G_FIN;
        else if (dist(x, y, g->x0, g->y0) > MUEVE) {                     /* mantener y arrastrar: el arrastre de siempre */
            pon(g, g->x0, g->y0, 1, 0); pon(g, x, y, 1, 0); g->ux = x; g->uy = y; g->arrastres++; g->estado = G_ARRASTRE;
        }
        break;
    case G_ARRASTRE:
        if (n == 0) { pon(g, g->ux, g->uy, 0, 0); g->estado = G_NADA; }
        else if (x != g->ux || y != g->uy) { pon(g, x, y, 1, 0); g->ux = x; g->uy = y; }
        break;
    case G_LARGO:
        if (n == 0) g->estado = G_NADA;
        break;
    case G_DOS:
        if (n >= 2) {
            /* SOMA_1334_PINZA: se separan o se juntan mas de lo que se mueven juntos, y aun no se ha desplazado nada: es una pinza hasta que se levanten */
            const int32_t ds = ab(sep - g->sep0), dc = dist(cx, cy, g->x0, g->y0);
            if (!g->rodado && ((ds >= PINZA_MIN && ds > dc) || (ds >= PINZA_MIN * 2 && ds * 2 > dc))) {
                /* desde aqui: lo que hay ahora entre los dedos se queda entre ellos, y la ampliacion empieza en lo que hay (sin salto al reconocerla) */
                g->estado = G_PINZA; g->movido = 1; g->pinzas++; g->sep0 = g->sep_u = sep; pon_pin(g, cx, cy, 1, 65536); g->ux = cx; g->uy = cy;
                break;
            }
            int32_t d = cy - g->cuy; g->cuy = cy; g->acc += d;
            if (dist(cx, cy, g->x0, g->y0) > MUEVE) g->movido = 1;
            while (g->acc >= PASO) { pon(g, g->x0, g->y0, 0, 1); g->acc -= PASO; g->ruedas++; g->rodado = 1; }    /* los dedos bajan: se sube (como en un movil) */
            while (g->acc <= -PASO) { pon(g, g->x0, g->y0, 0, -1); g->acc += PASO; g->ruedas++; g->rodado = 1; }
        } else {
            if (!g->movido && ms - g->t0 <= T_DOS) { pon(g, g->x0, g->y0, 0, 0); pon(g, g->x0, g->y0, 2, 0); pon(g, g->x0, g->y0, 0, 0); g->derechos++; }
            g->estado = n ? G_FIN : G_NADA;
        }
        break;
    case G_PINZA:                                                         /* SOMA_1334_PINZA */
        if (n >= 2) { if (sep != g->sep_u || cx != g->ux || cy != g->uy) { g->sep_u = sep; g->ux = cx; g->uy = cy; pon_pin(g, cx, cy, 2, (int32_t)((int64_t)sep * 65536 / g->sep0)); } }
        else { pon_pin(g, g->ux, g->uy, 3, (int32_t)((int64_t)g->sep_u * 65536 / g->sep0)); g->estado = n ? G_FIN : G_NADA; }
        break;
    case G_FIN:
        if (n == 0) g->estado = G_NADA;
        break;
    }
}
void tactil_gesto_reloj(struct tactil_gesto *g, uint64_t ms)
{
    if (g->estado == G_ESPERA && ms - g->t0 >= T_LARGO) {                /* quieto y mantenido */
        if (g->zdes) { g->estado = G_LARGO_DES; return; }                 /* SOMA_910: se decide al soltar (clic derecho) o al mover (arrastre) */
        pon(g, g->x0, g->y0, 2, 0); pon(g, g->x0, g->y0, 0, 0); g->derechos++; g->estado = G_LARGO;   /* clic derecho */
        return;
    }
    if (g->estado == G_INERCIA && ms >= g->ti + TAC_INERCIA_PASO) {      /* SOMA_910_TACTIL_DESLIZA: sigue solo y frena (~0,3 % por ms) */
        uint64_t dt = ms - g->ti; if (dt > 100) dt = 100;
        g->ti = ms;
        int64_t sx = 0, sy = 0;
        for (uint64_t k = 0; k < dt; k++) {
            sx += g->vx; sy += g->vy;                                     /* px/s*16 durante 1 ms = 1/16000 px */
            g->vx = (int32_t)((int64_t)g->vx * 997 / 1000); g->vy = (int32_t)((int64_t)g->vy * 997 / 1000);
        }
        sx += g->frx; sy += g->fry;
        int32_t dx = (int32_t)(sx / 16000), dy = (int32_t)(sy / 16000);
        g->frx = (int32_t)(sx - (int64_t)dx * 16000); g->fry = (int32_t)(sy - (int64_t)dy * 16000);
        if (dx || dy) pon_d(g, g->x0, g->y0, 0, 0, dx, dy);
        if (ab(g->vx) < V_PARA && ab(g->vy) < V_PARA) g->estado = G_NADA;
    }
}

/* SOMA_910_TACTIL_DESLIZA: pixeles -> muescas de rueda de una aplicacion que mueve px por muesca, guardando lo que sobra en *resto
 * (asi un dedo lento tambien desplaza, y el total cuadra con lo que se movio el dedo) */
int tactil_muescas(int32_t *resto, int32_t d, int px)
{
    if (px <= 0) { *resto = 0; return 0; }
    *resto += d;
    int n = *resto / px;                                                  /* hacia cero: lo que falta se queda para la proxima */
    *resto -= n * px;
    if (n > 20) n = 20;
    if (n < -20) n = -20;
    return n;
}
