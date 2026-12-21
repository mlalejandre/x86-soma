/* horizonte_geom.h: SOMA_471_HZ_BARRA: geometria pura de SOMA Horizonte (sin estado, sin dibujo).
 *
 * Una sola fuente de medidas para dibujar y para saber que hay bajo el raton. La barra va arriba (por defecto) o abajo, de lado a lado:
 *   [ orbe SOMA y su estado ] [ fichas de lo abierto ... (+N) ]   [ avisos ] [ captura ] [ monitor ] [ red ] [ hora ] [ ? ] [ apagar ]
 * SOMA_615_BATERIA: en un portatil, la bateria (icono y porcentaje) entre la red y la hora.
 * SOMA_614_CAPTURA_BARRA: la camara de las capturas (foto y video de la pantalla), entre los avisos y el monitor.
 * SOMA_568_BARRA_CAJONES: el monitor del sistema tiene su icono, a la izquierda de la red.
 * SOMA_489_HZ_UNICO: el orbe de SOMA ocupa el sitio del antiguo campo «¿Que quieres hacer?» (los dos abrian el panel de SOMA).
 * El orden no cambia nunca. Si no caben las fichas, la ultima visible es «+N». Con poco ancho el texto del estado de SOMA
 * desaparece (queda el orbe); «+N» y el orbe no desaparecen nunca. Prueba del anfitrion: tests/test_hz_geom_471.c.
 *
 * SOMA_921_BARRA_FLOTANTE: la barra ya no es una franja de lado a lado. Se ve el fondo del escritorio y encima tres solapas del color
 * de la barra, pegadas al borde de la pantalla como los cajones y el dock:
 *   [ SOMA / lista para ayudarte ]          [ dock de lo abierto, centrado ]          [ avisos ... hora ? apagar ]
 * La de SOMA (soma) va en la esquina y ocupa el alto de la barra: el orbe y dos lineas (SOMA y lo que hace). La de la derecha
 * (estado) lleva lo de siempre. En medio, el dock (hz_dock_reparto): un icono por ficha, centrado en la pantalla dentro de la zona
 * de las fichas. Lo que hace cada cosa no cambia. Prueba del anfitrion: tests/test_hz_barra_921.c. */
#ifndef HORIZONTE_GEOM_H
#define HORIZONTE_GEOM_H
#include <stdint.h>

struct hz_rect { int32_t x, y, w, h; };
static inline int hz_dentro(struct hz_rect r, int32_t px, int32_t py) { return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h; }

#define HZ_FICHAS_MAX   32
#define HZ_MAS_W        52      /* la ficha «+N» */

struct hz_barra_g {
    struct hz_rect barra;        /* toda la barra */
    struct hz_rect fichas;       /* la zona de las fichas */
    struct hz_rect soma;         /* orbe pequeno y estado de SOMA (a la izquierda: abre el panel de SOMA) */
    struct hz_rect red, hora, ayuda, apagar;
    struct hz_rect monitor;      /* SOMA_568_BARRA_CAJONES: el monitor del sistema (abre su cajon) */
    struct hz_rect privacidad;   /* SOMA_604_PERMISOS: camara, microfono o pantalla en uso (w = 0 si nada) */
    struct hz_rect avisos;       /* SOMA_609_AVISOS: la campana del centro de avisos */
    struct hz_rect captura;      /* SOMA_614_CAPTURA_BARRA: foto y video de la pantalla */
    struct hz_rect bateria;      /* SOMA_615_BATERIA: w = 0 sin bateria */
    int soma_texto;              /* 1 = cabe el texto del estado de SOMA */
    struct hz_rect estado;       /* SOMA_921_BARRA_FLOTANTE: la solapa de la derecha (de los avisos, o la privacidad, al apagar) */
};
#define HZ_SOLAPA_F     14      /* SOMA_921: lo que ocupan las curvas de la union de una solapa con el borde (HZ_CJ_F) */

/* alto de la barra segun el alto de la pantalla: 40 px a 720..1399, 48 desde 1400, 36 por debajo de 600 */
static inline int32_t hz_barra_alto(uint32_t alto)
{
    if (alto >= 1400u) return 48;
    if (alto < 600u) return 36;
    return 40;
}

/* SOMA_489_HZ_UNICO: la barra arriba (por defecto) o abajo. Una sola variable para todo el escritorio (gui.c es una sola unidad
 * de compilacion; cada prueba del anfitrion tiene la suya). */
static int hz_barra_arriba = 1;
static int hz_geom_bat;         /* SOMA_615_BATERIA: 1 = hay bateria (portatil): se ensena */
static int hz_geom_priv_n;      /* SOMA_604_PERMISOS: cuantos indicadores de privacidad hay que ensenar (0..3) */
/* y de la barra (arriba: 0; abajo: alto - su alto) */
static inline int32_t hz_barra_y(uint32_t alto) { return hz_barra_arriba ? 0 : (int32_t)alto - hz_barra_alto(alto); }

/* y esta sobre la barra (con un margen de m px hacia el escritorio) */
static inline int hz_y_en_barra(int32_t y, uint32_t alto, int32_t m)
{
    int32_t by = hz_barra_y(alto), bh = hz_barra_alto(alto);
    return hz_barra_arriba ? (y >= 0 && y < bh + m) : (y >= by - m && y < (int32_t)alto);
}
/* donde poner una caja de alto h pegada a la barra, del lado del escritorio, con una separacion sep */
static inline int32_t hz_junto_barra_y(uint32_t alto, int32_t h, int32_t sep)
{
    return hz_barra_arriba ? hz_barra_alto(alto) + sep : (int32_t)alto - hz_barra_alto(alto) - h - sep;
}

/* SOMA_938_BARRA_ESCONDIDA: la barra se esconde como el dock de abajo (hz_barra_auto = 1, lo de siempre en el escritorio): las
 * ventanas tienen toda la pantalla y cada solapa de la barra (SOMA, el dock de lo abierto, el estado) se mete en el borde cuando
 * una ventana le tapa el sitio; acercar el raton al borde (o tocarlo con el dedo) la saca por encima. Con 0, la barra fija de antes:
 * las ventanas no suben a su franja. Aqui vale 0 para que las pruebas de geometria de siempre sigan igual; gui.c lo pone a 1. */
static int hz_barra_auto = 0;

/* la pantalla sin la franja de la barra (la de siempre: los iconos del escritorio y los cajones nunca van debajo de la barra) */
static inline struct hz_rect hz_area_barra(uint32_t ancho, uint32_t alto)
{
    struct hz_rect r = { 0, hz_barra_arriba ? hz_barra_alto(alto) : 0, (int32_t)ancho, (int32_t)alto - hz_barra_alto(alto) };
    if (r.h < 0) r.h = 0;
    return r;
}
/* area util para las ventanas: toda la pantalla menos la barra; SOMA_938_BARRA_ESCONDIDA: con la barra que se esconde, toda */
static inline struct hz_rect hz_area_util(uint32_t ancho, uint32_t alto)
{
    if (hz_barra_auto) { struct hz_rect t = { 0, 0, (int32_t)ancho, (int32_t)alto }; return t; }
    return hz_area_barra(ancho, alto);
}

/* SOMA_938_BARRA_ESCONDIDA: las tres solapas de la barra, cada una con su estado (como el dock de abajo) */
enum { HZB_SOMA = 0, HZB_DOCK, HZB_ESTADO, HZB_N };
#define HZB_PEST_W  56      /* la pestana que queda en el borde con la solapa escondida */
#define HZB_PEST_H  8
#define HZB_TOQUE   24      /* con el dedo, tocar a menos de esto del borde la saca */
/* la pestana de la solapa p (su sitio sin esconder), centrada en ella y pegada al borde de la barra */
static inline struct hz_rect hz_pieza_pestana(struct hz_rect p, uint32_t alto)
{
    struct hz_rect t = { p.x + p.w / 2 - HZB_PEST_W / 2, hz_barra_arriba ? 0 : (int32_t)alto - HZB_PEST_H, HZB_PEST_W, HZB_PEST_H };
    if (p.w <= 0) t.w = 0;
    return t;
}
/* el raton llama a la solapa escondida: en el borde (los 3 px de fuera) a lo ancho de su sitio, con 30 px de margen, o sobre su
 * pestana (6 px de margen) */
static inline int hz_pieza_llama(struct hz_rect p, uint32_t alto, int32_t x, int32_t y)
{
    if (p.w <= 0 || x < p.x - 30 || x >= p.x + p.w + 30) return 0;
    struct hz_rect t = hz_pieza_pestana(p, alto);
    if (x >= t.x - 6 && x < t.x + t.w + 6 && (hz_barra_arriba ? y < t.y + t.h + 6 : y >= t.y - 6)) return 1;
    return hz_barra_arriba ? y <= 2 : y >= (int32_t)alto - 3;
}
/* el dedo la llama: un toque a menos de HZB_TOQUE px del borde, a lo ancho de su sitio */
static inline int hz_pieza_toque(struct hz_rect p, uint32_t alto, int32_t x, int32_t y)
{
    if (p.w <= 0 || x < p.x - 10 || x >= p.x + p.w + 10) return 0;
    return hz_barra_arriba ? y < HZB_TOQUE : y >= (int32_t)alto - HZB_TOQUE;
}
/* el raton sigue cerca de la solapa ya sacada (m px de margen hacia el escritorio y a los lados): no se esconde todavia */
static inline int hz_pieza_cerca(struct hz_rect p, uint32_t alto, int32_t x, int32_t y, int32_t m)
{
    if (p.w <= 0 || x < p.x - m || x >= p.x + p.w + m) return 0;
    return hz_barra_arriba ? y < p.y + p.h + m : y >= (int32_t)alto - p.h - m;
}
/* la solapa p (su sitio sin esconder) esta tapada por el rectangulo r */
static inline int hz_pieza_tapa(struct hz_rect p, struct hz_rect r)
{
    return p.w > 0 && r.x < p.x + p.w && r.x + r.w > p.x && r.y < p.y + p.h && r.y + r.h > p.y;
}
/* SOMA_945_DOCKS_SUAVES: una solapa (o el dock) que se da la vuelta a medio salir o a medio meterse sigue DESDE donde estaba, no
 * desde el principio (antes daba un salto: medio fuera, de golpe escondida, y vuelta a salir). de y a: fraccion al empezar y la de
 * destino (0..1024); e: lo que va de animacion (0..1024, ya suavizado). La duracion, la parte que le queda del recorrido entero. */
static inline int hz_anim_frac(int de, int a, int e)
{
    if (e <= 0) return de;
    if (e >= 1024) return a;
    return de + (a - de) * e / 1024;
}
static inline uint32_t hz_anim_dur(uint32_t total, int de, int a)
{
    int d = a > de ? a - de : de - a;
    uint32_t r = total * (uint32_t)d / 1024u;
    return r < 40u ? 40u : r;
}
/* SOMA_945_DOCKS_SUAVES: el raton tiene que quedarse un momento en el borde (HZB_ESPERA_MS) para sacar una solapa o el dock: al ir
 * deprisa a la esquina a cerrar una ventana maximizada, su boton esta justo debajo y la solapa se lo tapaba. *desde: cuando llego
 * al borde (0 = no esta). 1 = ya */
#define HZB_ESPERA_MS 140u
static inline int hz_espera_borde(uint64_t *desde, int en_borde, uint64_t t, uint32_t ms)
{
    if (!en_borde) { *desde = 0; return 0; }
    if (!*desde) *desde = t ? t : 1;
    return t >= *desde && t - *desde >= ms;
}
/* cuanto se corre hacia el borde una solapa de alto h que se ve en la fraccion f (0..1024): 0 a la vista; escondida, del todo
 * fuera de la pantalla (con las curvas de su union) */
static inline int32_t hz_pieza_corre(int32_t h, int f)
{
    if (f >= 1024) return 0;
    if (f < 0) f = 0;
    return (h + HZ_SOLAPA_F + 4) * (1024 - f) / 1024;
}

/* tw_soma: ancho del texto del estado de SOMA (negativo = sin texto: solo el orbe); tw_hora: ancho de la hora (px) */
static inline void hz_barra_geom(uint32_t ancho, uint32_t alto, int32_t tw_soma, int32_t tw_hora, struct hz_barra_g *g)
{
    int32_t W = (int32_t)ancho, H = (int32_t)alto, bh = hz_barra_alto(alto);
    int32_t by = hz_barra_arriba ? 0 : H - bh;                /* SOMA_489_HZ_UNICO */
    int32_t m = 6, ih = bh - 2 * m, y = by + m;
    g->barra.x = 0; g->barra.y = by; g->barra.w = W; g->barra.h = bh;
    /* de derecha a izquierda: apagar, ayuda, hora, red */
    int32_t x = W - 6;
    g->apagar.w = ih; x -= g->apagar.w; g->apagar.x = x; g->apagar.y = y; g->apagar.h = ih;
    x -= 4; g->ayuda.w = ih; x -= g->ayuda.w; g->ayuda.x = x; g->ayuda.y = y; g->ayuda.h = ih;
    x -= 6; g->hora.w = tw_hora + 16; x -= g->hora.w; g->hora.x = x; g->hora.y = y; g->hora.h = ih;
    g->bateria.w = hz_geom_bat ? ih + 34 : 0;                                                            /* SOMA_615_BATERIA */
    if (g->bateria.w) { x -= 4; x -= g->bateria.w; } g->bateria.x = x; g->bateria.y = y; g->bateria.h = ih;
    x -= 4; g->red.w = ih; x -= g->red.w; g->red.x = x; g->red.y = y; g->red.h = ih;
    x -= 4; g->monitor.w = ih; x -= g->monitor.w; g->monitor.x = x; g->monitor.y = y; g->monitor.h = ih;   /* SOMA_568_BARRA_CAJONES */
    x -= 4; g->captura.w = ih; x -= g->captura.w; g->captura.x = x; g->captura.y = y; g->captura.h = ih;     /* SOMA_614_CAPTURA_BARRA */
    x -= 4; g->avisos.w = ih; x -= g->avisos.w; g->avisos.x = x; g->avisos.y = y; g->avisos.h = ih;        /* SOMA_609_AVISOS */
    g->privacidad.w = hz_geom_priv_n > 0 ? hz_geom_priv_n * 20 + 12 : 0;                                   /* SOMA_604_PERMISOS */
    if (g->privacidad.w) { x -= 4; x -= g->privacidad.w; } g->privacidad.x = x; g->privacidad.y = y; g->privacidad.h = ih;
    x -= 10;
    /* SOMA_921_BARRA_FLOTANTE: la solapa de la derecha, hasta la esquina */
    g->estado.x = x; g->estado.y = by; g->estado.w = W - x; g->estado.h = bh;
    x -= HZ_SOLAPA_F + 6;                                     /* la curva de su union con el borde, y un poco de aire */
    /* a la izquierda, SOMA: una solapa en la esquina con el orbe y dos lineas (tw_soma: lo que mide la mas larga) */
    int32_t libre = x - 8;
    int32_t con_texto = 12 + (bh - 8) + 10 + tw_soma + 16;
    g->soma_texto = tw_soma >= 0 && libre - con_texto - HZ_SOLAPA_F >= 220;   /* con el texto, que queden al menos 220 px para el dock */
    g->soma.x = 0; g->soma.y = by; g->soma.h = bh;
    g->soma.w = g->soma_texto ? con_texto : bh + 12;
    g->fichas.x = g->soma.x + g->soma.w + HZ_SOLAPA_F + 6; g->fichas.y = y; g->fichas.h = ih;
    g->fichas.w = x - g->fichas.x;
    if (g->fichas.w < HZ_MAS_W) g->fichas.w = HZ_MAS_W;
}

/* SOMA_921_BARRA_FLOTANTE: el dock de lo abierto. n iconos de lado `lado` (el alto de la zona), centrados en cx dentro de la zona;
 * si no caben, el ultimo hueco es «+N». En *dock, la solapa entera (con su margen; alto = zona.h, sin contar lo que ocupa la
 * barra por encima y por debajo: lo pone quien dibuja). Devuelve cuantos iconos se ven. */
#define HZ_DOCK_PAD     10
#define HZ_DOCK_GAP     4
static inline int hz_dock_reparto(struct hz_rect zona, int n, int32_t lado, int32_t cx, struct hz_rect *out, struct hz_rect *mas, struct hz_rect *dock)
{
    int32_t slot = lado + 8;
    mas->x = mas->y = mas->w = mas->h = 0;
    dock->x = dock->y = dock->w = dock->h = 0;
    if (n <= 0 || zona.w <= 0) return 0;
    if (n > HZ_FICHAS_MAX) n = HZ_FICHAS_MAX;
    int vis = n, con_mas = 0;
    int32_t ancho = 2 * HZ_DOCK_PAD + n * slot + (n - 1) * HZ_DOCK_GAP;
    if (ancho > zona.w) {
        con_mas = 1;
        vis = (zona.w - 2 * HZ_DOCK_PAD - slot) / (slot + HZ_DOCK_GAP);   /* los que caben y aun el «+N» */
        if (vis < 0) vis = 0;
        if (vis > n - 1) vis = n - 1;
        ancho = 2 * HZ_DOCK_PAD + (vis + 1) * slot + vis * HZ_DOCK_GAP;
        if (ancho > zona.w) ancho = zona.w;
    }
    int32_t x = cx - ancho / 2;
    if (x + ancho > zona.x + zona.w) x = zona.x + zona.w - ancho;
    if (x < zona.x) x = zona.x;
    dock->x = x; dock->y = zona.y; dock->w = ancho; dock->h = zona.h;
    int32_t px = x + HZ_DOCK_PAD;
    for (int i = 0; i < vis; ++i) { out[i].x = px; out[i].y = zona.y; out[i].w = slot; out[i].h = zona.h; px += slot + HZ_DOCK_GAP; }
    if (con_mas) { mas->x = px; mas->y = zona.y; mas->w = slot; mas->h = zona.h; }
    return vis;
}

/* Reparto de las fichas: `n` fichas con los anchos que querrian (deseado[i], ya con icono y margenes). Devuelve cuantas se ven;
 * si no caben todas, la ultima posicion es «+N» (en *mas el rectangulo, con w > 0). Cada ficha mide entre 72 y 200 px; si no
 * caben con su ancho se estrechan todas por igual hasta 72 antes de recurrir a «+N». */
static inline int hz_fichas_reparto(struct hz_rect zona, int n, const int32_t *deseado, struct hz_rect *out, struct hz_rect *mas)
{
    const int32_t gap = 6, minw = 72, maxw = 200;
    mas->x = mas->y = mas->w = mas->h = 0;
    if (n <= 0) return 0;
    if (n > HZ_FICHAS_MAX) n = HZ_FICHAS_MAX;
    int32_t w[HZ_FICHAS_MAX], total = 0;
    for (int i = 0; i < n; ++i) { w[i] = deseado[i] < minw ? minw : deseado[i] > maxw ? maxw : deseado[i]; total += w[i] + (i ? gap : 0); }
    int vis = n;
    if (total > zona.w) {
        /* estrechar por igual */
        int32_t igual = (zona.w - gap * (n - 1)) / n;
        if (igual >= minw) { for (int i = 0; i < n; ++i) if (w[i] > igual) w[i] = igual; }
        else {
            vis = (zona.w - HZ_MAS_W) / (minw + gap);
            if (vis < 0) vis = 0;
            if (vis > n - 1) vis = n - 1;
            for (int i = 0; i < vis; ++i) w[i] = minw;
            if (vis > 0) {                                 /* lo que sobra, repartido entre las visibles */
                int32_t sobra = zona.w - HZ_MAS_W - gap - vis * (minw + gap) + gap;
                int32_t extra = sobra / vis; if (extra > maxw - minw) extra = maxw - minw;
                if (extra > 0) for (int i = 0; i < vis; ++i) w[i] += extra;
            }
        }
    }
    int32_t x = zona.x;
    for (int i = 0; i < vis; ++i) { out[i].x = x; out[i].y = zona.y; out[i].w = w[i]; out[i].h = zona.h; x += w[i] + gap; }
    if (vis < n) { mas->x = x; mas->y = zona.y; mas->w = HZ_MAS_W; mas->h = zona.h; }
    return vis;
}

/* La ventana (x, y, w, h) con la barra puesta: dentro del area util, con su titulo siempre alcanzable. No la agranda; la
 * achica solo si es mas alta o mas ancha que el area. min_w/min_h: lo minimo que admite la aplicacion. */
static inline void hz_encaja(struct hz_rect area, int32_t min_w, int32_t min_h, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (*w > area.w) *w = area.w;
    if (*h > area.h) *h = area.h;
    if (*w < min_w && min_w <= area.w) *w = min_w;
    if (*h < min_h && min_h <= area.h) *h = min_h;
    if (*x + *w > area.x + area.w) *x = area.x + area.w - *w;
    if (*y + *h > area.y + area.h) *y = area.y + area.h - *h;
    if (*x < area.x) *x = area.x;
    if (*y < area.y) *y = area.y;
}

/* ---- SOMA_476_HZ_COLUMNAS: columnas (nunca filas). Dos como norma; tres con 1920 px de ancho util o mas. ----
 * Los cortes son las x de separacion entre columnas (n-1 cortes, absolutos). Hueco de HZ_COL_HUECO px entre columnas y en los bordes. */
#define HZ_COL_HUECO    6
#define HZ_COL_MAX      3
static inline int hz_col_num(struct hz_rect a) { return a.w >= 1920 ? 3 : 2; }
static inline void hz_col_cortes_iguales(struct hz_rect a, int n, int32_t *corte)
{
    for (int i = 0; i < n - 1; ++i) corte[i] = a.x + (int32_t)((int64_t)a.w * (i + 1) / n);
}
/* rectangulo de la columna c (0..n-1) */
static inline struct hz_rect hz_col_rect(struct hz_rect a, int n, const int32_t *corte, int c)
{
    const int32_t H = HZ_COL_HUECO;
    int32_t x0 = c == 0 ? a.x + H : corte[c - 1] + H / 2;
    int32_t x1 = c == n - 1 ? a.x + a.w - H : corte[c] - H / 2;
    struct hz_rect r = { x0, a.y + H, x1 - x0, a.h - 2 * H };
    if (r.w < 0) r.w = 0;
    if (r.h < 0) r.h = 0;
    return r;
}
/* 1 si todas las columnas tienen al menos el ancho minimo que piden (min[c] = 0: columna libre) */
static inline int hz_col_caben(struct hz_rect a, int n, const int32_t *corte, const int32_t *min)
{
    for (int c = 0; c < n; ++c) if (min[c] > 0 && hz_col_rect(a, n, corte, c).w < min[c]) return 0;
    return 1;
}
/* mueve el corte k hasta x sin dejar ninguna columna por debajo de su minimo ni sin orden; devuelve el corte resultante */
static inline int32_t hz_col_mueve_corte(struct hz_rect a, int n, int32_t *corte, int k, int32_t x, const int32_t *min)
{
    if (n < 2 || n > HZ_COL_MAX || k < 0 || k >= n - 1) return 0;
    const int32_t H = HZ_COL_HUECO;
    int32_t izq_x0 = k == 0 ? a.x + H : corte[k - 1] + H / 2;
    int32_t der_x1 = k + 1 == n - 1 ? a.x + a.w - H : corte[k + 1] - H / 2;
    int32_t mi = min[k] > 120 ? min[k] : 120, md = min[k + 1] > 120 ? min[k + 1] : 120;   /* nunca una columna de menos de 120 px */
    int32_t lo = izq_x0 + mi + H / 2, hi = der_x1 - md - H / 2;
    if (lo > hi) return corte[k];                            /* no hay margen: no se mueve */
    if (x < lo) x = lo;
    if (x > hi) x = hi;
    corte[k] = x;
    return x;
}
#endif
