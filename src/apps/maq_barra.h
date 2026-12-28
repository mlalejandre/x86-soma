/* SOMA_1252_BARRAS: la barra de desplazamiento de SOMA PC y SOMA MAC: las fichas, la lista de juegos y la galeria.
 * Se arrastra, y pulsando fuera del tirador avanza una pagina. Su zona llega al borde de la ventana, pero el tirador se pinta
 * apartado de el: los ultimos puntos del marco son los que cambian el tamano de la ventana (her_win_hit_target).
 * Lo desplazado (pos) lo guarda quien la usa: puntos en las fichas, filas en las listas. */
#ifndef SOMA_MAQ_BARRA_H
#define SOMA_MAQ_BARRA_H
#include <stdint.h>
#include "../drivers/fb.h"
#include "web_font.h"
#define MBA_W 22                                                         /* lo que ocupa, a la derecha: lo ultimo (6), sin pintar */
struct mba { int x, y, w, h, by, bh, tope, pag, mac, agarre; };          /* agarre: 0, suelta; si no, 1 + donde se ha agarrado el tirador */
static inline int mba_dentro(int v, int tope) { return v > tope ? tope > 0 ? tope : 0 : v < 0 ? 0 : v; }
static inline int mba_en(const struct mba *b, int mx, int my) { return b->tope > 0 && mx >= b->x && mx < b->x + b->w && my >= b->y && my < b->y + b->h; }
/* donde esta y cuanto se ve: visto de total */
static inline void mba_pon(struct mba *b, int mac, int x, int y, int w, int h, int pos, int visto, int total, int pag)
{
    b->mac = mac; b->x = x; b->y = y; b->w = w; b->h = h; b->tope = total > visto && h > 40 ? total - visto : 0; b->pag = pag > 0 ? pag : 1; if (!b->tope) { b->agarre = 0; b->bh = 0; return; }
    int bh = (int)((int64_t)h * visto / total); if (bh < 36) bh = 36; if (bh > h) bh = h;
    b->bh = bh; b->by = y + (int)((int64_t)(h - bh) * mba_dentro(pos, b->tope) / b->tope);
}
static inline void mba_pinta(const struct mba *b, int mx, int my)
{
    if (!b->tope) return;
    int e = b->agarre || mba_en(b, mx, my);
    if (b->mac) {                                                        /* como las de los Mac: la pista gris y el tirador blanco con su marco */
        int x = b->x, w = b->w - 6; fb_fill_rect_alpha(x, b->y, w, b->h, 0xFF000000u); fb_fill_rect_alpha(x + 1, b->y, w - 2, b->h, 0xFFC9C8C0u);
        fb_fill_rect_alpha(x, b->by, w, b->bh, 0xFF000000u); fb_fill_rect_alpha(x + 1, b->by + 1, w - 2, b->bh - 2, e ? 0xFFE4E9F6u : 0xFFFFFFFFu);
        for (int i = -1; i < 2; i++) fb_fill_rect_alpha(x + 5, b->by + b->bh / 2 + i * 4, w - 10, 1, 0xFF55534Cu);
    } else {
        int w = e ? 12 : 8, x = b->x + (b->w - 6 - w) / 2; if (e) fb_fill_rrect_aa(x, b->y + 3, w, b->h - 6, w / 2, 0x20FFFFFFu);
        fb_fill_rrect_aa(x, b->by + 3, w, b->bh - 6, w / 2, b->agarre ? 0xFF38BDF8u : e ? 0xFF7D92B8u : 0xFF4C6087u);
    }
}
/* 1 si el clic es suyo */
static inline int mba_clic(struct mba *b, int mx, int my, int *pos)
{
    if (!mba_en(b, mx, my)) return 0;
    if (my >= b->by && my < b->by + b->bh) b->agarre = 1 + my - b->by; else *pos = mba_dentro(*pos + (my < b->by ? -b->pag : b->pag), b->tope);
    return 1;
}
/* 1 si hay que volver a pintar */
static inline int mba_mueve(struct mba *b, int my, int apretado, int *pos)
{
    if (!b->agarre) return 0;
    if (!apretado) { b->agarre = 0; return 1; }
    int r = b->h - b->bh, v; if (r <= 0) return 0;
    v = mba_dentro((int)(((int64_t)(my - (b->agarre - 1) - b->y) * b->tope + r / 2) / r), b->tope); if (v == *pos) return 0;
    *pos = v; return 1;
}
/* flechas, RePag, AvPag, Inicio, Fin y la barra espaciadora: 1 si la tecla es suya */
static inline int mba_tecla(const struct mba *b, int c, int paso, int *pos)
{
    int d = c == 16 ? -paso : c == 14 ? paso : c == 28 ? -b->pag : c == 29 || c == ' ' ? b->pag : c == 1 ? -b->tope : c == 5 ? b->tope : 0;
    if (!d && c != 1 && c != 5) return 0;
    *pos = mba_dentro(*pos + d, b->tope); return 1;
}
/* un nombre que no cabe acaba en puntos suspensivos, y no a mitad de una letra */
static inline const char *mba_corta(char *o, uint32_t cap, const char *s, int px, int neg, int w)
{
    uint32_t n = 0; int p = wf_ui_px(px), f = neg ? WF_BOLD : 0; while (s[n] && n + 4 < cap) { o[n] = s[n]; n++; }
    o[n] = 0; if (!s[n] && wf_width(o, n, p, f) <= w) return o;
    while (n) { do n--; while (n && ((uint8_t)o[n] & 0xC0) == 0x80); while (n && o[n - 1] == ' ') n--; o[n] = '\342'; o[n + 1] = '\200'; o[n + 2] = '\246'; o[n + 3] = 0; if (wf_width(o, n + 3, p, f) <= w) break; o[n] = 0; }
    return o;
}
/* El aviso de abajo: en las lineas que haga falta (antes se cortaba) y se quita pulsandolo. bajo: por donde acaba */
struct mba_aviso { int x, y, w, h; };
static inline void mba_avisa(struct mba_aviso *v, int mac, int x, int w, int bajo, const char *s, int malo, int mx, int my)
{
    int px = wf_ui_px(12), flags = mac ? WF_BOLD : 0, max = w - 24 < 760 ? w - 24 : 760, tw = max - 62, n = 0, i = 0, ancho = 0; int a[4], l[4]; v->w = 0; if (tw < 60 || !s[0]) return;
    while (s[i] && n < 4) {                                              /* se parte por los espacios */
        while (s[i] == ' ') i++;
        int k = i, ult = -1; while (s[k]) { while (s[k] && s[k] != ' ') k++; if (wf_width(s + i, (uint32_t)(k - i), px, flags) > tw && ult >= 0) break; ult = k; while (s[k] == ' ') k++; }
        if (ult <= i) break;
        a[n] = i; l[n] = ult - i; int an = wf_width(s + i, (uint32_t)l[n], px, flags); if (an > ancho) ancho = an;
        n++; i = ult;
    }
    if (ancho > tw) ancho = tw;
    v->w = ancho + 62; v->h = n * 18 + 16; v->x = x + (w - v->w) / 2; v->y = bajo - v->h; int e = mx >= v->x && my >= v->y && mx < v->x + v->w && my < v->y + v->h;
    if (mac) { fb_fill_rect_alpha(v->x + 2, v->y + 2, v->w, v->h, 0xFF383836u); fb_fill_rect_alpha(v->x, v->y, v->w, v->h, 0xFF000000u); fb_fill_rect_alpha(v->x + 1, v->y + 1, v->w - 2, v->h - 2, 0xFFFFFFFFu); }
    else { fb_fill_rrect_aa(v->x, v->y, v->w, v->h, 9, malo ? 0xFF4A1620u : 0xFF123524u); fb_stroke_rrect_aa(v->x, v->y, v->w, v->h, 9, malo ? 0xFF8A3344u : 0xFF2A6B4Bu); }
    uint32_t c = mac ? malo ? 0x00A3261Bu : 0u : malo ? 0x00FCA5A5u : 0x0086EFACu;
    fb_set_clip(v->x + 16, v->y, ancho + 2, v->h); for (int k = 0; k < n; k++) wf_draw(v->x + 16, v->y + 8 + k * 18 + (18 + px * 72 / 100) / 2, s + a[k], (uint32_t)l[k], px, c, flags, 255);
    fb_reset_clip(); { int q = v->x + v->w - 22, r = v->y + v->h / 2; for (int k = -4; k <= 4; k++) { fb_fill_rect_alpha(q + k, r + k, 2, 1, (e ? 0xFF000000u : 0x90000000u) | c); fb_fill_rect_alpha(q + k, r - k, 2, 1, (e ? 0xFF000000u : 0x90000000u) | c); } }
}
static inline int mba_aviso_en(const struct mba_aviso *v, int mx, int my) { return v->w > 0 && mx >= v->x && my >= v->y && mx < v->x + v->w && my < v->y + v->h; }
/* SOMA_1281_INSTALAR: el disquete que sigue a ese: el mismo nombre con un numero mas, si esta en la carpeta («Disk 1.img» y «Disk 2.img», «DSK09» y «DSK10», «Disco 1 de 4»). Se
 * prueba con cada numero del nombre, empezando por el ultimo. 1 si lo hay, en o */
static inline int mba_siguiente(char *o, uint32_t cap, const char *r, int (*hay)(const char *))
{
    int n = 0, b = 0; for (; r[n]; n++) if (r[n] == '/') b = n + 1;
    int p = n; while (p > b && r[p - 1] != '.') p--;
    if (p > b) p--; else p = n;                                                        /* sin la extension */
    while (p > b) {
        while (p > b && (r[p - 1] < '0' || r[p - 1] > '9')) p--;
        int f = p; while (p > b && r[p - 1] >= '0' && r[p - 1] <= '9') p--;
        if (f == p || f - p > 3) continue;
        uint32_t v = 0; for (int i = p; i < f; i++) v = v * 10 + (uint32_t)(r[i] - '0');
        char d[5]; int k = 0; for (v++; v || k < f - p; v /= 10) d[k++] = (char)('0' + v % 10);      /* con los ceros que tuviera */
        if ((uint32_t)(n - (f - p) + k) >= cap) continue;
        int q = 0; for (int i = 0; i < p; i++) o[q++] = r[i];
        while (k) o[q++] = d[--k];
        for (int i = f; i < n; i++) o[q++] = r[i];
        o[q] = 0; if (hay(o)) return 1;
    }
    o[0] = 0; return 0;
}
#endif
