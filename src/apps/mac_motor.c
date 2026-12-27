/* SOMA_1224_MAC_VENTANA: ver mac_motor.h */
#include "mac_motor.h"
#define BAR() __asm__ volatile ("" ::: "memory")
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc)      /* los tiene la ventana: se piden y se vuelve a preguntar */
{
    struct mac_motor *o = (struct mac_motor *)x; struct maq_ctl *c = o->c; if (n > 64) return -1;
    if (o->pedido && c->d_listo && o->p_u == (uint32_t)u && o->p_lba == lba && o->p_n == n && o->p_e == (uint32_t)esc) {
        BAR(); o->pedido = 0; c->d_listo = 0; if (c->d_res && o->p_t == n) return -1;
        if (!c->d_res) { if (!esc) { __builtin_memcpy(b, o->buf, n * 512); ade_llega(&o->ade, o->p_u, lba, n, o->p_t, o->buf); } return 0; }
        o->ade.sigue[u] = ~0u;                       /* con los de mas no ha podido ser: solo los que hacen falta */
    }
    uint32_t t = n; if (esc) { __builtin_memcpy(o->buf, b, n * 512); ade_escribe(&o->ade, (uint32_t)u, lba, n); } else { if (ade_da(&o->ade, (uint32_t)u, lba, n, b)) return 0; t = ade_pide(&o->ade, (uint32_t)u, lba, n); }
    o->pedido = 1; o->p_t = t; o->p_u = (uint32_t)u; o->p_lba = lba; o->p_n = n; o->p_e = (uint32_t)esc; c->d_unidad = o->p_u; c->d_lba = lba; c->d_n = t; c->d_escribe = o->p_e; c->d_listo = 0; return 1;
}
/* SOMA_1256_ADELANTO: lo que se lee del disco y lo que piden otras ordenes van por el mismo bufer. Si habia una lectura hecha y sin recoger, esa orden la pisaba, y al programa
 * le llegaba otra cosa en vez de su sector: se vuelve a pedir */
static void repite(struct mac_motor *o) { if (!o->pedido || (o->p_e && o->c->d_listo)) return; o->pedido = 0; o->c->d_listo = 0; o->c->d_n = 0; }
uint32_t mamo_ram(uint32_t p) { return p < MACP_N ? MAC_PERFILES[p].ap == 3 ? LISA_RAM : MAC_PERFILES[p].ap ? AP_RAM : MAC_PERFILES[p].ram_kb * 1024u + (MAC_PERFILES[p].ii ? MAI_MAS : 0) : 0; }
/* SOMA_1255_CUADRO: la foto de la pantalla se hace al acabar cada cuadro, que es cuando esta entera. Antes se hacia al acabar el rato que tocaba correr, casi siempre con
 * el siguiente a medio dibujar: lo que se movia salia partido. Si no ha cambiado nada, no se vuelve a pasar */
static void ap_cuadro(void *x)
{
    struct mac_motor *o = (struct mac_motor *)x; struct ap_maq *a = &o->a; struct maq_ctl *c = o->c; a->pinta = 0; uint64_t h = ap_firma(a); if (h == o->firma && o->pintada) return;
    o->firma = h; o->pintada = 1; ap_imagen(a, (uint32_t *)(void *)o->img); c->w = AP_W; c->h = AP_H; c->r[2] = 1;
}
static void lisa_cuadro(void *x)
{
    struct mac_motor *o = (struct mac_motor *)x; struct lisa_maq *l = &o->l; struct maq_ctl *c = o->c; l->pinta = 0; uint64_t h = lisa_firma(l); if (h == o->firma && o->pintada) return;
    o->firma = h; o->pintada = 1; lisa_imagen(l, (uint32_t *)(void *)o->img); c->w = LISA_W; c->h = LISA_H; c->r[2] = 1;
}
static void mac_cuadro(void *x)
{
    struct mac_motor *o = (struct mac_motor *)x; struct mac_maq *m = &o->m; struct maq_ctl *c = o->c;
    m->pinta = 0; const uint8_t *p = m->ram + (m->ram_n - ((m->v.ora & 0x40) || !(m->v.ddra & 0x40) ? 0x5900u : 0xD900u)); uint32_t n8 = MAC_W * MAC_H / 8; uint64_t h = 1469598103934665603ull;
    if (m->p->ii) { p = m->ii.vram; n8 = (m->w << m->ii.modo >> 3) * m->h; h ^= m->ii.modo; for (uint32_t i = 0; i < 256; i++) h = (h ^ m->ii.pal[i]) * 1099511628211ull; }
    if (m->p->lc) p = mlc_video(m, &n8);
    for (uint32_t i = 0; i < n8; i += 8) { uint64_t w; __builtin_memcpy(&w, p + i, 8); h = (h ^ w) * 1099511628211ull; h ^= h >> 29; }
    if (h == o->firma && o->pintada) return;
    o->firma = h; o->pintada = 1; mac_imagen(m, (uint32_t *)(void *)o->img); c->w = m->w; c->h = m->h; c->r[2] = 1;
}
/* SOMA_1243_APPLE_1_Y_II */
static int ap_pon(struct mac_motor *o, uint8_t *ram, const struct mac_req *q, const uint8_t *rom)
{
    struct ap_maq *a = &o->a; o->ap = MAC_PERFILES[q->modelo].ap; a->ctx = o; a->cuadro = ap_cuadro; a->sectores = sectores; a->factor = q->factor ? q->factor : 1; a->pant = (uint8_t)q->pant; for (int u = 0; u < 2; u++) ap_disco(a, u, q->d[u].sect, (int)q->d[u].solo);
    return ap_enciende(a, o->ap, ram, rom, q->rom_n);
}
static void ap_da(struct mac_motor *o)
{
    struct ap_maq *a = &o->a; struct maq_ctl *c = o->c; uint32_t f = 0; if (c->tec_l != c->tec_e && ap_tecla(a, c->tec[c->tec_l & 63])) c->tec_l++;
    a->mx = c->raton_x; a->my = c->raton_y; a->bot = (uint8_t)((c->raton_b & 1) | (c->teclas[0x3A >> 3] >> (0x3A & 7) & 1) << 1);      /* los mandos: el raton, y Opcion para el segundo boton */
    a->son_n = 0; c->r[2] = 0; c->r[0] = ap_corre(a, c->a[0], &f); c->r[1] = (int32_t)f; c->r[3] = 0;
    uint32_t n = a->son_n < MAQ_SON_MAX ? a->son_n : MAQ_SON_MAX; __builtin_memcpy(o->son, a->son, n * 2); c->son_n = n; c->son_hz = MAC_SON_HZ; c->fuera = 0; c->raton_usa = 0;
}
/* SOMA_1251_LISA */
static int lisa_pon(struct mac_motor *o, uint8_t *ram, const struct mac_req *q, const uint8_t *rom)
{
    struct lisa_maq *l = &o->l; o->ap = 3; l->x = o; l->cuadro = lisa_cuadro; l->sectores = sectores; l->factor = q->factor ? q->factor : 1; l->ram = ram; lisa_disco(l, 0, q->d[0].sect, (int)q->d[0].solo); lisa_disco(l, 2, q->d[2].sect, (int)q->d[2].solo);
    return lisa_enciende(l, ram, rom, q->rom_n, q->hora, q->pram);
}
static void lisa_da(struct mac_motor *o)
{
    struct lisa_maq *l = &o->l; struct maq_ctl *c = o->c; uint32_t f = 0;
    for (uint32_t i = 0; i < 128; i++) { uint8_t b = (uint8_t)(1u << (i & 7)), a = c->teclas[i >> 3] & b; if (a != (o->antes[i >> 3] & b)) { lisa_tecla(l, i, a != 0); o->antes[i >> 3] ^= b; } }
    if (c->tec_l != c->tec_e) { if (c->tec[c->tec_l & 63] == 0x80) lisa_boton(l); c->tec_l++; }
    lisa_raton(l, (int32_t)(c->raton_x * 720 >> 16), (int32_t)(c->raton_y * 364 >> 16), (int)(c->raton_b & 1));
    l->son_n = 0; c->r[2] = 0; c->r[0] = lisa_corre(l, c->a[0], &f); c->r[1] = (int32_t)f; c->r[3] = l->apagado;
    uint32_t n = l->son_n < MAQ_SON_MAX ? l->son_n : MAQ_SON_MAX; __builtin_memcpy(o->son, l->son, n * 2); c->son_n = n; c->son_hz = MAC_SON_HZ; c->fuera = l->saca == 2; if (l->saca == 2) l->saca = 0;
    for (uint32_t i = 0; i < 64; i++) c->pram[i] = l->f[0xC0 + i];
    c->raton_usa = l->raton_ms != 0;
}
int mamo_enciende(struct mac_motor *o, struct maq_ctl *c, uint8_t *img, uint8_t *buf, uint8_t *son, uint8_t *ram, const struct mac_req *q, const uint8_t *rom)
{
    __builtin_memset(o, 0, sizeof *o); o->c = c; o->img = img; o->buf = buf; o->son = son; for (uint32_t u = 0; u < MAQ_UNID; u++) ade_disco(&o->ade, u, q->d[u].sect); if (q->modelo < MACP_N && MAC_PERFILES[q->modelo].ap) return MAC_PERFILES[q->modelo].ap == 3 ? lisa_pon(o, ram, q, rom) : ap_pon(o, ram, q, rom);
    struct mac_maq *m = &o->m; m->ctx = o; m->cuadro = mac_cuadro; m->sectores = sectores; m->sec = o->sec; m->factor = q->factor ? q->factor : 1;
    __builtin_memcpy(m->rtc.pram, q->pram, 256); for (uint32_t u = 0; u < MAQ_UNID; u++) mac_disco(m, (int)u, 0, q->d[u].sect, (int)q->d[u].solo);
    mac_monitor(m, q->pant); return q->modelo < MACP_N ? mac_enciende(m, (int)q->modelo, ram, MAC_PERFILES[q->modelo].ram_kb * 1024u, rom, q->rom_n, q->hora) : -1;
}
static void corre(struct mac_motor *o)
{
    struct mac_maq *m = &o->m; struct maq_ctl *c = o->c; uint32_t f = 0;
    for (uint32_t i = 0; i < 128; i++) { uint8_t b = (uint8_t)(1u << (i & 7)), a = c->teclas[i >> 3] & b; if (a != (o->antes[i >> 3] & b)) { mac_tecla(m, (uint8_t)i, !a); o->antes[i >> 3] ^= b; } }
    mac_raton(m, (int)(c->raton_x * m->w >> 16), (int)(c->raton_y * m->h >> 16), (int)(c->raton_b & 1));
    m->son_n = 0; c->r[2] = 0; c->r[0] = mac_corre(m, c->a[0], &f); c->r[1] = (int32_t)f; c->r[3] = m->ii.apagado;
    uint32_t n = m->son_n < MAQ_SON_MAX ? m->son_n : MAQ_SON_MAX; __builtin_memcpy(o->son, m->son, n * 2); c->son_n = n; c->son_hz = MAC_SON_HZ;
    for (uint32_t u = 0; u < MAQ_UNID; u++) if (m->u[u].saca) { m->u[u].saca = 0; o->fuera |= 1u << u; }
    c->fuera = o->fuera; if (o->fuera) o->fuera = 0;
    for (uint32_t i = 0; i < 256; i++) c->pram[i] = m->rtc.pram[i];
    if (mac_vive(m)) o->usa = 1;
    c->raton_usa = (uint32_t)o->usa;
}
void mamo_orden(struct mac_motor *o, uint32_t cmd)
{
    struct maq_ctl *c = o->c; struct mac_maq *m = &o->m;
    if (cmd == MAQ_C_INFORME || cmd == MAQ_C_GUARDA) repite(o);
    if (cmd == MAQ_C_DISCO) ade_disco(&o->ade, c->a[0], c->a[1]);
    if (cmd == MAQ_C_GUARDA) { c->r[0] = o->ap == 3 ? lisa_guarda(&o->l) : o->ap ? ap_guarda(&o->a) : 0; return; }      /* SOMA_1253: los Mac escriben cada sector en el momento */
    if (o->ap == 3) switch (cmd) {
    case MAQ_C_CORRE: lisa_da(o); return;
    case MAQ_C_DISCO: lisa_disco(&o->l, (int)c->a[0], c->a[1], (int)c->a[2]); return;
    case MAQ_C_REINICIA: o->pedido = 0; lisa_reinicia(&o->l); return;
    case MAQ_C_VELOCIDAD: o->l.factor = c->a[0] >= 1 && c->a[0] <= 64 ? c->a[0] : 1; return;
    case MAQ_C_INFORME: c->r[0] = (int32_t)lisa_informe(&o->l, (char *)o->buf, 16000); return;
    default: return;
    }
    if (o->ap) switch (cmd) {
    case MAQ_C_CORRE: ap_da(o); return;
    case MAQ_C_DISCO: ap_disco(&o->a, (int)c->a[0], c->a[1], (int)c->a[2]); return;
    case MAQ_C_REINICIA: o->pedido = 0; ap_reinicia(&o->a, 1); return;
    case MAQ_C_VELOCIDAD: o->a.factor = c->a[0] >= 1 && c->a[0] <= 64 ? c->a[0] : 1; return;
    case MAQ_C_INFORME: c->r[0] = (int32_t)ap_informe(&o->a, (char *)o->buf, 16000); return;
    default: return;
    }
    switch (cmd) {
    case MAQ_C_CORRE: corre(o); break;
    case MAQ_C_DISCO: mac_disco(m, (int)c->a[0], 0, c->a[1], (int)c->a[2]); break;
    case MAQ_C_REINICIA: o->pedido = o->usa = 0; mac_reinicia(m); break;
    case MAQ_C_VELOCIDAD: m->factor = c->a[0] >= 1 && c->a[0] <= 64 ? c->a[0] : 1; break;
    case MAQ_C_INFORME: c->r[0] = (int32_t)mac_informe(m, (char *)o->buf, 16000); break;
    default: break;
    }
}
