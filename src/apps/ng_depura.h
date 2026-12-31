/* SOMA_1419_NEOGEO_DEPURADOR: mirar un juego de Neo Geo por dentro mientras corre: cuanto tarda cada linea del programa, y pararlo al pasar por
 * una. Va en el proceso de las consolas (emusvc, ring 3) y, sin el, en md_app.c. Al llegar a un punto de parada se guarda como estaba
 * todo en ese momento (una foto) y el cuadro acaba: la parada se ve al terminar ese cuadro. Todo aqui dentro: es corto y lo usan tres */
#ifndef SOMA_NG_DEPURA_H
#define SOMA_NG_DEPURA_H
#include <stdint.h>
#include "ng.h"
#define NGD_MAX 14000u                    /* trozos de programa que se miden */
#define NGD_PARA 64u                      /* donde pararse: siempre el principio de un trozo (una linea puede tener varios) */
/* SOMA_1426_NEOGEO_PASOS: ademas, ir paso a paso y pararse cuando cambia una variable. El juego no se para de verdad a mitad de un cuadro: al
 * empezar cada cuadro se guarda como estaba todo (est0), y un paso es repetir ese mismo cuadro desde el principio, que sale igual, y hacer la
 * foto un poco mas adelante. Asi lo que se ve es exacto y volver atras sigue valiendo */
enum { NGD_SIGUE, NGD_INSTR, NGD_LINEA, NGD_SOBRE, NGD_SALE, NGD_SOBRE1, NGD_SALE1 };            /* SOBRE1 y SALE1 (SOMA_1434_NEOGEO_DESMONTADO): lo mismo, pero vale cualquier instruccion y no solo el principio de un trozo; hasta la proxima parada; una instruccion; hasta el siguiente trozo; sin entrar en lo que llame; hasta salir */
enum { NGD_POR_PUNTO = 1, NGD_POR_PASO, NGD_POR_CAMBIO };
struct ngd_foto { uint32_t pc, sr, d[8], a[8]; uint32_t por, antes, cuenta, v_antes, v_ahora; uint8_t cod[12]; };   /* por: NGD_POR_*; antes: la instruccion anterior (la que cambio la variable); cod: lo que hay en pc */
struct ng_dep {
    uint32_t nc, np; uint32_t cor[NGD_MAX + 1], cic[NGD_MAX + 2], vec[NGD_MAX + 2]; uint32_t cua0, para[NGD_PARA];   /* cor: donde empieza cada trozo, por orden. cic y vec: ciclos y veces; al final, la BIOS y lo demas */
    uint32_t ult; int64_t c0; int hay; struct ngd_foto f; uint8_t ram[0x10000];
    uint32_t cuenta, desde, modo, sp0, ipl0, pc_ant, f_ok, repite;        /* cuenta: instrucciones de este cuadro; hasta pasar de desde no se mira nada */
    uint32_t v_dir, v_n, v_val, v_ant, v_val0;                           /* la variable vigilada: donde, cuantos bytes (0: ninguna) y lo que valia */
    uint8_t *est0; uint32_t est0_cap, est0_n; uint16_t man0[2];           /* como estaba todo al empezar el cuadro (lo reserva quien lo usa; sin el no hay pasos) */
};
static inline uint32_t ngd_ve(const struct ng *n, uint32_t dir, uint32_t k) { uint32_t v = 0; while (k--) v = v << 8 | n->ram[dir++ & 0xFFFFu]; return v; }
static inline void ngd_para_ya(struct ng *n, struct ng_dep *d, uint32_t pc, uint32_t por)
{
    d->hay = 1; d->f_ok = 1; d->modo = 0; d->f.pc = pc; d->f.sr = n->cpu.sr; for (int q = 0; q < 8; q++) { d->f.d[q] = n->cpu.d[q]; d->f.a[q] = n->cpu.a[q]; }
    d->f.por = por; d->f.antes = d->pc_ant; d->f.cuenta = d->cuenta; d->f.v_antes = d->v_ant; d->f.v_ahora = d->v_val;
    for (uint32_t q = 0; q < sizeof d->f.cod; q++) { uint32_t a = pc + q; d->f.cod[q] = n->p && a < n->p_tam ? n->p[n->p_swap ? a ^ 1u : a] : 0; }
    for (uint32_t q = 0; q < 0x10000u; q++) d->ram[q] = n->ram[q];
}
static inline void ngd_traza(void *ctx, uint32_t pc)
{
    struct ng *n = (struct ng *)ctx; struct ng_dep *d = (struct ng_dep *)(void *)n->deco_ctx2; int64_t c = n->ciclos68; uint32_t i = d->ult; if (c > d->c0) d->cic[i] += (uint32_t)(c - d->c0);
    d->c0 = c; if (!(i < d->nc && pc >= d->cor[i] && pc < d->cor[i + 1])) { if (pc >= 0xC00000u && pc < 0xD00000u) i = d->nc; else if (!d->nc || pc < d->cor[0] || pc >= d->cor[d->nc]) i = d->nc + 1; else { uint32_t a = 0, b = d->nc; while (b - a > 1) { uint32_t m = (a + b) >> 1; if (d->cor[m] <= pc) a = m; else b = m; } i = a; } d->ult = i; }
    d->cuenta++; int mira = !d->hay && d->cuenta > d->desde;
    if (d->v_n) { uint32_t v = ngd_ve(n, d->v_dir, d->v_n); if (v != d->v_val) { d->v_ant = d->v_val; d->v_val = v; if (mira) { ngd_para_ya(n, d, pc, NGD_POR_CAMBIO); mira = 0; } } }
    if (mira && d->modo == NGD_INSTR && (n->cpu.sr >> 8 & 7u) <= d->ipl0) { ngd_para_ya(n, d, pc, NGD_POR_PASO); mira = 0; }
    if (mira && d->modo >= NGD_SOBRE1 && (n->cpu.sr >> 8 & 7u) <= d->ipl0 && (d->modo == NGD_SOBRE1 ? n->cpu.a[7] >= d->sp0 : n->cpu.a[7] > d->sp0)) { ngd_para_ya(n, d, pc, NGD_POR_PASO); mira = 0; }
    d->pc_ant = pc;
    if (i >= d->nc || d->cor[i] != pc) return;
    d->vec[i]++; if (!mira) return;
    for (uint32_t k = 0; k < d->np; k++) if (d->para[k] == pc) { ngd_para_ya(n, d, pc, NGD_POR_PUNTO); return; }
    if (d->modo >= NGD_LINEA && (n->cpu.sr >> 8 & 7u) <= d->ipl0) {       /* dentro de una interrupcion que ha llegado por medio, no */
        uint32_t sp = n->cpu.a[7]; if (d->modo == NGD_LINEA || (d->modo == NGD_SOBRE && sp >= d->sp0) || (d->modo == NGD_SALE && sp > d->sp0)) ngd_para_ya(n, d, pc, NGD_POR_PASO);
    }
}
/* al empezar cada cuadro: se guarda como esta todo, por si hay que repetirlo */
static inline void ngd_cuadro(void *ctx)
{
    struct ng *n = (struct ng *)ctx; struct ng_dep *d = (struct ng_dep *)(void *)n->deco_ctx2; d->cuenta = 0;
    if (d->repite) { d->repite = 0; d->v_val = d->v_val0; return; }
    d->desde = 0; d->f_ok = 0; d->est0_n = 0;
    if (d->est0 && (d->np || d->v_n || d->modo)) { d->est0_n = ng_estado_guarda(n, d->est0, d->est0_cap); d->man0[0] = n->mandos[0]; d->man0[1] = n->mandos[1]; d->v_val0 = d->v_val; }
}
static inline void ngd_engancha(struct ng *n, struct ng_dep *d) { int si = d->nc || d->np || d->v_n || d->modo; n->deco_ctx = n; n->deco_ctx2 = d; n->deco_traza = si ? ngd_traza : 0; n->deco_cuadro = si ? ngd_cuadro : 0; }
/* pararse cuando cambien esos bytes de la RAM (dir desde $100000; bytes 1, 2 o 4; 0: nada) */
static inline void ngd_vigila(struct ng *n, struct ng_dep *d, uint32_t dir, uint32_t bytes) { d->v_dir = dir & 0xFFFFu; d->v_n = bytes == 1 || bytes == 2 || bytes == 4 ? bytes : 0; d->v_val = d->v_val0 = d->v_ant = d->v_n ? ngd_ve(n, d->v_dir, d->v_n) : 0; ngd_engancha(n, d); }
/* un paso desde la ultima foto: el mismo cuadro otra vez, hasta un poco mas alla. 1: parado (hay foto nueva); 0: el cuadro se ha acabado sin pararse, y el
 * modo sigue puesto para el siguiente; -1: no habia foto de este cuadro, y el modo queda puesto para el que venga */
static inline int ngd_repite(struct ng *n, struct ng_dep *d, uint32_t modo)
{
    static int16_t tira[2048];
    if (!d->f_ok || !d->est0_n || n->deco_traza != ngd_traza) { d->modo = modo; d->sp0 = 0; d->ipl0 = 7; d->desde = 0; d->hay = 0; ngd_engancha(n, d); return -1; }
    uint32_t sp = d->f.a[7], ipl = d->f.sr >> 8 & 7u, desde = d->f.cuenta;
    if (ng_estado_carga(n, d->est0, d->est0_n)) { d->f_ok = 0; return -1; }
    n->mandos[0] = d->man0[0]; n->mandos[1] = d->man0[1];
    d->repite = 1; d->hay = 0; d->modo = modo; d->desde = desde; d->sp0 = sp; d->ipl0 = ipl; d->ult = d->nc + 1; d->c0 = n->ciclos68; ngd_engancha(n, d);
    ng_cuadro(n); while (ng_son_saca(&n->son, tira, 1024) > 0) { }      /* lo que suena ya se oyo la primera vez */
    if (!d->hay) d->f_ok = 0;
    return d->hay;
}
static inline void ngd_cero(struct ng *n, struct ng_dep *d) { for (uint32_t i = 0; i < NGD_MAX + 2; i++) d->cic[i] = d->vec[i] = 0; d->cua0 = (uint32_t)n->cuadros; d->c0 = n->ciclos68; }
/* v: donde empieza cada trozo, por orden y sin repetir, y al final donde acaba el ultimo. nc trozos; 0, se deja de medir (y con np tambien a 0, no cuesta nada) */
static inline void ngd_pon(struct ng *n, struct ng_dep *d, const uint32_t *v, uint32_t nc, const uint32_t *para, uint32_t np)
{
    if (nc > NGD_MAX) nc = NGD_MAX;
    if (np > NGD_PARA) np = NGD_PARA;
    for (uint32_t i = 0; i <= nc && nc; i++) { d->cor[i] = v[i]; if (i && d->cor[i] <= d->cor[i - 1]) { nc = i - 1; break; } }
    for (uint32_t i = 0; i < np; i++) d->para[i] = para[i];
    d->nc = nc; d->np = np; d->hay = 0; d->modo = 0; d->ult = nc + 1; ngd_cero(n, d); ngd_engancha(n, d);
}
#endif
