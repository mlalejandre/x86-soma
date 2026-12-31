#include "medidas.h"   /* SOMA_396_RENDIMIENTO */
#include "mouse.h"
#include "tactil.h"                /* SOMA_617_TACTIL */
#include "idt.h"                   /* timer_get_uptime_ms */
static int32_t tac_px, tac_py;     /* SOMA_617_TACTIL: donde esta el cursor (lo que dibujo el escritorio + lo entregado desde entonces) */
#include "gui.h"
#include "fb.h"
#include "io.h"
#include "arch.h"
#ifdef __x86_64__
#include "i8042.h"                  /* SOMA_155_T480S */
#ifdef __x86_64__
#include "syn_gest.h"                /* SOMA_167_T480S */
#include "fs.h"
#include "console.h"
#include "bootfb.h"
#include "idt.h"
void trackpad_apply_config(void);
#endif
#endif
#include "cursors/cursor_arrow.h"
#include "cursors/cursor_crosshair.h"
#include "cursors/cursor_hand.h"

#define MAX_CURSOR_DIM 32
static uint32_t cursor_argb[MAX_CURSOR_DIM * MAX_CURSOR_DIM];

struct soma_cursor_entry {
    const char *name;
    const char *desc;
    uint32_t width;
    uint32_t height;
    const uint8_t *data;
};

/* Mapas de bits de siempre (la mano y la cruz); el resto se dibuja con formas vectoriales (PARCHE 085) */
static const struct soma_cursor_entry CURSOR_REGISTRY[CURSOR_COUNT] = {
    [CURSOR_ARROW]       = { "arrow",     "Flecha (vectorial, suavizada)",       CURSOR_ARROW_W, CURSOR_ARROW_H, (const uint8_t *)cursor_arrow_data },
    [CURSOR_CROSSHAIR]   = { "crosshair", "Cruz de seleccion y diseno",          CURSOR_CROSS_W, CURSOR_CROSS_H, (const uint8_t *)cursor_cross_data },
    [CURSOR_HAND]        = { "hand",      "Mano de navegacion y enlaces",        CURSOR_HAND_W,  CURSOR_HAND_H,  (const uint8_t *)cursor_hand_data },
    [CURSOR_RESIZE_H]    = { "resize-h",  "Redimensionar en horizontal",         0, 0, 0 },
    [CURSOR_RESIZE_V]    = { "resize-v",  "Redimensionar en vertical",           0, 0, 0 },
    [CURSOR_RESIZE_NWSE] = { "resize-nwse", "Redimensionar en diagonal (\\)",   0, 0, 0 },
    [CURSOR_RESIZE_NESW] = { "resize-nesw", "Redimensionar en diagonal (/)",    0, 0, 0 },
    [CURSOR_MOVE]        = { "move",      "Mover",                               0, 0, 0 },
    [CURSOR_TEXT]        = { "text",      "Texto (I)",                           0, 0, 0 },
};

/* ---------------------------------------------------------------- PARCHE 085: punteros vectoriales
 * Cada forma es uno o varios poligonos en 1/4 de pixel. Se rasteriza a 4x4 submuestras por pixel (relleno), se dilata 1,25 px para
 * el borde negro y se anade una sombra suave desplazada. Resultado ARGB con alfa (fb_present ya mezcla el puntero con el fondo). */
#define CS 24                    /* lado del puntero */
#define SS 4                     /* submuestras por pixel y eje */
#define GW (CS * SS)
static uint8_t g_fill[GW * GW], g_tmp[GW * GW];
struct cpoly { int n; int16_t v[16][2]; };      /* vertices en 1/4 px */
static int in_poly(const struct cpoly *p, int x, int y)   /* x, y: centro de submuestra en 1/8 px (2x+1) */
{
    int in = 0;
    for (int i = 0, j = p->n - 1; i < p->n; j = i++) {
        int xi = p->v[i][0] * 2, yi = p->v[i][1] * 2, xj = p->v[j][0] * 2, yj = p->v[j][1] * 2;
        if ((yi > y) != (yj > y)) {
            int64_t lhs = (int64_t)(x - xi) * (yj - yi), rhs = (int64_t)(xj - xi) * (y - yi);
            if ((yj - yi) > 0 ? lhs < rhs : lhs > rhs) in = !in;
        }
    }
    return in;
}
static void raster(const struct cpoly *ps, int np)
{
    for (int y = 0; y < GW; y++) for (int x = 0; x < GW; x++) {
        int v = 0;
        for (int k = 0; k < np && !v; k++) v = in_poly(&ps[k], 2 * x + 1, 2 * y + 1);
        g_fill[y * GW + x] = (uint8_t)v;
    }
}
static void dilate(const uint8_t *src, uint8_t *dst, int r)
{
    for (int y = 0; y < GW; y++) for (int x = 0; x < GW; x++) {
        int v = 0;
        for (int dy = -r; dy <= r && !v; dy++) for (int dx = -r; dx <= r && !v; dx++) {
            if (dx * dx + dy * dy > r * r + r) continue;
            int xx = x + dx, yy = y + dy;
            if (xx >= 0 && yy >= 0 && xx < GW && yy < GW && src[yy * GW + xx]) v = 1;
        }
        dst[y * GW + x] = (uint8_t)v;
    }
}
static uint32_t g_vec[CURSOR_COUNT][CS * CS]; static uint8_t g_vec_ok[CURSOR_COUNT];
static int cov(const uint8_t *m, int px, int py, int ox, int oy)   /* cobertura 0..16 del pixel desplazado en submuestras */
{
    int c = 0;
    for (int sy = 0; sy < SS; sy++) for (int sx = 0; sx < SS; sx++) {
        int x = px * SS + sx - ox, y = py * SS + sy - oy;
        if (x >= 0 && y >= 0 && x < GW && y < GW && m[y * GW + x]) c++;
    }
    return c;
}
static void compose(uint32_t *out)
{
    dilate(g_fill, g_tmp, 5);                                      /* borde de 1,25 px */
    for (int y = 0; y < CS; y++) for (int x = 0; x < CS; x++) {
        int f = cov(g_fill, x, y, 0, 0), o = cov(g_tmp, x, y, 0, 0);
        int sh = 0;                                                /* sombra: borde desplazado 1,5 px y difuminado */
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) sh += cov(g_tmp, x + dx, y + dy, 6, 6);
        sh = sh * 90 / (16 * 9);                                   /* alfa maxima ~90 */
        /* capas: sombra -> borde negro -> relleno blanco */
        uint32_t a = (uint32_t)sh, r = 0, g = 0, b = 0;
        uint32_t ao = (uint32_t)(o * 255 / 16);
        a = ao + a * (255 - ao) / 255;                              /* negro sobre sombra (ambos negros) */
        uint32_t af = (uint32_t)(f * 255 / 16);
        uint32_t A = af + a * (255 - af) / 255;
        if (A) { uint32_t w = af * 255 / A; r = g = b = w; }     /* blanco premultiplicado entre lo negro */
        out[y * CS + x] = A ? (A << 24 | r << 16 | g << 8 | b) : 0;
    }
}
#define Q(x) ((int16_t)((x) * 4))
static void rot45(struct cpoly *p, int sign)                       /* gira 45 grados alrededor del centro (12,12) */
{
    for (int i = 0; i < p->n; i++) {
        int x = p->v[i][0] - Q(12), y = p->v[i][1] - Q(12);
        int nx = (x * 181 - sign * y * 181) / 256, ny = (sign * x * 181 + y * 181) / 256;
        p->v[i][0] = (int16_t)(nx + Q(12)); p->v[i][1] = (int16_t)(ny + Q(12));
    }
}
static void transpose(struct cpoly *p) { for (int i = 0; i < p->n; i++) { int16_t t = p->v[i][0]; p->v[i][0] = p->v[i][1]; p->v[i][1] = t; } }
static const struct cpoly ARROW = { 7, { { Q(2), Q(1) }, { Q(2), Q(18) }, { Q(6), Q(14) }, { Q(9), Q(21) }, { Q(12), Q(19) + 2 }, { Q(9) + 1, Q(13) }, { Q(14), Q(13) } } };
static const struct cpoly DOUBLE_H = { 10, { { Q(1), Q(12) }, { Q(6), Q(7) }, { Q(6), Q(10) }, { Q(18), Q(10) }, { Q(18), Q(7) }, { Q(23), Q(12) },
                                              { Q(18), Q(17) }, { Q(18), Q(14) }, { Q(6), Q(14) }, { Q(6), Q(17) } } };
static const struct cpoly CROSS_H = { 10, { { Q(1), Q(12) }, { Q(5), Q(8) }, { Q(5), Q(11) }, { Q(19), Q(11) }, { Q(19), Q(8) }, { Q(23), Q(12) },
                                             { Q(19), Q(16) }, { Q(19), Q(13) }, { Q(5), Q(13) }, { Q(5), Q(16) } } };
static int g_hot[CURSOR_COUNT][2];
static void build_vec(int id)
{
    struct cpoly p[3]; int n = 0;
    switch (id) {
    case CURSOR_ARROW: p[0] = ARROW; n = 1; g_hot[id][0] = 2; g_hot[id][1] = 1; break;
    case CURSOR_RESIZE_H: p[0] = DOUBLE_H; n = 1; break;
    case CURSOR_RESIZE_V: p[0] = DOUBLE_H; transpose(&p[0]); n = 1; break;
    case CURSOR_RESIZE_NWSE: p[0] = DOUBLE_H; rot45(&p[0], 1); n = 1; break;
    case CURSOR_RESIZE_NESW: p[0] = DOUBLE_H; rot45(&p[0], -1); n = 1; break;
    case CURSOR_MOVE: p[0] = CROSS_H; p[1] = CROSS_H; transpose(&p[1]); n = 2; break;
    case CURSOR_TEXT: {
        static const struct cpoly bar = { 4, { { Q(11), Q(4) }, { Q(13), Q(4) }, { Q(13), Q(20) }, { Q(11), Q(20) } } };
        static const struct cpoly top = { 4, { { Q(8), Q(3) }, { Q(16), Q(3) }, { Q(16), Q(5) }, { Q(8), Q(5) } } };
        static const struct cpoly bot = { 4, { { Q(8), Q(19) }, { Q(16), Q(19) }, { Q(16), Q(21) }, { Q(8), Q(21) } } };
        p[0] = bar; p[1] = top; p[2] = bot; n = 3; break; }
    default: return;
    }
    if (id != CURSOR_ARROW) { g_hot[id][0] = 12; g_hot[id][1] = 12; }
    raster(p, n);
    compose(g_vec[id]);
    g_vec_ok[id] = 1;
}

static int active_cursor_id = CURSOR_ARROW;
static uint8_t mouse_cycle = 0;
static uint8_t mouse_packet[4];
static int mouse_intelli = 0;           /* SOMA_PARCHE_024_TERM: IntelliMouse (rueda): paquetes de 4 bytes */
static int mouse_wheel_acc = 0;
static int32_t rueda_fina_acc; static int rueda_dedos;   /* SOMA_1304_RUEDA: lo de los dedos y el TrackPoint, sin partir en muescas (1/65536), y si se han levantado o han vuelto a tocar */
static int mouse_right_prev = 0, mouse_right_down = 0, mouse_right_clicks = 0;
static int mouse_left_prev = 0;
static int mouse_left_down = 0;

static void reload_cursor_bitmap(void)
{
    int id = active_cursor_id;
    if (id != CURSOR_HAND && id != CURSOR_CROSSHAIR) {
        if (!g_vec_ok[id]) build_vec(id);
        if (g_vec_ok[id]) { fb_cursor_set_image(g_vec[id], CS, CS); fb_cursor_set_hotspot(g_hot[id][0], g_hot[id][1]); return; }
    }
    const struct soma_cursor_entry *c = &CURSOR_REGISTRY[id];
    uint32_t w = c->width;
    uint32_t h = c->height;

    for (uint32_t r = 0; r < h; ++r) {
        for (uint32_t col = 0; col < w; ++col) {
            uint8_t pix = c->data[r * w + col];
            if (pix == 1) {
                cursor_argb[r * w + col] = 0xFF000000; /* Borde negro opaco */
            } else if (pix == 2) {
                cursor_argb[r * w + col] = 0xFFFFFFFF; /* Relleno blanco opaco */
            } else {
                cursor_argb[r * w + col] = 0x00000000; /* Transparente */
            }
        }
    }
    fb_cursor_set_image(cursor_argb, (int32_t)w, (int32_t)h);
    fb_cursor_set_hotspot(id == CURSOR_CROSSHAIR ? (int32_t)w / 2 : 0, id == CURSOR_CROSSHAIR ? (int32_t)h / 2 : 0);
}

static int cursor_oculto;                 /* SOMA_1206_PC_VGA */
void mouse_oculta(int si)
{
    static const uint32_t nada[1] = { 0 };
    if (!si == !cursor_oculto) return;
    cursor_oculto = si;
    if (si) { fb_cursor_set_image(nada, 1, 1); fb_cursor_set_hotspot(0, 0); } else reload_cursor_bitmap();
}
int mouse_set_cursor(int cursor_id)
{
    if (cursor_id < 0 || cursor_id >= CURSOR_COUNT) return 0;
    cursor_oculto = 0;
    active_cursor_id = cursor_id;
    reload_cursor_bitmap();
    return 1;
}

int mouse_set_cursor_by_name(const char *name)
{
    if (!name || !*name) return 0;
    for (int i = 0; i < CURSOR_COUNT; ++i) {
        const char *a = name, *b = CURSOR_REGISTRY[i].name;
        int eq = 1;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
            if (ca != cb) { eq = 0; break; }
            a++; b++;
        }
        if (eq && *a == '\0' && *b == '\0') {
            active_cursor_id = i;
            reload_cursor_bitmap();
            return 1;
        }
    }
    return 0;
}

int mouse_get_current_cursor(void)
{
    return active_cursor_id;
}

const char *mouse_get_cursor_name(int cursor_id)
{
    if (cursor_id < 0 || cursor_id >= CURSOR_COUNT) return "";
    return CURSOR_REGISTRY[cursor_id].name;
}

const char *mouse_get_cursor_desc(int cursor_id)
{
    if (cursor_id < 0 || cursor_id >= CURSOR_COUNT) return "";
    return CURSOR_REGISTRY[cursor_id].desc;
}

int mouse_get_cursor_count(void)
{
    return CURSOR_COUNT;
}

void mouse_erase_cursor(void)
{
    fb_cursor_hide();
}

void mouse_draw_cursor(int32_t mx, int32_t my)
{
    tac_px = mx; tac_py = my;                                            /* SOMA_617_TACTIL */
    fb_cursor_show(mx, my);
}

void mouse_shutdown(void)
{
#ifdef __x86_64__
    /* SOMA_155_T480S: el controlador ya esta configurado (i8042_init); solo se para el envio de movimientos */
    if (i8042_aux_present()) i8042_aux_stream(0);
    mouse_cycle = 0;
#endif
}

void mouse_init(void)
{
#ifdef __x86_64__
    /* SOMA_155_T480S: antes esta funcion reprogramaba el 8042 entero cada vez que se abria la GUI (y sin mirar el estado del
     * firmware). Ahora la inicializacion es la de i8042_init (estilo Linux) y aqui solo se reanuda el envio de paquetes. */
    mouse_intelli = i8042_aux_wheel();
    mouse_cycle = 0;
    if (i8042_aux_present()) i8042_aux_stream(1);
    trackpad_apply_config();                                 /* SOMA_167_T480S: gestos (modo absoluto) si se puede */
    reload_cursor_bitmap();
#else
    reload_cursor_bitmap();                          /* PARCHE 064: sin PS/2 solo hace falta la imagen del cursor (el raton llega por USB) */
#endif
}

#ifdef __x86_64__
/* SOMA_155_T480S: puntero del trackpad. Aceleracion sencilla segun la velocidad (como el perfil "adaptive" de libinput, pero
 * en entero): de 1x a ~2,9x, y x1,5 en pantallas de 2400 px o mas. Con el boton central pulsado, el TrackPoint (o el
 * trackpad) desplaza en vez de mover el puntero (lo que hace Linux con el TrackPoint). Solo para el trackpad Synaptics:
 * con un raton normal o en QEMU todo queda como antes. */
static int32_t acc_rx, acc_ry, mid_prev;
static void touchpad_shape(int32_t *dx, int32_t *dy)
{
    int middle = (mouse_packet[0] & 0x04) ? 1 : 0;
    if (middle) {
        rueda_fina_acc += *dy * (65536 / 12);                        /* positivo = hacia arriba */
        *dx = 0; *dy = 0;
        mid_prev = 1;
        return;
    }
    mid_prev = 0;
    int32_t ax = *dx < 0 ? -*dx : *dx, ay = *dy < 0 ? -*dy : *dy, v = ax > ay ? ax : ay;
    if (v > 20) v = 20;
    int32_t f = 256 + v * 24;                                      /* factor en 1/256 */
    if (fb_get_width() >= 2400u) f = f * 3 / 2;
    acc_rx += *dx * f; acc_ry += *dy * f;
    *dx = acc_rx / 256; *dy = acc_ry / 256;
    acc_rx -= *dx * 256; acc_ry -= *dy * 256;
}
static uint64_t mouse_t_last;

/* ---- SOMA_167_T480S: trackpad en modo absoluto (gestos). Configuracion en /etc/trackpad.conf:
 *   modo=gestos|relativo  natural=0|1  toque=0|1  velocidad=1..10
 * Si en modo absoluto llegan paquetes que no encajan (otro trackpad, firmware raro), se vuelve solo al modo relativo. */
static struct syn_state g_syn;
static uint8_t syn_pkt[6]; static int syn_n;
static uint32_t syn_bad_bytes, syn_good_at, syn_fallbacks;
static int tp_mode_gestos = 1, tp_natural = 0, tp_tap = 1, tp_speed = 5;
static int conf_val(const char *b, const char *k, int def)
{
    for (int i = 0; b[i]; i++) {
        if (i && b[i - 1] != '\n' && b[i - 1] != ' ') continue;
        int j = 0; while (k[j] && b[i + j] == k[j]) j++;
        if (k[j] || b[i + j] != '=') continue;
        const char *v = b + i + j + 1;
        if (*v == 'g') return 1;
        if (*v == 'r') return 0;
        int n = 0; while (*v >= '0' && *v <= '9') n = n * 10 + (*v++ - '0');
        return n;
    }
    return def;
}
void trackpad_apply_config(void)
{
    if (!i8042_touchpad()) return;
    static char b[160]; int n = vfs_read("/etc/trackpad.conf", b, sizeof b - 1);
    if (n > 0) { b[n] = 0; tp_mode_gestos = conf_val(b, "modo", 1); tp_natural = conf_val(b, "natural", 0); tp_tap = conf_val(b, "toque", 1); tp_speed = conf_val(b, "velocidad", 5); }
    if (bootinfo_disabled("gestos")) tp_mode_gestos = 0;
    struct syn_cfg c = { i8042_syn_clickpad(), tp_natural, tp_tap, tp_speed, fb_get_width() >= 2400u };
    syn_init(&g_syn, &c);
    syn_n = 0; syn_bad_bytes = 0; syn_good_at = (uint32_t)timer_get_uptime_ms();
    int want = tp_mode_gestos;
    if (want != i8042_touchpad_abs()) {
        int r = i8042_touchpad_set_abs(want);
        if (want && r != 0) kprint("TRACKPAD: el trackpad no acepto el modo absoluto: sigue en modo relativo\n");
    }
}
int trackpad_save_config(int gestos, int natural, int tap, int speed)
{
    tp_mode_gestos = gestos; tp_natural = natural; tp_tap = tap; tp_speed = speed;
    char b[96]; int k = 0; const char *a = gestos ? "modo=gestos\n" : "modo=relativo\n";
    while (*a) b[k++] = *a++;
    a = "natural="; while (*a) b[k++] = *a++; b[k++] = (char)('0' + (natural ? 1 : 0)); b[k++] = '\n';
    a = "toque="; while (*a) b[k++] = *a++; b[k++] = (char)('0' + (tap ? 1 : 0)); b[k++] = '\n';
    a = "velocidad="; while (*a) b[k++] = *a++; if (speed >= 10) { b[k++] = '1'; b[k++] = '0'; } else b[k++] = (char)('0' + speed); b[k++] = '\n';
    vfs_write("/etc/trackpad.conf", b, (uint32_t)k);
    trackpad_apply_config();
    return 0;
}
void trackpad_status(int *gestos, int *natural, int *tap, int *speed, const struct syn_state **st, uint32_t *fallbacks)
{
    *gestos = i8042_touchpad_abs(); *natural = tp_natural; *tap = tp_tap; *speed = tp_speed; *st = &g_syn; *fallbacks = syn_fallbacks;
}
static int syn_deliver(const struct syn_out *o, int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    *out_dx = o->dx; *out_dy = o->dy;
    rueda_fina_acc += o->fina; if (o->dedos) rueda_dedos = o->dedos;      /* SOMA_1304 */
    int left = o->buttons & 1, right = (o->buttons >> 1) & 1;
    if (left && !mouse_left_prev) *out_left_click = 1;
    mouse_left_prev = left; mouse_left_down = left;
    if (right && !mouse_right_prev) mouse_right_clicks++;
    mouse_right_prev = right; mouse_right_down = right;
    return o->dx || o->dy || o->fina || o->changed;
}
/* bytes del modo absoluto: paquetes de 6 con cabeceras fijas (b0 = 10xx0xxx, b3 = 11xx0xxx); si no encajan se resincroniza */
static int syn_poll(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    uint8_t b; uint64_t bt; struct syn_out o;
    uint32_t now = (uint32_t)timer_get_uptime_ms();
    while (i8042_aux_get(&b, &bt)) {
        if (syn_n && bt - mouse_t_last > 50u) syn_n = 0;
        mouse_t_last = bt;
        if (syn_n == 0 && (b & 0xC8) != 0x80) { syn_bad_bytes++; continue; }
        if (syn_n == 3 && (b & 0xC8) != 0xC0) { syn_bad_bytes++; syn_n = 0; continue; }
        syn_pkt[syn_n++] = b;
        if (syn_n < 6) continue;
        syn_n = 0;
        syn_good_at = now;
        syn_process(&g_syn, syn_pkt, (uint32_t)bt, &o);
        if (syn_deliver(&o, out_dx, out_dy, out_left_click)) return 1;
    }
    /* muchos bytes que no encajan y ningun paquete bueno en 2 s: este trackpad no habla asi -> modo relativo */
    if (syn_bad_bytes > 96 && now - syn_good_at > 2000u) {
        syn_fallbacks++;
        kprint("TRACKPAD: paquetes del modo absoluto incorrectos: vuelta al modo relativo (trackpad gestos para reintentar)\n");
        i8042_touchpad_set_abs(0);
        syn_bad_bytes = 0;
        return 0;
    }
    if (now - syn_good_at > 2000u) syn_bad_bytes = 0;
    syn_tick(&g_syn, now, &o);
    if (o.changed) return syn_deliver(&o, out_dx, out_dy, out_left_click);
    return 0;
}
#endif

static int mouse_finish_packet(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    int32_t dx = (int32_t)mouse_packet[1];
    int32_t dy = (int32_t)mouse_packet[2];
    if (mouse_packet[0] & 0x10) dx |= 0xFFFFFF00;
    if (mouse_packet[0] & 0x20) dy |= 0xFFFFFF00;
#ifdef __x86_64__
    if (i8042_touchpad()) touchpad_shape(&dx, &dy);              /* SOMA_155_T480S */
#endif
    *out_dx = dx; *out_dy = dy;
    int current_left = (mouse_packet[0] & 0x01) ? 1 : 0;
    if (current_left && !mouse_left_prev) *out_left_click = 1;
    mouse_left_prev = current_left;
    mouse_left_down = current_left;
    int current_right = (mouse_packet[0] & 0x02) ? 1 : 0;
    if (current_right && !mouse_right_prev) mouse_right_clicks++;
    mouse_right_prev = current_right;
    mouse_right_down = current_right;
    return 1;
}

/* las muescas, tambien las que hayan hecho los dedos: para quien va de una en una */
int mouse_wheel_take(void) { int w = mouse_wheel_acc + rueda_fina_acc / 65536; mouse_wheel_acc = 0; rueda_fina_acc %= 65536; rueda_dedos = 0; return w; }
void mouse_rueda_prueba(int32_t fina, int dedos) { __atomic_add_fetch(&rueda_fina_acc, fina, __ATOMIC_RELAXED); if (dedos) rueda_dedos = dedos; }
/* SOMA_1304_RUEDA: por separado, para el motor del desplazamiento (src/ui/gui_rueda.c) */
int mouse_rueda_toma(int *muescas, int32_t *fina, int *dedos)
{
    *muescas = mouse_wheel_acc; *fina = __atomic_exchange_n(&rueda_fina_acc, 0, __ATOMIC_RELAXED); *dedos = rueda_dedos; mouse_wheel_acc = 0; rueda_dedos = 0; return *muescas || *fina || *dedos;
}
int mouse_ps2_paquete(void) { return mouse_intelli ? 4 : 3; }   /* SOMA_837: bytes de un paquete del raton PS/2 relativo */
int mouse_right_take_click(void) { if (mouse_right_clicks > 0) { mouse_right_clicks--; return 1; } return 0; }

#if defined(__x86_64__) || defined(__aarch64__)
#ifdef __x86_64__
#define MOUSE_IRQ_SAVE(fl)    __asm__ volatile ("pushfq; cli; popq %0" : "=r"(fl) :: "memory")
#define MOUSE_IRQ_RESTORE(fl) __asm__ volatile ("pushq %0; popfq" :: "r"(fl) : "memory", "cc")
#else                                                                           /* PARCHE 063: el raton USB tambien mueve el cursor en la Pi 5 */
#define MOUSE_IRQ_SAVE(fl)    __asm__ volatile ("mrs %0, daif\n msr daifset, #2" : "=r"(fl) :: "memory")
#define MOUSE_IRQ_RESTORE(fl) __asm__ volatile ("msr daif, %0" :: "r"(fl) : "memory")
#endif
/* PARCHE 047: raton USB (xHCI). Los movimientos se acumulan aqui y mouse_poll los entrega como un paquete mas. dx/dy en convencion PS/2
 * (dy positivo = hacia arriba); wheel positivo = hacia arriba; buttons: bit 0 izquierdo, bit 1 derecho. */
static volatile int32_t inj_dx, inj_dy, inj_wheel; static volatile uint8_t inj_btn, inj_dirty;
static volatile uint8_t inj_cual;                      /* SOMA_1611_BANCO_PORTATIL: lo inyectado va tal cual, sin la velocidad del puntero */

void gui_despierta(void);                                        /* SOMA_560_ESCRITORIO_ESPERA (gui.c) */
void gui_raton_rescate(void);                                    /* SOMA_816_RATON_PRIMERO (gui.c) */
void mouse_inject(int32_t dx, int32_t dy, uint8_t buttons, int wheel)
{
    gui_despierta();
    unsigned long fl;
    MOUSE_IRQ_SAVE(fl);
    inj_dx += dx; inj_dy += dy; inj_wheel += wheel; inj_btn = buttons; inj_dirty = 1; inj_cual = 0;
    MOUSE_IRQ_RESTORE(fl);
    if (dx || dy) gui_raton_rescate();                           /* SOMA_816_RATON_PRIMERO: si el escritorio no da la vuelta, el puntero se mueve igual */
}
/* SOMA_1611_BANCO_PORTATIL: el mismo camino, pero el movimiento son puntos de pantalla: no se multiplica por la velocidad de Ajustes. Lo
 * usa el banco: en el T480s, con la velocidad cambiada, el puntero no llegaba a la ventana y las escenas de arrastre no arrastraban nada */
void mouse_inject_puntos(int32_t dx, int32_t dy, uint8_t buttons, int wheel)
{
    gui_despierta();
    unsigned long fl;
    MOUSE_IRQ_SAVE(fl);
    inj_dx += dx; inj_dy += dy; inj_wheel += wheel; inj_btn = buttons; inj_dirty = 1; inj_cual = 1;
    MOUSE_IRQ_RESTORE(fl);
    if (dx || dy) gui_raton_rescate();
}

/* ==== SOMA_617_TACTIL: pantalla tactil (y punteros absolutos). xHCI deja aqui los fotogramas de contactos (desde su
 * interrupcion); el hilo del escritorio, al leer el raton, los pasa por los gestos (src/core/tactil.c) y convierte la posicion
 * absoluta en el movimiento relativo que espera, sabiendo donde esta el cursor (mouse_draw_cursor). ==== */
#define TAC_MARCOS 16
static struct tactil_marco tac_q[TAC_MARCOS]; static volatile uint32_t tac_qi, tac_qf;
static uint64_t tac_qt[TAC_MARCOS];                    /* SOMA_910_TACTIL_DESLIZA: cuando llego cada fotograma (la velocidad del dedo) */
static tactil_zona_fn tac_zona;                        /* SOMA_910_TACTIL_DESLIZA: el escritorio dice donde un dedo desplaza */
static int32_t tac_desx, tac_desy;                     /* SOMA_910_TACTIL_DESLIZA: pixeles por desplazar (los recoge el escritorio) */
static struct tactil_gesto tac_g; static int tac_g_ok;
static int tac_abs;                                    /* lo ultimo entregado era absoluto: sin la velocidad del puntero */
void mouse_tactil_zona_pon(tactil_zona_fn f) { tac_zona = f; tac_g.zona = f; }
int mouse_desliza_take(int32_t *dx, int32_t *dy) { *dx = tac_desx; *dy = tac_desy; tac_desx = tac_desy = 0; return *dx || *dy; }
/* SOMA_1334_PINZA: los avisos de la pinza de dos dedos, en orden (1 empieza, 2 sigue, 3 acaba); de los «sigue» seguidos solo cuenta el ultimo */
#define TAC_PINES 8
static struct { uint8_t fase; int32_t x, y, zoom; } tac_pin[TAC_PINES]; static uint32_t tac_pin_i, tac_pin_f;
static void tac_pin_mete(const struct tactil_ev *e)
{
    uint32_t u = (tac_pin_f + TAC_PINES - 1) % TAC_PINES, n = (tac_pin_f + 1) % TAC_PINES;
    if (tac_pin_i != tac_pin_f && tac_pin[u].fase == 2 && e->pin >= 2) { }                /* el ultimo «sigue» se cambia por este */
    else if (n == tac_pin_i) { if (e->pin != 3) return; }                                 /* llena: el final no se pierde, pisa al ultimo */
    else { u = tac_pin_f; tac_pin_f = n; }
    tac_pin[u].fase = e->pin; tac_pin[u].x = e->x; tac_pin[u].y = e->y; tac_pin[u].zoom = e->zoom;
}
int mouse_pinza_take(int *fase, int32_t *x, int32_t *y, int32_t *zoom)
{
    if (tac_pin_i == tac_pin_f) return 0;
    *fase = tac_pin[tac_pin_i].fase; *x = tac_pin[tac_pin_i].x; *y = tac_pin[tac_pin_i].y; *zoom = tac_pin[tac_pin_i].zoom; tac_pin_i = (tac_pin_i + 1) % TAC_PINES;
    return 1;
}
uint32_t mouse_tactil_pinzas(void) { return tac_g.pinzas; }
int mouse_pinza_viva(void) { return (tac_g_ok && tactil_gesto_pinza(&tac_g)) || tac_pin_i != tac_pin_f || tac_g.ini != tac_g.fin || tac_qi != tac_qf; }      /* hay una pinza a medias, o avisos suyos sin recoger */
/* y un dedo que va de (x0, y0) a (x1, y1) y se para antes de levantarse, para que no siga solo («tactil dedo») */
void mouse_tactil_prueba_dedo(int x0, int y0, int x1, int y1, int pasos)
{
    extern void thread_sleep(uint32_t ms);
    uint32_t W = fb_get_width(), H = fb_get_height(); if (W < 2 || H < 2) return;
    if (pasos < 2) pasos = 2;
    for (int k = 0; k <= pasos + 21; k++) {
        struct tactil_marco f; for (uint32_t z = 0; z < sizeof f; z++) ((uint8_t *)&f)[z] = 0;
        if (k <= pasos + 20) {
            int j = k > pasos ? pasos : k, px = x0 + (x1 - x0) * j / pasos, py = y0 + (y1 - y0) * j / pasos;
            px = px < 0 ? 0 : px > (int)W - 1 ? (int)W - 1 : px; py = py < 0 ? 0 : py > (int)H - 1 ? (int)H - 1 : py;
            f.n = 1; f.c[0].id = 50; f.c[0].toca = 1; f.c[0].x = (uint16_t)((uint32_t)px * 65535u / (W - 1)); f.c[0].y = (uint16_t)((uint32_t)py * 65535u / (H - 1));
        }
        mouse_tactil_marco(&f); thread_sleep(16);
    }
}
/* para probarla sin pantalla tactil («tactil pinza»): dos dedos alrededor de (x, y) que pasan de estar a sep0 px a estar a sep1, en `pasos` fotogramas */
void mouse_tactil_prueba_pinza(int x, int y, int sep0, int sep1, int pasos, int al_final_dx, int al_final_dy)
{
    extern void thread_sleep(uint32_t ms);
    uint32_t W = fb_get_width(), H = fb_get_height(); if (W < 2 || H < 2) return;
    if (pasos < 2) pasos = 2;
    for (int k = 0; k <= pasos + 1; k++) {
        struct tactil_marco f; for (uint32_t z = 0; z < sizeof f; z++) ((uint8_t *)&f)[z] = 0;
        if (k <= pasos) {
            int s = sep0 + (sep1 - sep0) * k / pasos, cx = x + al_final_dx * k / pasos, cy = y + al_final_dy * k / pasos;
            f.n = 2;
            for (int d = 0; d < 2; d++) { int px = cx + (d ? s - s / 2 : -(s / 2)); if (px < 0) px = 0; if (px > (int)W - 1) px = (int)W - 1; int py = cy < 0 ? 0 : cy > (int)H - 1 ? (int)H - 1 : cy;
                f.c[d].id = (uint16_t)(40 + d); f.c[d].toca = 1; f.c[d].x = (uint16_t)((uint32_t)px * 65535u / (W - 1)); f.c[d].y = (uint16_t)((uint32_t)py * 65535u / (H - 1)); }
        }
        mouse_tactil_marco(&f); thread_sleep(16);
    }
}
uint32_t mouse_tactil_deslizes(void) { return tac_g.deslizes; }
int mouse_tactil_on = 1;
uint32_t mouse_tactil_marcos;
void mouse_tactil_marco(const struct tactil_marco *f)
{
    if (!mouse_tactil_on) return;
    unsigned long fl;
    MOUSE_IRQ_SAVE(fl);
    uint32_t n = (tac_qf + 1) % TAC_MARCOS;
    if (n != tac_qi) { tac_q[tac_qf] = *f; tac_qt[tac_qf] = timer_get_uptime_ms(); tac_qf = n; }   /* SOMA_910 */
    mouse_tactil_marcos++;
    MOUSE_IRQ_RESTORE(fl);
    gui_despierta();
}
void mouse_tactil_estad(uint32_t *marcos, uint32_t *toques, uint32_t *arrastres, uint32_t *derechos, uint32_t *ruedas)
{
    *marcos = mouse_tactil_marcos; *toques = tac_g.toques; *arrastres = tac_g.arrastres; *derechos = tac_g.derechos; *ruedas = tac_g.ruedas;
}
static int tac_poll(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    if (!tac_g_ok && tac_qi == tac_qf) return 0;
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (!tac_g_ok || tac_g.ancho != W || tac_g.alto != H) { uint32_t t[4] = { tac_g.toques, tac_g.arrastres, tac_g.derechos, tac_g.ruedas };
        uint32_t d910 = tac_g.deslizes, p1334 = tac_g.pinzas;
        tactil_gesto_init(&tac_g, W, H); tac_g.toques = t[0]; tac_g.arrastres = t[1]; tac_g.derechos = t[2]; tac_g.ruedas = t[3]; tac_g_ok = 1;
        tac_g.deslizes = d910; tac_g.pinzas = p1334; tac_g.zona = tac_zona; }                /* SOMA_910_TACTIL_DESLIZA */
    uint64_t now = timer_get_uptime_ms();
    for (;;) {
        struct tactil_marco f; int hay = 0; unsigned long fl;
        MOUSE_IRQ_SAVE(fl);
        uint64_t tf = now;
        if (tac_qi != tac_qf) { f = tac_q[tac_qi]; tf = tac_qt[tac_qi]; tac_qi = (tac_qi + 1) % TAC_MARCOS; hay = 1; }
        MOUSE_IRQ_RESTORE(fl);
        if (!hay) break;
        tactil_gesto_marco(&tac_g, &f, tf > now ? now : tf);               /* SOMA_910: con su hora de llegada */
    }
    tactil_gesto_reloj(&tac_g, now);
    struct tactil_ev e;
    if (!tactil_gesto_saca(&tac_g, &e)) return 0;
    if (e.pin) { tac_pin_mete(&e); *out_dx = 0; *out_dy = 0; tac_abs = 1; return 1; }      /* SOMA_1334_PINZA: el puntero se queda donde esta */
    *out_dx = e.x - tac_px; *out_dy = tac_py - e.y;     /* el escritorio hace x += dx, y -= dy */
    int left = e.botones & 1, right = (e.botones >> 1) & 1;
    if (left && !mouse_left_prev) *out_left_click = 1;
    mouse_left_prev = left; mouse_left_down = left;
    if (right && !mouse_right_prev) mouse_right_clicks++;
    mouse_right_prev = right; mouse_right_down = right;
    mouse_wheel_acc += e.rueda;
    tac_desx += e.desx; tac_desy += e.desy;                            /* SOMA_910_TACTIL_DESLIZA */
    tac_abs = 1;
    return 1;
}

static int mouse_take_injected(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    unsigned long fl;
    MOUSE_IRQ_SAVE(fl);
    int d = inj_dirty; int32_t dx = inj_dx, dy = inj_dy, wh = inj_wheel; uint8_t bt = inj_btn;
    const int cual = inj_cual; inj_dx = 0; inj_dy = 0; inj_wheel = 0; inj_dirty = 0; inj_cual = 0;
    MOUSE_IRQ_RESTORE(fl);
    if (!d) return 0;
    if (cual) tac_abs = 1;                                           /* SOMA_1611: tal cual */
    *out_dx = dx; *out_dy = dy;
    int left = bt & 1, right = (bt >> 1) & 1;
    if (left && !mouse_left_prev) *out_left_click = 1;
    mouse_left_prev = left; mouse_left_down = left;
    if (right && !mouse_right_prev) mouse_right_clicks++;
    mouse_right_prev = right; mouse_right_down = right;
    mouse_wheel_acc += wh;
    return 1;
}
#endif

static int mouse_poll_raw(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    *out_dx = 0; *out_dy = 0; *out_left_click = 0;
    tac_abs = 0;
    if (tac_poll(out_dx, out_dy, out_left_click)) return 1;             /* SOMA_617_TACTIL */
#if defined(__x86_64__) || defined(__aarch64__)
    if (mouse_take_injected(out_dx, out_dy, out_left_click)) return 1;
#endif
#ifdef __x86_64__
    /* SOMA_155_T480S: los bytes llegan por la cola de i8042 (IRQ 12 / reloj), sin pelearse con el teclado por el puerto 0x60.
     * Si un paquete se queda a medias mas de 50 ms se descarta y se busca el siguiente byte de cabecera (psmouse: resync). */
    if (i8042_touchpad_abs()) return syn_poll(out_dx, out_dy, out_left_click);   /* SOMA_167_T480S */
    uint8_t b; uint64_t bt;
    while (i8042_aux_get(&b, &bt)) {
        if (mouse_cycle != 0 && bt - mouse_t_last > 50u) mouse_cycle = 0;
        mouse_t_last = bt;
#else
    while (inb(0x64) & 0x01) {
        uint8_t status = inb(0x64);
        if (!(status & 0x20)) break;
        uint8_t b = inb(0x60);
#endif

        if (mouse_cycle == 0) {
            if ((b & 0x08) == 0) continue;
            mouse_packet[0] = b; mouse_cycle = 1;
        } else if (mouse_cycle == 1) {
            mouse_packet[1] = b; mouse_cycle = 2;
        } else if (mouse_cycle == 2) {
            mouse_packet[2] = b;
            if (mouse_intelli) { mouse_cycle = 3; continue; }
            mouse_cycle = 0;
            if (mouse_packet[0] & 0xC0) continue;
            return mouse_finish_packet(out_dx, out_dy, out_left_click);
        } else {
            mouse_packet[3] = b; mouse_cycle = 0;
            if (mouse_packet[0] & 0xC0) continue;
            int z = (int8_t)mouse_packet[3];                    /* ID 3: Z con signo (positivo = hacia el usuario) */
            if (z > 7) z = 7;
            if (z < -7) z = -7;
            mouse_wheel_acc += -z;                              /* acumulado: positivo = rueda hacia arriba */
            return mouse_finish_packet(out_dx, out_dy, out_left_click);
        }
    }
    return 0;
}

int mouse_left_held(void)
{
    return mouse_left_down;
}
int mouse_right_held(void) { return mouse_right_down; }        /* SOMA_1206_PC_VGA */

int point_in_rect(int32_t px, int32_t py, uint32_t rx, uint32_t ry, uint32_t rw, uint32_t rh)
{
    return (px >= (int32_t)rx && px < (int32_t)(rx + rw) &&
            py >= (int32_t)ry && py < (int32_t)(ry + rh));
}



/* SOMA_225_AJUSTES: velocidad del puntero (Ajustes > Pantalla). Multiplica el movimiento de cualquier raton o trackpad (PS/2, Synaptics,
 * USB) y guarda la fraccion que sobra para que los movimientos lentos no se pierdan. 100 = sin cambio. */
static int g_mouse_speed = 100;
static int32_t g_mouse_rx, g_mouse_ry;
int mouse_get_speed(void) { return g_mouse_speed; }                  /* SOMA_1611 */
int mouse_set_speed(int pct) { if (pct < 25) pct = 25; if (pct > 300) pct = 300; g_mouse_speed = pct; g_mouse_rx = g_mouse_ry = 0; return pct; }
/* SOMA_405_ENTRADA_ATENTA: hay entrada del raton esperando (la cola de la IRQ 12 en x86_64 o lo inyectado por el USB) */
/* SOMA_561_HILOS_AVISADOS: 1 si el trackpad tiene un toque pendiente de convertirse en clic (syn_tick lo entrega al pasar su plazo,
 * en la siguiente lectura): mientras, el escritorio lee cada 1 ms, como antes, para que el clic llegue igual de pronto */
int mouse_lectura_frecuente(void)
{
#if defined(__x86_64__)
    if (i8042_touchpad_abs() && g_syn.tap_pending) return 1;
#endif
    if (tac_g_ok && tactil_gesto_activo(&tac_g)) return 1;               /* SOMA_617_TACTIL: mantener pulsado (clic derecho) */
    return 0;
}
int mouse_pendiente(void)
{
    if (inj_dirty) return 1;
    if (tac_qi != tac_qf || (tac_g_ok && tac_g.ini != tac_g.fin)) return 1;   /* SOMA_617_TACTIL */
#if defined(__x86_64__)
    if (i8042_aux_pending()) return 1;
#endif
    return 0;
}

/* SOMA_837_TRACKPAD_RESCATE: el movimiento de los paquetes PS/2 que esperan en la cola (el trackpad del ThinkPad, un raton PS/2),
 * sin sacarlos ni tocar nada: se repite lo que hara el escritorio al leerlos (el marco de los paquetes, la aceleracion del
 * trackpad en modo relativo o los gestos de Synaptics en modo absoluto) sobre COPIAS de su estado. Asi, cuando el escritorio
 * vuelve y los lee de verdad, llega al mismo sitio y el puntero no salta. */
static void ps2_pendiente(int32_t *ox, int32_t *oy)
{
    *ox = 0; *oy = 0;
#ifdef __x86_64__
    uint8_t b; uint32_t t, tl = (uint32_t)mouse_t_last;
    if (i8042_touchpad_abs()) {
        struct syn_state s = g_syn; struct syn_out o; uint8_t pk[6]; int n = syn_n;
        for (int i = 0; i < 6; i++) pk[i] = syn_pkt[i];
        for (uint32_t i = 0; i < 1024 && i8042_aux_peek(i, &b, &t); i++) {
            if (n && t - tl > 50u) n = 0;
            tl = t;
            if (n == 0 && (b & 0xC8) != 0x80) continue;
            if (n == 3 && (b & 0xC8) != 0xC0) { n = 0; continue; }
            pk[n++] = b;
            if (n < 6) continue;
            n = 0; syn_process(&s, pk, t, &o); *ox += o.dx; *oy += o.dy;
        }
        return;
    }
    uint8_t pk[4]; int cyc = mouse_cycle; int32_t rx = acc_rx, ry = acc_ry; int midp = mid_prev;
    for (int i = 0; i < 4; i++) pk[i] = mouse_packet[i];
    for (uint32_t i = 0; i < 1024 && i8042_aux_peek(i, &b, &t); i++) {
        if (cyc != 0 && t - tl > 50u) cyc = 0;
        tl = t;
        if (cyc == 0) { if (!(b & 0x08)) continue; pk[0] = b; cyc = 1; continue; }
        if (cyc == 1) { pk[1] = b; cyc = 2; continue; }
        if (cyc == 2) { pk[2] = b; if (mouse_intelli) { cyc = 3; continue; } }
        cyc = 0;
        if (pk[0] & 0xC0) continue;
        int32_t dx = pk[1], dy = pk[2];
        if (pk[0] & 0x10) dx |= (int32_t)0xFFFFFF00;
        if (pk[0] & 0x20) dy |= (int32_t)0xFFFFFF00;
        if (i8042_touchpad()) {                                    /* como touchpad_shape, con copias */
            if (pk[0] & 0x04) { midp = 1; continue; }              /* boton central: desplazamiento, no mueve */
            midp = 0;
            int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, v = ax > ay ? ax : ay;
            if (v > 20) v = 20;
            int32_t f = 256 + v * 24;
            if (fb_get_width() >= 2400u) f = f * 3 / 2;
            rx += dx * f; ry += dy * f; dx = rx / 256; dy = ry / 256; rx -= dx * 256; ry -= dy * 256;
        }
        *ox += dx; *oy += dy;
    }
    (void)midp;
#endif
}
/* SOMA_816_RATON_PRIMERO: donde estara el puntero cuando el escritorio lea lo que espera (lo inyectado por el USB o el Bluetooth,
 * con la velocidad de Ajustes): lo que dibujo el escritorio mas lo pendiente. Sin clic ni rueda: eso lo atiende el escritorio.
 * SOMA_837_TRACKPAD_RESCATE: y lo que espera en la cola PS/2 */
void mouse_sombra(int32_t *x, int32_t *y)
{
    int32_t pdx, pdy; ps2_pendiente(&pdx, &pdy);
    int32_t dx = inj_dx + pdx, dy = inj_dy + pdy;
    if (g_mouse_speed != 100 && !inj_cual) { dx = dx * g_mouse_speed / 100; dy = dy * g_mouse_speed / 100; }
    *x = tac_px + dx; *y = tac_py - dy;
}
int mouse_poll(int32_t *out_dx, int32_t *out_dy, int *out_left_click)
{
    int r = mouse_poll_raw(out_dx, out_dy, out_left_click);
    if (r) med_entrada();                            /* SOMA_396_RENDIMIENTO: raton -> pantalla */
    if (r && g_mouse_speed != 100 && !tac_abs) {                          /* SOMA_617_TACTIL: lo absoluto, tal cual */
        int32_t ax = *out_dx * g_mouse_speed + g_mouse_rx, ay = *out_dy * g_mouse_speed + g_mouse_ry;
        *out_dx = ax / 100; *out_dy = ay / 100;
        g_mouse_rx = ax - *out_dx * 100; g_mouse_ry = ay - *out_dy * 100;
    }
    if (r) { tac_px += *out_dx; tac_py -= *out_dy; }                     /* SOMA_617_TACTIL: donde queda el cursor */
    return r;
}
