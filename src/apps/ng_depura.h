/* SOMA_1419_NEOGEO_DEPURADOR: mirar un juego de Neo Geo por dentro mientras corre: cuanto tarda cada linea del programa, y pararlo al pasar por
 * una. Va en el proceso de las consolas (emusvc, ring 3) y, sin el, en md_app.c. Al llegar a un punto de parada se guarda como estaba
 * todo en ese momento (una foto) y el cuadro acaba: la parada se ve al terminar ese cuadro. Todo aqui dentro: es corto y lo usan tres */
#ifndef SOMA_NG_DEPURA_H
#define SOMA_NG_DEPURA_H
#include <stdint.h>
#include "ng.h"
#define NGD_MAX 14000u                    /* trozos de programa que se miden */
#define NGD_PARA 64u                      /* donde pararse: siempre el principio de un trozo (una linea puede tener varios) */
struct ngd_foto { uint32_t pc, sr, d[8], a[8]; };
struct ng_dep {
    uint32_t nc, np; uint32_t cor[NGD_MAX + 1], cic[NGD_MAX + 2], vec[NGD_MAX + 2]; uint32_t cua0, para[NGD_PARA];   /* cor: donde empieza cada trozo, por orden. cic y vec: ciclos y veces; al final, la BIOS y lo demas */
    uint32_t ult; int64_t c0; int hay; struct ngd_foto f; uint8_t ram[0x10000];
};
static inline void ngd_traza(void *ctx, uint32_t pc)
{
    struct ng *n = (struct ng *)ctx; struct ng_dep *d = (struct ng_dep *)(void *)n->deco_ctx2; int64_t c = n->ciclos68; uint32_t i = d->ult; if (c > d->c0) d->cic[i] += (uint32_t)(c - d->c0);
    d->c0 = c; if (!(i < d->nc && pc >= d->cor[i] && pc < d->cor[i + 1])) { if (pc >= 0xC00000u && pc < 0xD00000u) i = d->nc; else if (!d->nc || pc < d->cor[0] || pc >= d->cor[d->nc]) i = d->nc + 1; else { uint32_t a = 0, b = d->nc; while (b - a > 1) { uint32_t m = (a + b) >> 1; if (d->cor[m] <= pc) a = m; else b = m; } i = a; } d->ult = i; }
    if (i >= d->nc || d->cor[i] != pc) return;
    d->vec[i]++; if (d->np && !d->hay) for (uint32_t k = 0; k < d->np; k++) if (d->para[k] == pc) { d->hay = 1; d->f.pc = pc; d->f.sr = n->cpu.sr; for (int q = 0; q < 8; q++) { d->f.d[q] = n->cpu.d[q]; d->f.a[q] = n->cpu.a[q]; } for (uint32_t q = 0; q < 0x10000u; q++) d->ram[q] = n->ram[q]; break; }
}
static inline void ngd_cero(struct ng *n, struct ng_dep *d) { for (uint32_t i = 0; i < NGD_MAX + 2; i++) d->cic[i] = d->vec[i] = 0; d->cua0 = (uint32_t)n->cuadros; d->c0 = n->ciclos68; }
/* v: donde empieza cada trozo, por orden y sin repetir, y al final donde acaba el ultimo. nc trozos; 0, se deja de medir (y con np tambien a 0, no cuesta nada) */
static inline void ngd_pon(struct ng *n, struct ng_dep *d, const uint32_t *v, uint32_t nc, const uint32_t *para, uint32_t np)
{
    if (nc > NGD_MAX) nc = NGD_MAX;
    if (np > NGD_PARA) np = NGD_PARA;
    for (uint32_t i = 0; i <= nc && nc; i++) { d->cor[i] = v[i]; if (i && d->cor[i] <= d->cor[i - 1]) { nc = i - 1; break; } }
    for (uint32_t i = 0; i < np; i++) d->para[i] = para[i];
    d->nc = nc; d->np = np; d->hay = 0; d->ult = nc + 1; ngd_cero(n, d); n->deco_ctx = n; n->deco_ctx2 = d; n->deco_traza = nc || np ? ngd_traza : 0;
}
#endif
