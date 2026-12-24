#ifndef SOMA_OBS_HAB_H
#define SOMA_OBS_HAB_H
/* SOMA_1071_OBS_PLANO: el plano de habitaciones de un lugar, piso por piso. Cada habitacion es un poligono (de 3 a 8 esquinas, en milimetros,
 * en los mismos ejes que la posicion del equipo y de los emisores: x a la derecha, y al frente) con su nombre y su piso (0 = el del equipo,
 * 1 el de arriba, -1 el de abajo...). Todo son cuentas con enteros, sin memoria propia y sin nada del sistema: se prueba en el anfitrion
 * (tests/test_obs_hab.c). */
#include <stdint.h>

#define OBS_HAB_MAX 24                         /* habitaciones por lugar, entre todos los pisos */
#define OBS_HAB_V   8                          /* esquinas de una habitacion */
#define OBS_HAB_N   24                         /* letras del nombre, con el cero */
#define OBS_HAB_LADO_MIN 600                   /* mm: menos que esto no es una habitacion */
#define OBS_HAB_LEJOS 60000                    /* mm: ninguna esquina mas lejos del origen */

struct obs_hab {
    char     nombre[OBS_HAB_N];
    int8_t   piso; uint8_t n;                  /* cuantas esquinas */
    uint8_t  medida;                           /* 0 dibujada a mano, 1 medida con la camara */
    uint16_t err_mm;                           /* si se midio: el margen (68 %) de sus esquinas; 0 si no se sabe */
    int32_t  x[OBS_HAB_V], y[OBS_HAB_V];
};
struct obs_plano { uint32_t n; struct obs_hab h[OBS_HAB_MAX]; };

static inline void obs_hab_rect(struct obs_hab *h, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if (x0 > x1) { int32_t t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int32_t t = y0; y0 = y1; y1 = t; }
    h->n = 4; h->x[0] = x0; h->y[0] = y0; h->x[1] = x1; h->y[1] = y0; h->x[2] = x1; h->y[2] = y1; h->x[3] = x0; h->y[3] = y1;
}
/* el doble del area con signo (positiva si las esquinas van en sentido contrario al reloj) */
static inline int64_t obs_hab_area2(const struct obs_hab *h)
{
    int64_t a = 0; for (int i = 0; i < h->n; i++) { int j = (i + 1) % h->n; a += (int64_t)h->x[i] * h->y[j] - (int64_t)h->x[j] * h->y[i]; }
    return a;
}
static inline int64_t obs_hab_area_mm2(const struct obs_hab *h) { int64_t a = obs_hab_area2(h); return (a < 0 ? -a : a) / 2; }
static inline uint32_t obs_hab_raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }
static inline uint32_t obs_hab_lado_mm(const struct obs_hab *h, int i)
{
    int j = (i + 1) % h->n; int64_t dx = (int64_t)h->x[j] - h->x[i], dy = (int64_t)h->y[j] - h->y[i]; return obs_hab_raiz((uint64_t)(dx * dx + dy * dy));
}
/* el centro (del area, no la media de las esquinas): donde se escribe el nombre */
static inline void obs_hab_centro(const struct obs_hab *h, int32_t *cx, int32_t *cy)
{
    int64_t a = 0, sx = 0, sy = 0, x0 = h->x[0], y0 = h->y[0];
    for (int i = 0; i < h->n; i++) {                                /* respecto a la primera esquina, para que los productos no crezcan */
        int j = (i + 1) % h->n; int64_t xi = h->x[i] - x0, yi = h->y[i] - y0, xj = h->x[j] - x0, yj = h->y[j] - y0, c = xi * yj - xj * yi;
        a += c; sx += (xi + xj) * c; sy += (yi + yj) * c;
    }
    if (!a) { *cx = h->x[0]; *cy = h->y[0]; return; }
    *cx = (int32_t)(x0 + sx / (3 * a)); *cy = (int32_t)(y0 + sy / (3 * a));
}
/* se cruzan los tramos ab y cd? (tocarse en un extremo no cuenta) */
static inline int obs_hab_lado_de(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t px, int64_t py)
{
    int64_t v = (bx - ax) * (py - ay) - (by - ay) * (px - ax); return v > 0 ? 1 : v < 0 ? -1 : 0;
}
static inline int obs_hab_cruce(const struct obs_hab *h, int i, int k)
{
    int j = (i + 1) % h->n, l = (k + 1) % h->n;
    int a = obs_hab_lado_de(h->x[i], h->y[i], h->x[j], h->y[j], h->x[k], h->y[k]), b = obs_hab_lado_de(h->x[i], h->y[i], h->x[j], h->y[j], h->x[l], h->y[l]);
    int c = obs_hab_lado_de(h->x[k], h->y[k], h->x[l], h->y[l], h->x[i], h->y[i]), d = obs_hab_lado_de(h->x[k], h->y[k], h->x[l], h->y[l], h->x[j], h->y[j]);
    return a * b < 0 && c * d < 0;
}
/* vale como habitacion? De 3 a 8 esquinas, ninguna disparatada, ningun lado enano, paredes que no se cruzan y al menos medio metro cuadrado */
static inline int obs_hab_valida(const struct obs_hab *h)
{
    if (h->n < 3 || h->n > OBS_HAB_V || h->piso < -3 || h->piso > 3) return 0;
    for (int i = 0; i < h->n; i++) {
        if (h->x[i] > OBS_HAB_LEJOS || h->x[i] < -OBS_HAB_LEJOS || h->y[i] > OBS_HAB_LEJOS || h->y[i] < -OBS_HAB_LEJOS) return 0;
        if (obs_hab_lado_mm(h, i) < OBS_HAB_LADO_MIN) return 0;
    }
    for (int i = 0; i < h->n; i++) for (int k = i + 2; k < h->n; k++) if (!(i == 0 && k == h->n - 1) && obs_hab_cruce(h, i, k)) return 0;
    return obs_hab_area_mm2(h) >= 500000;
}
/* esta el punto dentro? Se cuenta cuantas paredes cruza una linea hacia la derecha; lo que cae justo en una pared, dentro */
static inline int obs_hab_dentro(const struct obs_hab *h, int32_t px, int32_t py)
{
    int d = 0;
    for (int i = 0; i < h->n; i++) {
        int j = (i + 1) % h->n; int64_t xi = h->x[i], yi = h->y[i], xj = h->x[j], yj = h->y[j];
        int64_t v = (xj - xi) * ((int64_t)py - yi) - (yj - yi) * ((int64_t)px - xi);
        if (!v && px >= (xi < xj ? xi : xj) && px <= (xi > xj ? xi : xj) && py >= (yi < yj ? yi : yj) && py <= (yi > yj ? yi : yj)) return 1;
        if ((yi > py) != (yj > py)) { if (yj > yi ? v > 0 : v < 0) d = !d; }
    }
    return d;
}
/* en que habitacion de ese piso cae el punto: su numero o -1. Si cae en dos (una dentro de otra), en la mas pequena */
static inline int obs_plano_donde(const struct obs_plano *p, int piso, int32_t x, int32_t y)
{
    int m = -1; int64_t am = 0;
    for (uint32_t k = 0; k < p->n && k < OBS_HAB_MAX; k++) {
        const struct obs_hab *h = &p->h[k]; if (h->piso != piso || !obs_hab_dentro(h, x, y)) continue;
        int64_t a = obs_hab_area_mm2(h); if (m < 0 || a < am) { m = (int)k; am = a; }
    }
    return m;
}
/* cuanto falta desde el punto hasta la pared mas cercana de la habitacion (mm) */
static inline uint32_t obs_hab_a_pared(const struct obs_hab *h, int32_t px, int32_t py)
{
    uint64_t m = ~0ull;
    for (int i = 0; i < h->n; i++) {
        int j = (i + 1) % h->n; int64_t ax = h->x[i], ay = h->y[i], dx = h->x[j] - ax, dy = h->y[j] - ay, qx = px - ax, qy = py - ay, l2 = dx * dx + dy * dy, t = qx * dx + qy * dy;
        int64_t cx, cy; if (t <= 0 || !l2) { cx = qx; cy = qy; } else if (t >= l2) { cx = qx - dx; cy = qy - dy; } else { cx = qx - dx * t / l2; cy = qy - dy * t / l2; }
        uint64_t d = (uint64_t)(cx * cx + cy * cy); if (d < m) m = d;
    }
    return obs_hab_raiz(m);
}
/* poner (k < 0: una nueva) o cambiar una habitacion. Devuelve su numero, o -1 si no vale o no cabe */
static inline int obs_plano_pon(struct obs_plano *p, int k, const struct obs_hab *h)
{
    if (!obs_hab_valida(h)) return -1;
    if (k < 0) { if (p->n >= OBS_HAB_MAX) return -1; k = (int)p->n++; } else if ((uint32_t)k >= p->n) return -1;
    p->h[k] = *h; p->h[k].nombre[OBS_HAB_N - 1] = 0; return k;
}
static inline int obs_plano_quita(struct obs_plano *p, int k)
{
    if (k < 0 || (uint32_t)k >= p->n) return -1;
    for (uint32_t i = (uint32_t)k; i + 1 < p->n; i++) p->h[i] = p->h[i + 1];
    p->n--; return 0;
}

/* --- guardar y leer: una linea por habitacion:  H piso medida margen n x1 y1 ... xn yn nombre  --- */
static inline uint32_t obs_hab_pon_num(char *o, uint32_t n, uint32_t max, int64_t v)
{
    char b[24]; int k = 0; uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    if (v < 0 && n < max) o[n++] = '-';
    do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 22);
    while (k && n < max) o[n++] = b[--k];
    if (n < max) o[n++] = ' ';
    return n;
}
static inline uint32_t obs_plano_guarda(const struct obs_plano *p, char *o, uint32_t max)
{
    uint32_t n = 0;
    for (uint32_t k = 0; k < p->n && k < OBS_HAB_MAX; k++) {
        const struct obs_hab *h = &p->h[k]; if (n + 32 + 24u * h->n + OBS_HAB_N >= max) break;
        o[n++] = 'H'; o[n++] = ' ';
        n = obs_hab_pon_num(o, n, max, h->piso); n = obs_hab_pon_num(o, n, max, h->medida); n = obs_hab_pon_num(o, n, max, h->err_mm); n = obs_hab_pon_num(o, n, max, h->n);
        for (int i = 0; i < h->n; i++) { n = obs_hab_pon_num(o, n, max, h->x[i]); n = obs_hab_pon_num(o, n, max, h->y[i]); }
        for (int i = 0; i < OBS_HAB_N - 1 && h->nombre[i] && n < max; i++) o[n++] = h->nombre[i] == '\n' || h->nombre[i] == '\r' ? ' ' : h->nombre[i];
        if (n < max) o[n++] = '\n';
    }
    return n;
}
static inline int obs_hab_lee_num(const char *t, uint32_t n, uint32_t *i, int64_t *v)
{
    uint32_t k = *i; int neg = 0, hay = 0; int64_t r = 0;
    while (k < n && t[k] == ' ') k++;
    if (k < n && t[k] == '-') { neg = 1; k++; }
    while (k < n && t[k] >= '0' && t[k] <= '9') { if (r > 100000000) return 0; r = r * 10 + (t[k++] - '0'); hay = 1; }
    if (!hay) return 0;
    if (k < n && t[k] == ' ') k++;
    *i = k; *v = neg ? -r : r; return 1;
}
/* lee lo guardado; lo que no vale (linea rota, habitacion imposible) se salta. Devuelve cuantas habitaciones quedaron */
static inline int obs_plano_lee(struct obs_plano *p, const char *t, uint32_t n)
{
    p->n = 0; uint32_t i = 0;
    while (i < n) {
        uint32_t fin = i; while (fin < n && t[fin] != '\n') fin++;
        if (fin - i > 4 && t[i] == 'H' && t[i + 1] == ' ' && p->n < OBS_HAB_MAX) {
            struct obs_hab h; uint32_t k = i + 2; int64_t v[4]; int bien = 1;
            for (uint32_t z = 0; z < sizeof h; z++) ((char *)&h)[z] = 0;
            for (int q = 0; q < 4 && bien; q++) bien = obs_hab_lee_num(t, fin, &k, &v[q]);
            if (bien && v[0] >= -3 && v[0] <= 3 && v[3] >= 3 && v[3] <= OBS_HAB_V) {
                h.piso = (int8_t)v[0]; h.medida = v[1] == 1; h.err_mm = (uint16_t)(v[2] < 0 ? 0 : v[2] > 60000 ? 60000 : v[2]); h.n = (uint8_t)v[3];
                for (int q = 0; q < h.n && bien; q++) { int64_t a = 0, b = 0; bien = obs_hab_lee_num(t, fin, &k, &a) && obs_hab_lee_num(t, fin, &k, &b); h.x[q] = (int32_t)a; h.y[q] = (int32_t)b; }
                if (bien) { int c = 0; while (k < fin && c < OBS_HAB_N - 1) { char ch = t[k++]; if (ch != '\r') h.nombre[c++] = ch; } h.nombre[c] = 0; if (obs_hab_valida(&h)) p->h[p->n++] = h; }
            }
        }
        i = fin + 1;
    }
    return (int)p->n;
}
#endif
