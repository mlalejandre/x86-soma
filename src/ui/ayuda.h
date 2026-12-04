/* ayuda.h: SOMA_294_AYUDA: la ayuda rapida de SOMA (la tarjeta con todas las teclas; la abre «Mas: la ayuda de SOMA» en la ayuda F1).
 * Solo la logica pura (que hace cada tecla o clic, donde va la tarjeta y sus textos), sin dibujar nada: la usan src/ui/gui_ayuda.c
 * y la prueba del anfitrion tests/test_ayuda_294.c.
 *
 * Nada de esto bloquea: la ayuda nunca se queda con el teclado ni con el raton; solo toma Esc (y el clic) con la tarjeta a la vista.
 * SOMA_490_HZ_SIN_CONSEJOS; SOMA_491_LIMPIEZA: fuera los consejos al iniciar, la bienvenida, el ajuste /etc/ayuda.conf y los textos
 * del escritorio clasico (la orbita, el agujero negro): las filas dicen lo que se hace con la barra y el panel de SOMA. */
#ifndef SOMA_AYUDA_H
#define SOMA_AYUDA_H
#include <stdint.h>

enum { AY_NADA = 0, AY_TARJETA = 3 };
enum { AYEV_F1 = 4, AYEV_ESC = 6, AYEV_CLIC_X, AYEV_CLIC_CUERPO };
#define AY_CONSUME 1             /* el evento era para la ayuda: nadie mas lo recibe */
#define AY_REPINTA 2             /* cambia lo que se ve: hay que repintar lo que hay debajo */
enum { AY_ZONA_NADA = 0, AY_ZONA_CUERPO, AY_ZONA_X };

struct ay_fila { const char *tecla, *texto; };
struct ayuda { int modo, voz_ok; };

static const struct ay_fila ay_filas[] = {
    { "Windows / toque de Alt", "Abre el panel de SOMA: abrir lo que necesites, buscar o preguntarle. Al cerrarlo, todo vuelve a su sitio." },
    { "Mant\303\251n Alt", "Habla con SOMA; al soltar, escribe lo que dijiste." },
    { "Escribe + Intro", "Pide lo que quieras: abrir apps, buscar, programar, dibujar..." },
    { "Esc", "Detiene lo que SOMA est\303\251 leyendo o haciendo." },
    { "Botones", "En el t\303\255tulo: \342\200\223 aparta la ventana (sigue en la barra), el cuadrado la maximiza y \303\227 la cierra." },
    { "Clic derecho", "En una ficha de la barra: traer, apartar o cerrar esa ventana." },
    { "ImprPant", "Captura la pantalla; con Ctrl, graba un v\303\255deo." },
    { "F1", "Muestra u oculta esta ayuda." },
};
#define AY_NFILAS ((int)(sizeof ay_filas / sizeof ay_filas[0]))
static const char ay_fila_voz_no[] = "Hablar con SOMA (necesita micr\303\263fono).";

static inline const char *ay_fila_texto(const struct ayuda *a, int i)
{
    if (i < 0 || i >= AY_NFILAS) return "";
    return (i == 1 && !a->voz_ok) ? ay_fila_voz_no : ay_filas[i].texto;
}

/* al arrancar el escritorio (una vez por encendido): cerrada */
static inline void ay_arranque(struct ayuda *a, int voz_ok)
{
    a->modo = AY_NADA; a->voz_ok = voz_ok ? 1 : 0;
}

/* lo que hace el usuario. Devuelve AY_CONSUME | AY_REPINTA. */
static inline int ay_evento(struct ayuda *a, int ev)
{
    switch (ev) {
    case AYEV_F1:
        a->modo = a->modo == AY_TARJETA ? AY_NADA : AY_TARJETA;
        return AY_CONSUME | AY_REPINTA;
    case AYEV_ESC: case AYEV_CLIC_X:
        if (a->modo != AY_TARJETA) return 0;
        a->modo = AY_NADA;
        return AY_CONSUME | AY_REPINTA;
    case AYEV_CLIC_CUERPO:
        return a->modo == AY_TARJETA ? AY_CONSUME : 0;
    default: return 0;
    }
}

/* ---- donde va la tarjeta (en pixeles de la pantalla logica): en el centro ---- */
struct ay_rect { int32_t x, y, w, h; };
static inline int ay_dentro(struct ay_rect r, int32_t px, int32_t py) { return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h; }
#define AY_FILA_H     30
#define AY_TAR_CAB    58
#define AY_TAR_PIE    50
static inline struct ay_rect ay_rect_tarjeta(uint32_t sw, uint32_t sh, uint32_t barra)
{
    struct ay_rect r;
    r.w = (int32_t)sw - 32; if (r.w > 780) r.w = 780; if (r.w < 0) r.w = 0;
    r.h = AY_TAR_CAB + AY_NFILAS * AY_FILA_H + AY_TAR_PIE;
    r.x = ((int32_t)sw - r.w) / 2;
    int32_t alto = (int32_t)sh - (int32_t)barra;
    r.y = (alto - r.h) / 2; if (r.y < 8) r.y = 8;
    return r;
}
static inline struct ay_rect ay_rect_x(struct ay_rect c) { struct ay_rect r = { c.x + c.w - 38, c.y + 10, 28, 28 }; return r; }
static inline struct ay_rect ay_rect_pie(struct ay_rect c) { struct ay_rect r = { c.x + 18, c.y + c.h - AY_TAR_PIE + 10, c.w - 36, 30 }; return r; }
/* que hay bajo el puntero */
static inline int ay_zona(const struct ayuda *a, uint32_t sw, uint32_t sh, uint32_t barra, int32_t mx, int32_t my)
{
    if (a->modo != AY_TARJETA) return AY_ZONA_NADA;
    struct ay_rect c = ay_rect_tarjeta(sw, sh, barra);
    if (!ay_dentro(c, mx, my)) return AY_ZONA_NADA;
    if (ay_dentro(ay_rect_x(c), mx, my)) return AY_ZONA_X;
    return AY_ZONA_CUERPO;
}
static inline int ay_zona_evento(int zona)
{
    return zona == AY_ZONA_X ? AYEV_CLIC_X : zona == AY_ZONA_CUERPO ? AYEV_CLIC_CUERPO : 0;
}

/* ---- sin la fuente con acentos (la de mapa de bits es ASCII): se escribe sin ellos ---- */
static inline int ay_ascii(const char *s, char *o, int max)
{
    int n = 0;
    if (max <= 0) return 0;
    for (int i = 0; s && s[i] && n + 1 < max;) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o[n++] = (char)c; i++; continue; }
        unsigned char d = (unsigned char)s[i + 1];
        char r = 0; int len = 1;
        if (c == 0xC3 && d) {
            len = 2;
            switch (d) {
            case 0xA1: case 0xA0: r = 'a'; break; case 0xA9: case 0xA8: r = 'e'; break; case 0xAD: r = 'i'; break;
            case 0xB3: r = 'o'; break; case 0xBA: case 0xBC: r = 'u'; break; case 0xB1: r = 'n'; break;
            case 0x81: r = 'A'; break; case 0x89: r = 'E'; break; case 0x8D: r = 'I'; break; case 0x93: r = 'O'; break;
            case 0x9A: case 0x9C: r = 'U'; break; case 0x91: r = 'N'; break;
            default: r = '?'; break;
            }
        } else if (c == 0xC2 && d) {
            len = 2;
            r = (d == 0xB7) ? '-' : 0;            /* el punto medio; los signos de apertura (de exclamacion e interrogacion) se quitan */
        } else {
            len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : 2;
            r = '-';
        }
        for (int k = 0; k < len && s[i]; k++) i++;
        if (r) o[n++] = r;
    }
    o[n] = 0;
    return n;
}
#endif
