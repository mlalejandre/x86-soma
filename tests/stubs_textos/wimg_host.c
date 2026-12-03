/* SOMA_445_IMAGENES: en las pruebas de la ventana del procesador de textos, el decodificador de imagenes (en SOMA, aislado en
 * ring 3) se sustituye por uno que da la imagen del tamano pedido, toda de un color: rojo (0xE11D48) si la cabecera es de un
 * PNG, JPEG o GIF que se entiende; si no, falla como fallaria el de verdad. */
#include <stdint.h>
#include <stdlib.h>
#include "web_img.h"
#include "doc_core.h"
int wi_oom;
int wi_decode_fit(const uint8_t *d, uint32_t n, struct wimg *o, int maxw, int maxh)
{
    int w, h; o->px = 0; o->w = o->h = 0; o->nw = o->nh = 0; o->frames = 0; o->delay = 0;
    if (!dc_img_medidas(d, n, &w, &h) || maxw < 1 || maxh < 1) return -1;
    o->px = (uint32_t *)malloc((size_t)maxw * (size_t)maxh * 4u); if (!o->px) return -2;
    for (long i = 0; i < (long)maxw * maxh; i++) o->px[i] = 0xFFE11D48u;
    o->w = maxw; o->h = maxh; o->nw = w; o->nh = h; o->frames = 1;
    return 0;
}
void wi_free(struct wimg *o) { if (o && o->px) free(o->px); if (o) { o->px = 0; o->w = o->h = 0; } }
