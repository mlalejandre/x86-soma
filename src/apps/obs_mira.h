#ifndef SOMA_OBS_MIRA_H
#define SOMA_OBS_MIRA_H
/* SOMA_1073_OBS_MEDIR: medir una habitacion con la camara del equipo y unos pasos, como un topografo con su teodolito.
 *
 * 1) La camara como brujula (struct obs_vg). El equipo gira sobre si mismo una vuelta entera. De cada imagen se saca un perfil: cuanto
 *    cambia la luz de una columna a la siguiente, en la franja central. Lo que ahora esta en el centro estaba, en la imagen de
 *    referencia, s columnas a un lado: el equipo ha girado atan(s / f), con f la distancia focal en columnas. Cuando s crece se toma
 *    una referencia nueva y se apunta el paso. Al marcar una esquina (la raya del centro sobre ella) se apunta por que paso se va.
 * 2) La vuelta se cierra en la primera esquina: la suma de todos los giros vale exactamente 360 grados. De ahi sale f (no hace falta
 *    saber que camara es) y el error de escala del seguimiento se anula. Si f sale fuera de lo que puede ser una camara, la vuelta no
 *    vale y se repite.
 * 3) Se camina una distancia conocida b hacia una referencia que se marco en la vuelta, y se da otra vuelta. La referencia, que sigue
 *    delante, orienta la segunda vuelta respecto a la primera. Cada esquina se ve desde los dos sitios con rumbos a y c (medidos desde
 *    la linea por la que se camino): esta donde se cortan las dos visuales, a   t = b * sen(c) / sen(c - a)   del primer sitio.
 * 4) El margen de cada esquina sale de mover cada rumbo lo que puede estar mal (propagacion de primer orden). Aparte, todo el tamano
 *    es proporcional a b: si los pasos fueron un 10 % mas largos, la habitacion sale un 10 % mayor (se corrige con una medida real).
 *    Con cuatro esquinas se prueba ademas si cuadran con un rectangulo: lo que se apartan es una comprobacion independiente.
 *
 * Todo con enteros, sin memoria propia y sin nada del sistema: se prueba en el anfitrion con habitaciones dibujadas (test_obs_mira.c). */
#include <stdint.h>

#define OBS_VG_NC     160                      /* columnas del perfil */
#define OBS_VG_M      52                       /* ancho de la ventana central que se busca */
#define OBS_VG_S      50                       /* cuanto puede haberse corrido de una imagen a la referencia */
#define OBS_VG_CLAVE  14                       /* al pasar de aqui se toma referencia nueva (mas lejos la imagen ya se estira y encaja peor) */
#define OBS_VG_PASOS  240
#define OBS_VG_MARCAS 12                       /* hasta 8 esquinas, la referencia y el cierre */
#define OBS_MIRA_ESQ  8
enum { OBS_VG_ESQUINA = 0, OBS_VG_REF, OBS_VG_CIERRE };

struct obs_vg {
    int16_t  clave[OBS_VG_NC], ahora[OBS_VG_NC], primera[OBS_VG_NC], antes[OBS_VG_NC];   /* la referencia, esta imagen, la de la primera marca y la anterior */
    int32_t  antes_q4; uint8_t hay_antes;
    uint8_t  hay_clave, hay_primera, perdido, calidad;             /* calidad 0..100 del ultimo encaje */
    uint8_t  roto;                                                 /* se perdio el hilo mas de un momento: esta vuelta ya no vale, hay que empezarla */
    int32_t  res_q4;                                               /* lo que va corrido respecto a la referencia (columnas * 16) */
    int16_t  paso_q4[OBS_VG_PASOS]; uint16_t n_pasos;
    struct { uint16_t paso; int16_t res_q4; uint8_t tipo; } marca[OBS_VG_MARCAS]; uint8_t n_marcas;
    int16_t  cierre_q4; uint8_t cierre_visto;                      /* en el cierre: lo que falta para estar como en la primera marca, visto por la camara */
    uint16_t malos; uint32_t cuadros;
};

static inline uint32_t obs_mira_raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }
/* atan(n/d) con 0 <= n <= d, en radianes * 2^24 (polinomio de error menor que 1e-5) */
static inline int64_t obs_mira_atan01(int64_t n, int64_t d)
{
    static const int64_t C[6] = { 16776835, -5580496, 3247120, -1953419, 883376, -196648 };   /* por 2^24 */
    if (d <= 0) return 0;
    int64_t x = (n << 24) / d, x2 = (x * x) >> 24, s = C[5];
    for (int i = 4; i >= 0; i--) s = ((s * x2) >> 24) + C[i];
    return (s * x) >> 24;
}
/* atan(y/x) con x > 0, en radianes * 2^24 */
static inline int64_t obs_mira_atan(int64_t y, int64_t x)
{
    int neg = y < 0; if (neg) y = -y;
    int64_t r = y <= x ? obs_mira_atan01(y, x) : 26353589 - obs_mira_atan01(x, y);      /* pi/2 = 26353589 / 2^24 */
    return neg ? -r : r;
}
/* seno de un angulo en milesimas de grado, por 2^16 */
static inline int32_t obs_mira_sen(int64_t mg)
{
    mg %= 360000; if (mg < 0) mg += 360000;
    int neg = mg >= 180000; if (neg) mg -= 180000;
    if (mg > 90000) mg = 180000 - mg;
    int64_t x = mg * 4685083 / 1000, x2 = (x * x) >> 28, t = x, s = x;                  /* radianes * 2^28 (pi/180000 * 2^28 = 4685,083) */
    t = (t * x2) >> 28; s -= t / 6; t = (t * x2) >> 28; s += t / 120; t = (t * x2) >> 28; s -= t / 5040; t = (t * x2) >> 28; s += t / 362880;
    s >>= 12; return (int32_t)(neg ? -s : s);
}
static inline int32_t obs_mira_cos(int64_t mg) { return obs_mira_sen(mg + 90000); }

static inline void obs_vg_inicia(struct obs_vg *v) { uint8_t *p = (uint8_t *)v; for (uint32_t i = 0; i < sizeof *v; i++) p[i] = 0; }
/* el perfil de una imagen (0x00RRGGBB): por columna, la luz media de la franja central; y de ahi, su cambio de una columna a otra */
static inline void obs_vg_perfil(const uint32_t *rgb, uint32_t w, uint32_t h, int16_t *d)
{
    int32_t p[OBS_VG_NC]; uint32_t y0 = h * 3 / 10, y1 = h * 7 / 10, dy = h / 48 ? h / 48 : 1; if (y1 <= y0) { y0 = 0; y1 = h; }
    for (uint32_t c = 0; c < OBS_VG_NC; c++) {
        uint32_t x0 = c * w / OBS_VG_NC, x1 = (c + 1) * w / OBS_VG_NC; if (x1 <= x0) x1 = x0 + 1; if (x1 > w) x1 = w;
        uint64_t s = 0; uint32_t n = 0;
        for (uint32_t y = y0; y < y1; y += dy) { const uint32_t *f = rgb + (uint64_t)y * w; for (uint32_t x = x0; x < x1; x++) { uint32_t q = f[x]; s += ((q >> 16) & 255) + 2 * ((q >> 8) & 255) + (q & 255); n++; } }
        p[c] = n ? (int32_t)(s * 4 / n) : 0;                                            /* 0..4080 */
    }
    d[0] = d[OBS_VG_NC - 1] = 0; for (int c = 1; c < OBS_VG_NC - 1; c++) d[c] = (int16_t)(p[c + 1] - p[c - 1]);
}
/* cuanto esta corrida la ventana central de a respecto a b (columnas * 16); devuelve la calidad 0..100 (0 = no encaja) */
static inline int obs_vg_encaja(const int16_t *a, const int16_t *b, int32_t *s_q4)
{
    int c0 = (OBS_VG_NC - OBS_VG_M) / 2; int64_t ea = 0; int32_t pt[2 * OBS_VG_S + 1]; int mejor = -1, m1 = -2000, m2 = -2000;
    for (int i = 0; i < OBS_VG_M; i++) ea += (int64_t)a[c0 + i] * a[c0 + i];
    if (ea < (int64_t)OBS_VG_M * 400) return 0;                                          /* pared lisa: solo el grano de la camara, nada que seguir */
    for (int s = -OBS_VG_S; s <= OBS_VG_S; s++) {
        int64_t n = 0, eb = 0; for (int i = 0; i < OBS_VG_M; i++) { int32_t y = b[c0 + i + s]; n += (int64_t)a[c0 + i] * y; eb += (int64_t)y * y; }
        uint32_t den = obs_mira_raiz((uint64_t)ea * (uint64_t)(eb > 0 ? eb : 1) / 65536 + 1);  /* raiz(ea*eb)/256 */
        int32_t v = (int32_t)(n * 1000 / 256 / (int64_t)den); pt[s + OBS_VG_S] = v;
        if (v > m1) { m1 = v; mejor = s; }
    }
    for (int s = -OBS_VG_S; s <= OBS_VG_S; s++) if ((s < mejor - 3 || s > mejor + 3) && pt[s + OBS_VG_S] > m2) m2 = pt[s + OBS_VG_S];
    if (m1 < 550 || m1 - m2 < 60) return 0;
    int32_t fino = 0;                                                                    /* entre columnas: la parabola por el mejor y sus dos vecinos */
    if (mejor > -OBS_VG_S && mejor < OBS_VG_S) { int32_t l = pt[mejor - 1 + OBS_VG_S], r = pt[mejor + 1 + OBS_VG_S], den = l - 2 * m1 + r; if (den < 0) fino = (l - r) * 8 / den; if (fino > 8) fino = 8; if (fino < -8) fino = -8; }
    *s_q4 = mejor * 16 + fino;
    int q = (m1 - 450) / 5; return q > 100 ? 100 : q < 1 ? 1 : q;
}
/* una imagen nueva. Devuelve la calidad (0 = esta no ha servido) */
static inline int obs_vg_cuadro(struct obs_vg *v, const uint32_t *rgb, uint32_t w, uint32_t h)
{
    if (!rgb || w < OBS_VG_NC || h < 8) return 0;
    obs_vg_perfil(rgb, w, h, v->ahora); v->cuadros++;
    if (!v->hay_clave) { for (int i = 0; i < OBS_VG_NC; i++) v->clave[i] = v->ahora[i]; v->hay_clave = 1; v->res_q4 = 0; v->calidad = 50; return 50; }
    int32_t s = 0; int q = obs_vg_encaja(v->ahora, v->clave, &s), nueva = 0;
    if (!q && v->hay_antes) {                                       /* no encaja con la referencia: quiza si con la imagen anterior (se ha girado deprisa) */
        int32_t s2 = 0; q = obs_vg_encaja(v->ahora, v->antes, &s2); if (q) { s = v->antes_q4 + s2; nueva = 1; }
    }
    if (q && v->malos && q < 50) q = 0;                             /* tras un hueco no vale cualquier parecido */
    if (!q) { v->calidad = 0; v->hay_antes = 0; if (++v->malos > 10) { v->perdido = 1; if (v->n_marcas) v->roto = 1; } return 0; }
    v->malos = 0; v->perdido = 0; v->calidad = (uint8_t)q; v->res_q4 = s;
    if ((nueva || s >= OBS_VG_CLAVE * 16 || s <= -OBS_VG_CLAVE * 16) && v->n_pasos < OBS_VG_PASOS) {
        v->paso_q4[v->n_pasos++] = (int16_t)s; for (int i = 0; i < OBS_VG_NC; i++) v->clave[i] = v->ahora[i]; v->res_q4 = 0;
    }
    for (int i = 0; i < OBS_VG_NC; i++) v->antes[i] = v->ahora[i];
    v->antes_q4 = v->res_q4; v->hay_antes = 1;
    return q;
}
/* marcar lo que esta ahora en la raya del centro. 0 bien; -1 no se puede (se perdio el hilo, o no caben mas) */
static inline int obs_vg_marca(struct obs_vg *v, int tipo)
{
    if (v->perdido || v->roto || v->malos || !v->hay_clave || v->n_marcas >= OBS_VG_MARCAS || v->n_pasos >= OBS_VG_PASOS) return -1;
    if (!v->n_marcas) { if (tipo != OBS_VG_ESQUINA) return -1; for (int i = 0; i < OBS_VG_NC; i++) v->primera[i] = v->ahora[i]; v->hay_primera = 1; }
    if (tipo == OBS_VG_CIERRE) { int32_t s = 0; v->cierre_visto = v->hay_primera && obs_vg_encaja(v->ahora, v->primera, &s) > 0; v->cierre_q4 = (int16_t)(v->cierre_visto ? s : 0); }
    v->marca[v->n_marcas].paso = v->n_pasos; v->marca[v->n_marcas].res_q4 = (int16_t)v->res_q4; v->marca[v->n_marcas].tipo = (uint8_t)tipo; v->n_marcas++;
    return 0;
}
/* el giro acumulado hasta una marca, con la focal f (columnas * 16), en radianes * 2^24 */
static inline int64_t obs_vg_giro(const struct obs_vg *v, int m, int64_t f_q4)
{
    int64_t a = 0; for (int j = 0; j < v->marca[m].paso; j++) a += obs_mira_atan(v->paso_q4[j], f_q4);
    return a + obs_mira_atan(v->marca[m].res_q4, f_q4);
}
/* la vuelta cerrada: el rumbo de cada marca respecto a la primera (milesimas de grado, hacia la derecha positivo, de 0 a 360), la
 * focal que cierra la vuelta y el campo de vision que le corresponde (grados). 0 bien; -1 falta el cierre; -2 no cuadra con ninguna
 * camara posible (se perdio el hilo o no fue una vuelta entera) */
static inline int obs_vg_rumbos(const struct obs_vg *v, int32_t *mg, int32_t *f_q4, int *campo)
{
    int n = v->n_marcas; if (n < 3 || v->marca[n - 1].tipo != OBS_VG_CIERRE || v->perdido) return -1;
    if (v->roto) return -2;
    int64_t lo = OBS_VG_NC * 16 * 38 / 100, hi = OBS_VG_NC * 16 * 24 / 10, dospi = 105414357;   /* campo de 105 a 24 grados; 2*pi*2^24 */
    #define OBS_VG_T(f) (obs_vg_giro(v, n - 1, (f)) - obs_vg_giro(v, 0, (f)) - obs_mira_atan(v->cierre_q4, (f)))
    int64_t t0 = OBS_VG_T(lo), t1 = OBS_VG_T(hi); int sg = t0 < 0 ? -1 : 1;
    if (sg * t0 < dospi || sg * t1 > dospi) return -2;                                   /* ni con la camara mas ancha ni con la mas estrecha da una vuelta */
    for (int it = 0; it < 40 && hi - lo > 1; it++) { int64_t mid = (lo + hi) / 2; if (sg * OBS_VG_T(mid) > dospi) lo = mid; else hi = mid; }
    #undef OBS_VG_T
    int64_t f = (lo + hi) / 2, a0 = obs_vg_giro(v, 0, f);
    for (int m = 0; m < n; m++) {
        int64_t a = obs_vg_giro(v, m, f) - a0; if (m == n - 1) a -= obs_mira_atan(v->cierre_q4, f);
        int64_t g = a * 360000 / dospi; g %= 360000; if (g < 0) g += 360000; if (m == n - 1) g = 0;
        mg[m] = (int32_t)g;
    }
    if (f_q4) *f_q4 = (int32_t)f;
    if (campo) *campo = (int)(2 * obs_mira_atan(OBS_VG_NC * 8, f) * 360 / dospi);
    return 0;
}

/* --- las esquinas, desde dos sitios --- */
struct obs_mira_sol {
    int n; int32_t x[OBS_MIRA_ESQ], y[OBS_MIRA_ESQ];               /* mm; el primer sitio en (0,0), el segundo en (0,b): se camino hacia +y */
    uint32_t err_mm[OBS_MIRA_ESQ]; uint8_t floja[OBS_MIRA_ESQ];    /* margen de cada una (sin contar la escala); floja = las visuales casi no se cruzan */
    uint32_t err_medio_mm;
    uint8_t  es_rect; uint32_t rect_rms_mm; int32_t rx[4], ry[4];  /* con 4 esquinas: el rectangulo que mejor cuadra y cuanto se apartan de el */
};
/* a[i], c[i]: rumbo de la esquina i desde el primer y el segundo sitio, medidos desde la linea por la que se camino (milesimas de grado,
 * hacia la derecha); b_mm lo caminado; st_mg lo que puede estar mal cada rumbo. 0 bien; -1 alguna esquina no se puede situar */
static inline int obs_mira_cruza(int32_t a, int32_t c, int32_t b_mm, int64_t *x, int64_t *y)
{
    int64_t sp = obs_mira_sen((int64_t)c - a); if (sp > -2287 && sp < 2287) return -1;       /* menos de 2 grados entre las dos visuales */
    int64_t t = (int64_t)b_mm * obs_mira_sen(c) / sp; if (t <= 0 || t > 60000) return -1;     /* detras, o disparatado */
    *x = t * obs_mira_sen(a) / 65536; *y = t * obs_mira_cos(a) / 65536;
    int64_t dx = *x, dy = *y - b_mm; if (dx * obs_mira_sen(c) + dy * obs_mira_cos(c) <= 0) return -1;   /* detras del segundo sitio */
    return 0;
}
static inline int obs_mira_resuelve(int n, const int32_t *a, const int32_t *c, int32_t b_mm, int32_t st_mg, struct obs_mira_sol *o)
{
    uint8_t *z = (uint8_t *)o; for (uint32_t i = 0; i < sizeof *o; i++) z[i] = 0;
    if (n < 3 || n > OBS_MIRA_ESQ || b_mm < 300) return -1;
    o->n = n; uint64_t se = 0;
    for (int i = 0; i < n; i++) {
        int64_t x, y, x1, y1, x2, y2; if (obs_mira_cruza(a[i], c[i], b_mm, &x, &y)) return -1;
        o->x[i] = (int32_t)x; o->y[i] = (int32_t)y;
        int64_t e2 = 0; int32_t pp = (c[i] - a[i]) % 360000; if (pp < 0) pp += 360000; if (pp > 180000) pp = 360000 - pp;
        if (!obs_mira_cruza(a[i] + st_mg, c[i], b_mm, &x1, &y1) && !obs_mira_cruza(a[i], c[i] + st_mg, b_mm, &x2, &y2)) e2 = (x1 - x) * (x1 - x) + (y1 - y) * (y1 - y) + (x2 - x) * (x2 - x) + (y2 - y) * (y2 - y);
        else e2 = 9000ll * 9000;
        o->err_mm[i] = obs_mira_raiz((uint64_t)e2); o->floja[i] = pp < 8000 || pp > 172000; se += e2;
    }
    o->err_medio_mm = obs_mira_raiz(se / (uint64_t)n);
    if (n == 4) {                                                   /* cuadra con un rectangulo? */
        int64_t vx[4], vy[4], ar = 0; for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; vx[i] = o->x[j] - o->x[i]; vy[i] = o->y[j] - o->y[i]; ar += (int64_t)o->x[i] * o->y[j] - (int64_t)o->x[j] * o->y[i]; }
        int sg = ar >= 0 ? 1 : -1;                                  /* los lados 1 y 3, girados un cuarto de vuelta hacia atras, apuntan como el 0 */
        int64_t ux = vx[0] - vx[2] + sg * (vy[1] - vy[3]), uy = vy[0] - vy[2] - sg * (vx[1] - vx[3]), ul = obs_mira_raiz((uint64_t)(ux * ux + uy * uy)); if (!ul) return 0;
        int64_t nx = -sg * uy, ny = sg * ux, cx = 0, cy = 0, w = 0, hh = 0; for (int i = 0; i < 4; i++) { cx += o->x[i]; cy += o->y[i]; }
        cx /= 4; cy /= 4; w = ((vx[0] - vx[2]) * ux + (vy[0] - vy[2]) * uy) / ul / 2; hh = ((vx[1] - vx[3]) * nx + (vy[1] - vy[3]) * ny) / ul / 2;
        static const int8_t SU[4] = { -1, 1, 1, -1 }, SN[4] = { -1, -1, 1, 1 }; uint64_t s2 = 0;
        for (int i = 0; i < 4; i++) { o->rx[i] = (int32_t)(cx + (SU[i] * w * ux + SN[i] * hh * nx) / (2 * ul)); o->ry[i] = (int32_t)(cy + (SU[i] * w * uy + SN[i] * hh * ny) / (2 * ul)); int64_t dx = o->rx[i] - o->x[i], dy = o->ry[i] - o->y[i]; s2 += (uint64_t)(dx * dx + dy * dy); }
        o->rect_rms_mm = obs_mira_raiz(s2 / 4); uint32_t corto = (uint32_t)(w < hh ? w : hh);
        o->es_rect = w > 600 && hh > 600 && o->rect_rms_mm <= (corto / 10 > 250 ? corto / 10 : 250);
    }
    return 0;
}

/* la distancia (mm) desde (sx, sy) hasta la pared de la habitacion ya calculada, mirando con ese rumbo; 0 si no da con ninguna */
static inline int32_t obs_mira_a_pared(const struct obs_mira_sol *o, int32_t sx, int32_t sy, int64_t rumbo_mg)
{
    int64_t dx = obs_mira_sen(rumbo_mg), dy = obs_mira_cos(rumbo_mg), tm = 0;
    for (int k = 0; k < o->n; k++) {
        int j = (k + 1) % o->n; int64_t ex = o->x[j] - o->x[k], ey = o->y[j] - o->y[k], den = (dx * ey - dy * ex) / 256; if (!den) continue;
        int64_t qx = o->x[k] - sx, qy = o->y[k] - sy, t = (qx * ey - qy * ex) * 256 / den, u = (qx * dy - qy * dx) / den;      /* t en mm; u en 1/256 del lado */
        if (t > 0 && u >= 0 && u <= 256 && (!tm || t < tm)) tm = t;
    }
    return (int32_t)(tm > 60000 ? 60000 : tm);
}
/* los rumbos de una vuelta, corrigiendo que la camara no esta sobre el eje de giro sino a r_mm de el (delante, positivo; detras, negativo):
 * lo que esta cerca se ve pasar mas deprisa (o mas despacio) que lo lejano, en la proporcion d / (d - r). Con la habitacion ya calculada
 * se sabe a que distancia d estaba la pared en cada paso, y se deshace. rumbo0_mg: el rumbo de la primera marca en los ejes de la
 * habitacion; (sx, sy): desde donde se dio la vuelta. Como obs_vg_rumbos, la vuelta entera vuelve a valer 360 grados */
static inline int obs_vg_rumbos_brazo(const struct obs_vg *v, int32_t f_q4, int32_t r_mm, const struct obs_mira_sol *o, int32_t sx, int32_t sy, int32_t rumbo0_mg, int32_t *mg)
{
    int n = v->n_marcas; if (n < 3 || v->marca[n - 1].tipo != OBS_VG_CIERRE || v->roto) return -1;
    int64_t dospi = 105414357, C = 0, cm[OBS_VG_MARCAS]; int m = 0;                     /* C: lo girado ya corregido (radianes * 2^24), sin normalizar */
    for (int j = 0; j <= v->n_pasos && m < n; j++) {
        for (; m < n && v->marca[m].paso == j; m++) {
            int64_t a = obs_mira_atan(v->marca[m].res_q4, f_q4), rb = rumbo0_mg + (C + a / 2) * 360000 / dospi; int32_t d = obs_mira_a_pared(o, sx, sy, rb);
            cm[m] = C + (d > 300 && d - r_mm > 100 ? a * (d - r_mm) / d : a);
        }
        if (j == v->n_pasos) break;
        int64_t a = obs_mira_atan(v->paso_q4[j], f_q4), rb = rumbo0_mg + (C + a / 2) * 360000 / dospi; int32_t d = obs_mira_a_pared(o, sx, sy, rb);
        C += d > 300 && d - r_mm > 100 ? a * (d - r_mm) / d : a;
    }
    if (m < n) return -1;
    int64_t tot = cm[n - 1] - cm[0] - obs_mira_atan(v->cierre_q4, f_q4); if (tot < 0) tot = -tot; if (tot < dospi / 2) return -1;
    for (int k = 0; k < n; k++) { int64_t g = (cm[k] - cm[0]) * 360000 / tot; g %= 360000; if (g < 0) g += 360000; mg[k] = (int32_t)(k == n - 1 ? 0 : g); }
    return 0;
}
/* todo junto: dos vueltas (cada una con sus esquinas en el mismo orden, la referencia y el cierre), lo caminado y a cuanto esta la camara
 * del eje de giro. 0 bien; -1 a una vuelta le falta algo; -2 una vuelta no cuadra; -3 las dos vueltas no marcan lo mismo; -4 las dos
 * focales no se parecen (una de las dos vueltas esta mal); -5 alguna esquina no se puede situar (visuales casi paralelas) */
static inline int obs_mira_mide(const struct obs_vg *v1, const struct obs_vg *v2, int32_t b_mm, int32_t r_mm, int32_t st_mg, struct obs_mira_sol *o, int *campo)
{
    int32_t m1[OBS_VG_MARCAS], m2[OBS_VG_MARCAS], f1 = 0, f2 = 0, a[OBS_MIRA_ESQ], c[OBS_MIRA_ESQ]; int c1 = 0, c2 = 0, r, n = 0, ref1 = -1, ref2 = -1, e1[OBS_MIRA_ESQ], e2[OBS_MIRA_ESQ], n2 = 0;
    if ((r = obs_vg_rumbos(v1, m1, &f1, &c1)) || (r = obs_vg_rumbos(v2, m2, &f2, &c2))) return r;
    for (int k = 0; k < v1->n_marcas; k++) { if (v1->marca[k].tipo == OBS_VG_REF) ref1 = k; else if (v1->marca[k].tipo == OBS_VG_ESQUINA && n < OBS_MIRA_ESQ) e1[n++] = k; }
    for (int k = 0; k < v2->n_marcas; k++) { if (v2->marca[k].tipo == OBS_VG_REF) ref2 = k; else if (v2->marca[k].tipo == OBS_VG_ESQUINA && n2 < OBS_MIRA_ESQ) e2[n2++] = k; }
    if (ref1 < 0 || ref2 < 0 || n != n2 || n < 3) return -3;
    if ((f1 > f2 ? f1 - f2 : f2 - f1) * 100 > (int64_t)(f1 < f2 ? f1 : f2) * 7) return -4;
    if (campo) *campo = (c1 + c2) / 2;
    for (int it = 0; ; it++) {
        for (int i = 0; i < n; i++) { a[i] = m1[e1[i]] - m1[ref1]; c[i] = m2[e2[i]] - m2[ref2]; }
        if (obs_mira_resuelve(n, a, c, b_mm, st_mg, o)) return -5;
        if (it == 3 || !r_mm) break;
        if (obs_vg_rumbos_brazo(v1, f1, r_mm, o, 0, 0, -m1[ref1], m1) || obs_vg_rumbos_brazo(v2, f2, r_mm, o, 0, b_mm, -m2[ref2], m2)) return -2;
    }
    return 0;
}
#endif
