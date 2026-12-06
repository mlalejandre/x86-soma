/* SOMA_526_CANVAS: fb_target_begin/fb_target_end para las pruebas de la maquetacion (el texto del canvas 2D se dibuja en un bufer
 * propio). Aparte de fbhost.c porque otras pruebas que usan fbhost.c ya tienen los suyos. Un nivel, como fb.c. */
#include <stdint.h>
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
static uint32_t *ft_fb; static int ft_w, ft_h, ft_on; static int32_t ft_c[4];
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h)
{
    if (ft_on || !buf || !w || !h) return;
    ft_fb = g_fb; ft_w = g_fbw; ft_h = g_fbh; fb_get_clip(&ft_c[0], &ft_c[1], &ft_c[2], &ft_c[3]);
    g_fb = buf; g_fbw = (int)w; g_fbh = (int)h; fb_set_clip(0, 0, (int32_t)w, (int32_t)h); ft_on = 1;
}
int fb_target_on(void) { return ft_on; }
void fb_target_end(void)
{
    if (!ft_on) return;
    g_fb = ft_fb; g_fbw = ft_w; g_fbh = ft_h; fb_set_clip(ft_c[0], ft_c[1], ft_c[2] - ft_c[0], ft_c[3] - ft_c[1]); ft_on = 0;
}
