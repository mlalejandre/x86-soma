/* SOMA_1203_PC_VENTANA: el motor de SOMA PC (ver pc_motor.h) */
#include "pc_motor.h"

static void cp(uint8_t *d, const uint8_t *s, uint32_t n) { __builtin_memcpy(d, s, n); }

uint32_t pcmo_ram(uint32_t p) { return p < PCP_N && PC_PERFILES[p].listo ? (PC_PERFILES[p].ram_kb + (PC_PERFILES[p].video_kb > 256 ? PC_PERFILES[p].video_kb : 0) + PC_PERFILES[p].vudu_kb) * 1024u : 0; }

/* un sector: la primera vez se pide fuera; cuando vuelve a preguntar por el mismo y ya esta, se da */
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int escribe)
{
    struct pc_motor *o = (struct pc_motor *)x; struct pc_ctl *c = o->c;
    if (n * 512u > PC_BUF_MAX) return -1;
    if (o->pedido && o->p_u == (uint32_t)u && o->p_lba == lba && o->p_n == n && o->p_e == (uint32_t)escribe) {
        if (!c->d_listo) return 1;
        o->pedido = 0; c->d_listo = 0;
        if (c->d_res && o->p_t == n) return -1;
        if (!c->d_res) { if (!escribe) { cp(b, o->buf, n * 512u); ade_llega(&o->ade, o->p_u, lba, n, o->p_t, o->buf); } return 0; }
        o->ade.sigue[u] = ~0u;                       /* con los de mas no ha podido ser: solo los que hacen falta */
    }
    uint32_t t = n; if (escribe) { cp(o->buf, b, n * 512u); ade_escribe(&o->ade, (uint32_t)u, lba, n); } else { if (ade_da(&o->ade, (uint32_t)u, lba, n, b)) return 0; t = ade_pide(&o->ade, (uint32_t)u, lba, n); }
    o->pedido = 1; o->p_t = t; o->p_u = (uint32_t)u; o->p_lba = lba; o->p_n = n; o->p_e = (uint32_t)escribe;
    c->d_unidad = (uint32_t)u; c->d_lba = lba; c->d_n = t; c->d_escribe = (uint32_t)escribe; c->d_listo = 0;
    return 1;
}
/* SOMA_1256_ADELANTO: lo que se lee del disco y lo que piden otras ordenes van por el mismo bufer. Si habia una lectura hecha y sin recoger, esa orden la pisaba, y al programa
 * le llegaba otra cosa en vez de su sector: se vuelve a pedir */
static void repite(struct pc_motor *o) { if (!o->pedido || (o->p_e && o->c->d_listo)) return; o->pedido = 0; o->c->d_listo = 0; o->c->d_n = 0; }
static int archivo_de(void *x, struct pcr_op *p, uint8_t *d) { struct pc_motor *o = (struct pc_motor *)x;
    /* SOMA_1262_VELOCIDAD: los sectores seguidos del CD, de 32 en 32 KB: cada viaje a la ventana cuesta mas que leerlos */
    if (p->op == PCR_CD_TOC) o->cd_n = 0;
    if (p->op != PCR_CD_LEE || p->n >= 16 || d != o->cd.d) { repite(o); return o->archivo(0, p, d); }
    uint32_t l = p->off, n = p->n, q = n; if (l >= o->cd_lba && n <= o->cd_n && l - o->cd_lba <= o->cd_n - n) { __builtin_memcpy(d, o->cd_b + (l - o->cd_lba) * 2048, n * 2048); p->res = (int32_t)(n * 2048); o->cd_sigue = l + n; return 0; }
    if (l == o->cd_sigue && l < o->cd.toc.fin) { q = o->cd.toc.fin - l; if (q > 16) q = 16; if (q < n) q = n; }
    repite(o); p->n = q; int e = o->archivo(0, p, d); if (q > n && (e || p->res != (int32_t)(q * 2048))) { p->n = q = n; e = o->archivo(0, p, d); }
    p->n = n; if (e || p->res != (int32_t)(q * 2048)) return e;
    if (q > n) { __builtin_memcpy(o->cd_b, d, q * 2048); o->cd_lba = l; o->cd_n = q; }
    p->res = (int32_t)(n * 2048); o->cd_sigue = l + n; return 0;
}      /* S: y el CD (tambien su musica, que suena mientras se lee el disco duro) */
static int red(void *x, struct pc_maq *m, uint8_t n) { return pcn_servicio(&((struct pc_motor *)x)->red, m, n); }
int pcmo_enciende(struct pc_motor *o, struct pc_ctl *c, uint8_t *img, uint8_t *buf, uint8_t *son, uint8_t *ram, uint32_t ram_n, const struct pc_req *q,
                  int (*archivo)(void *ctx, struct pcr_op *o, uint8_t *d))
{
    if (!pcmo_ram(q->perfil) || ram_n < pcmo_ram(q->perfil)) return -1;
    __builtin_memset(o, 0, sizeof *o);
    o->c = c; o->img = img; o->buf = buf; o->son = son;
    o->m.ctx = o; o->m.sectores = sectores; o->m.red = red; o->archivo = archivo; o->red.ctx = o->cd.ctx = o; o->red.archivo = q->compartida ? archivo_de : 0; o->cd.pide = archivo_de; o->red.cd = &o->cd; o->m.cd = &o->cd; pcd_reinicia(&o->cd); o->cd.mira = q->cd != 0; o->m.hora0 = q->hora; o->m.arranque = q->arranque != 0;
    for (int i = 0; i < PC_UNIDADES; i++) { pcm_disco(&o->m, i, q->d[i].total, q->d[i].solo != 0); if (i >= 2 && o->m.d[i].total) pcm_geometria(&o->m.d[i], q->mbr[i - 2]); ade_disco(&o->ade, (uint32_t)i, o->m.d[i].total); }
    pcm_enciende(&o->m, pcm_perfil(q->perfil, q->suya), ram, ram_n);
    if (q->ipms >= 50 && q->ipms <= 1000000) o->m.ipms = q->ipms;
    return 0;
}
/* las teclas que han cambiado: primero las que se aprietan (y antes que ninguna, Mayus, Ctrl y Alt), despues las que se sueltan */
static int es_mod(int i) { int k = i & 0x7F; return k == 0x1D || k == 0x38 || ((k == 0x2A || k == 0x36) && i < 0x80); }
static void teclas(struct pc_motor *o)
{
    uint8_t k[32];
    for (int i = 0; i < 32; i++) k[i] = o->c->teclas[i];
    for (int v = 0; v < 3; v++) for (int i = 1; i < 256; i++) {
        int a = k[i >> 3] >> (i & 7) & 1, b = o->antes[i >> 3] >> (i & 7) & 1;
        if (a == b || !(i & 0x7F) || (v == 0 ? !a || !es_mod(i) : v == 1 ? !a || es_mod(i) : a)) continue;
        pcm_tecla(&o->m, (uint8_t)(i & 0x7F), i >= 0x80, a);
        if (a && !es_mod(i)) { o->rep_c = (uint8_t)i; o->rep_t = o->m.t + PC_HZ / 2; }
        else if (!a && o->rep_c == i) o->rep_c = 0;
    }
    cp(o->antes, k, 32);
    if (o->rep_c && o->m.t >= o->rep_t) { if (!o->m.kq_n) pcm_tecla(&o->m, o->rep_c & 0x7F, o->rep_c >= 0x80, 1); o->rep_t = o->m.t + PC_HZ / 15; }   /* medio segundo y 15 por segundo */
}
/* de ocho en ocho bytes: con los 256 KB de la VGA (SOMA_1206_PC_VGA) y sesenta veces por segundo, de uno en uno se nota */
static uint64_t mezcla(uint64_t h, const void *v, uint32_t n)
{
    const uint8_t *p = (const uint8_t *)v;
    for (; n >= 8; p += 8, n -= 8) { uint64_t x; __builtin_memcpy(&x, p, 8); h = (h ^ x) * 0x9E3779B97F4A7C15ull; h ^= h >> 32; }
    while (n--) h = (h ^ *p++) * 0x100000001B3ull;
    return h;
}
static int pinta(struct pc_motor *o)
{
    struct pc_maq *m = &o->m;
    uint32_t fase = (uint32_t)(m->t * 35u / PC_HZ);          /* media cuenta de cuadros: el cursor late a unos 2 Hz */
    uint64_t h = 0xCBF29CE484222325ull ^ ((fase >> 3) & 3);
    if (pcz_sale(m)) h = mezcla(h, &m->vudu.veces, sizeof m->vudu.veces); else {      /* SOMA_1221_PC_VOODOO */
    h = mezcla(h, m->vram, sizeof m->vram);
    if (m->sv.on) { uint32_t n = m->sv.paso * m->sv.h, a = m->sv.ini; h = mezcla(h, &m->sv, sizeof m->sv) ^ pcir_firma(m); if (m->sv.bpp == 4) { n *= 4; a *= 4; } if (a < m->vga_n) h = mezcla(h, m->vga + a, n < m->vga_n - a ? n : m->vga_n - a); }
    else h = mezcla(h, m->vga, 262144u);
    h = mezcla(h, m->crtc, sizeof m->crtc); h = mezcla(h, m->attr, sizeof m->attr); h = mezcla(h, m->dac, sizeof m->dac); h = mezcla(h, m->gc, sizeof m->gc); h = mezcla(h, m->seq, sizeof m->seq);
    { const struct pc_raton *r = &m->raton; int32_t k[5] = { r->ver > 0, r->ver > 0 ? r->x : 0, r->ver > 0 ? r->y : 0, m->modo, m->dac_m }; h = mezcla(h, k, sizeof k); if (r->ver > 0) h = mezcla(h, r->mas, sizeof r->mas); }
    }
    if (o->pintada && h == o->firma) return 0;
    o->firma = h; o->pintada = 1;
    int w = 0, a = 0; o->nueva = 1;
    pcm_imagen(m, (uint32_t *)(void *)o->img, &w, &a, fase);
    o->c->w = (uint32_t)w; o->c->h = (uint32_t)a;
    return 1;
}
void pcmo_orden(struct pc_motor *o, uint32_t cmd)
{
    struct pc_ctl *c = o->c; struct pc_maq *m = &o->m;
    switch (cmd) {
    case PC_C_CORRE: {
        if (o->cd.mira) { o->cd.mira = 0; pcd_disco(&o->cd, 1); }
        uint32_t us = c->a[0]; if (us > 100000) us = 100000;
        if (!(o->pedido && !c->d_listo)) {
            uint64_t t0 = m->t;
            teclas(o); { int32_t x = c->raton_ex, y = c->raton_ey; pcm_raton_empuja(m, x - o->ex, y - o->ey); o->ex = x; o->ey = y; } pcm_raton(m, (int)(c->raton_x & 0xFFFF), (int)(c->raton_y & 0xFFFF), (int)(c->raton_b & 7));
            /* SOMA_1206_PC_VGA: la foto se hace justo cuando el haz acaba la pantalla, como la veria un monitor: a mitad de cuadro saldrian los
             * dibujos a medio borrar de los juegos que pintan en el retrazo */
            uint32_t v = pcv_retrazo(m, us); int e = 0;
            if (v < us) { e = pcm_corre(m, v); if (!e) (void)pinta(o); }
            if (e || pcm_corre(m, v < us ? us - v : us)) { uint64_t h = (m->t - t0) * 1000000u / PC_HZ; c->r[0] = 1; c->r[1] = (int32_t)(h < us ? us - h : 0); }
            else { c->r[0] = 0; c->r[1] = 0; }
        } else { c->r[0] = 1; c->r[1] = (int32_t)us; }
        if (c->r[0]) c->r[2] = 0; else { c->r[2] = o->nueva; o->nueva = 0; }
        c->raton_usa = (uint32_t)pcr_usa(m);
        { uint32_t n = m->son.n < PC_SON_MAX ? m->son.n : PC_SON_MAX; cp(o->son, (const uint8_t *)m->son.buf, n * 4u); c->son_n = n; m->son.n = 0; }
        c->letras = o->red.puesta ? (uint32_t)(o->cd.letra + 1) | (uint32_t)(o->red.unidad + 1) << 8 : 0;
        c->apaga = m->apagar;
        c->mips = (uint32_t)(m->c.hechas / 1000u);
        break; }
    case PC_C_DISCO: {
        repite(o);
        uint32_t u = c->a[0]; if (u == PC_U_CD) { pcd_disco(&o->cd, c->a[1] != 0); break; }
        if (u >= PC_UNIDADES) break;
        if (o->pedido && o->p_u == u) { c->d_res = -1; c->d_listo = 1; }    /* lo que se estaba leyendo de ese disco ya no llega */
        pcm_disco(m, (int)u, c->a[1], c->a[2] != 0); ade_disco(&o->ade, u, m->d[u].total);
        if (u >= 2 && m->d[u].total) pcm_geometria(&m->d[u], o->buf);
        break; }
    case PC_C_REINICIA: o->pedido = 0; c->d_listo = 0; pcm_reinicia(m); break;
    case PC_C_VELOCIDAD: if (c->a[0] >= 50 && c->a[0] <= 1000000) { m->ipms = c->a[0]; m->t_resto = 0; } break;
    case PC_C_TEXTO: repite(o); c->r[0] = c->a[0] == 1 ? pcm_informe(m, (char *)o->buf, 4096) : c->a[0] == 2 ? pcm_caja(m, (char *)o->buf, 4096) : c->a[0] == 3 ? pcm_vuelta(m, (char *)o->buf, 16384) : c->a[0] == 4 ? pcm_hilos(m, (char *)o->buf, 16384) : pcm_texto(m, (char *)o->buf, 4096); break;
    default: break;
    }
}
