/* SOMA_1218_PC_ASPECTO: lo que falta en tests/layhost/fbhost.c para dibujar la ventana de SOMA PC en el anfitrion: lineas, contornos y degradados */
#include <math.h>
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g, uint32_t argb)   /* una capsula suavizada, en 1/16 de pixel */
{
    double r = g / 32.0, ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    int i0 = (int)floor(fmin(ax, bx) - r - 1), i1 = (int)ceil(fmax(ax, bx) + r + 1), j0 = (int)floor(fmin(ay, by) - r - 1), j1 = (int)ceil(fmax(ay, by) + r + 1);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        double px = i + 0.5 - ax, py = j + 0.5 - ay, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        double c = r + 0.5 - hypot(px - t * dx, py - t * dy); if (c <= 0) continue;
        fb_fill_rect_alpha(i, j, 1, 1, (uint32_t)((argb >> 24) * (c > 1 ? 1 : c)) << 24 | (argb & 0xFFFFFF));
    }
}
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        if (i > r && i < w - r - 1 && j > 0 && j < h - 1) continue;
        double qx = fabs(i + 0.5 - w / 2.0) - (w / 2.0 - r), qy = fabs(j + 0.5 - h / 2.0) - (h / 2.0 - r), d = hypot(fmax(qx, 0), fmax(qy, 0)) + fmin(fmax(qx, qy), 0) - r, c = 1 - fabs(d + 0.5); if (c <= 0) continue;
        fb_fill_rect_alpha(x + i, y + j, 1, 1, (uint32_t)((argb >> 24) * c) << 24 | (argb & 0xFFFFFF));
    }
}
void fb_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t a, uint32_t b)
{
    for (int j = 0; j < h; j++) { uint32_t c = 0; for (int s = 0; s < 24; s += 8) c |= (uint32_t)((int)(a >> s & 255) + ((int)(b >> s & 255) - (int)(a >> s & 255)) * j / (h > 1 ? h - 1 : 1)) << s; fb_fill_rect((uint32_t)x, (uint32_t)(y + j), (uint32_t)w, 1, c); }
}
