/* SOMA_1206_PC_VGA: el raton de SOMA PC. El controlador (INT 33h, el de Microsoft) esta en la BIOS: no hay que cargar nada. La ventana dice
 * donde esta el puntero dentro de la pantalla y los programas lo ven justo ahi, sin capturarlo; los que miran lo que se ha movido, tambien. */
#include "pc_maq.h"
#define AX c->r[PC_AX].w
#define BX c->r[PC_BX].w
#define CX c->r[PC_CX].w
#define DX c->r[PC_DX].w
#define SI c->r[PC_SI].w
#define DI c->r[PC_DI].w

static int alto(const struct pc_maq *m) { return m->modo == 0x10 || m->modo == 0x0F ? 350 : m->modo == 0x11 || m->modo == 0x12 ? 480 : 200; }
static int entre(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void fijo(struct pc_maq *m) { struct pc_raton *r = &m->raton; r->x = entre(r->x, r->x0, r->x1); r->y = entre(r->y, r->y0, r->y1); }
void pcr_reinicia(struct pc_maq *m)
{
    static const uint16_t F[32] = { 0x3FFF, 0x1FFF, 0x0FFF, 0x07FF, 0x03FF, 0x01FF, 0x00FF, 0x007F, 0x003F, 0x001F, 0x01FF, 0x10FF, 0x30FF, 0xF87F, 0xF87F, 0xFC7F,
        0x0000, 0x4000, 0x6000, 0x7000, 0x7800, 0x7C00, 0x7E00, 0x7F00, 0x7F80, 0x7C00, 0x6C00, 0x4600, 0x0600, 0x0300, 0x0300, 0x0000 };
    struct pc_raton *r = &m->raton; int p = r->puesto, b = r->bot, ax = r->ax, ay = r->ay, hay = r->hay;
    __builtin_memset(r, 0, sizeof *r); r->puesto = p; r->bot = b; r->ax = ax; r->ay = ay; r->hay = hay;
    r->alto = alto(m); r->x1 = 639; r->y1 = r->alto - 1; r->x = 320; r->y = r->alto / 2; r->rx = 8; r->ry = 16;
    for (int i = 0; i < 32; i++) r->mas[i] = F[i];
}
/* ---------------------------------------------------------------- SOMA_1220_PC_IDE: el raton PS/2 */
#define P (&m->ps2)
static void da(struct pc_maq *m, uint8_t v) { if (P->qn < sizeof P->q) P->q[(P->qi + P->qn++) % sizeof P->q] = v; }
void pcp_reinicia(struct pc_maq *m) { P->on = P->remoto = P->eco = P->param = P->escala = 0; P->res = 2; P->rate = 100; P->qn = P->qi = 0; P->pn = 0; P->sal = 0; }
/* lo que mide la pantalla del programa, en pasos: con Windows, un paso por punto; los controladores de DOS cuentan 640 x 400 */
static void mide(const struct pc_maq *m, int *w, int *h) { *w = 640; *h = 400; if (m->sv.on) { *w = (int)m->sv.w; *h = (int)m->sv.h; } else if (m->modo == 0x11 || m->modo == 0x12) *h = 480; else if (m->modo == 0x0F || m->modo == 0x10) *h = 350; }
static void pcp_mueve(struct pc_maq *m, int fx, int fy, int bot)
{
    int w, h; fx = entre(fx, 0, 65535); fy = entre(fy, 0, 65535); if (!P->on) { P->fx = fx; P->fy = fy; return; }
    mide(m, &w, &h); int x = fx * (w - 1) / 65535, y = fy * (h - 1) / 65535;
    /* al tocar un borde, un empujon mas largo que la pantalla: si los dos punteros se habian separado, ahi se vuelven a juntar */
    if (x != P->tx) { if (!x) P->sx = w; else if (x == w - 1) P->sx = 0; }
    if (y != P->ty) { if (!y) P->sy = h; else if (y == h - 1) P->sy = 0; }
    /* SOMA_1267_PUNTERO: con una pantalla recien puesta no se sabe donde ha dejado el sistema su puntero (no siempre en el centro: ReactOS lo sacaba a 370 puntos). Al
     * primer movimiento se lleva a la esquina, donde seguro que para, y de ahi a su sitio: un cuarto de segundo, una vez */
    if (w != P->w || h != P->h) { P->w = (uint16_t)w; P->h = (uint16_t)h; P->casa = m->sv.on || (m->modo >= 0x0F && m->modo <= 0x12) ? 0xFFFF : 0; if (P->casa) { P->sx = x; P->sy = y; } }
    if (P->quieto && (fx != P->fx || fy != P->fy || bot != P->bot)) P->quieto = 0;      /* recien encendido no manda nada hasta que lo muevan, como uno de verdad: el sistema aun se esta preparando y se descuadraba (ReactOS) */
    if (P->casa == 0xFFFF && (fx != P->fx || fy != P->fy)) P->casa = (uint16_t)((w > h ? w : h) / 5 + 2);
    P->fx = fx; P->fy = fy; P->tx = x; P->ty = y; P->bot = bot & 7;
}
static void paquete(struct pc_maq *m, int dx, int dy)          /* dy, hacia abajo */
{
    dy = -dy; da(m, (uint8_t)(8 | P->bot | (dx < 0 ? 0x10 : 0) | (dy < 0 ? 0x20 : 0))); da(m, (uint8_t)dx); da(m, (uint8_t)dy); P->sal = P->bot;
}
int pcp_tiene(const struct pc_maq *m) { return P->qn || (P->on && !P->remoto && !P->quieto && ((P->casa && P->casa != 0xFFFF) || P->tx != P->sx || P->ty != P->sy || P->bot != P->sal)); }
/* el byte que toca mandar, o -1 */
int pcp_saca(struct pc_maq *m)
{
    if (!P->qn) {
        int dx = P->tx - P->sx, dy = P->ty - P->sy; if (!pcp_tiene(m)) return -1;
        if (P->casa && P->casa != 0xFFFF) { int b = P->bot; P->bot = P->sal; paquete(m, -5, -5); P->bot = (uint8_t)b; if (!--P->casa) P->sx = P->sy = 0; goto ya; }
        dx = entre(dx, -5, 5); dy = entre(dy, -5, 5); P->sx += dx; P->sy += dy; paquete(m, dx, dy);
    }
ya:;
    uint8_t v = P->q[P->qi]; P->qi = (uint8_t)((P->qi + 1) % sizeof P->q); P->qn--; return v;
}
void pcp_orden(struct pc_maq *m, uint8_t v)
{
    if (P->param) { if (P->param == 0xF3) P->rate = v; else P->res = v & 3; P->param = 0; da(m, 0xFA); return; }
    if (P->eco && v != 0xFF && v != 0xEC) { da(m, v); return; }
    P->qn = P->qi = 0;
    switch (v) {
    case 0xFF: pcp_reinicia(m); da(m, 0xFA); da(m, 0xAA); da(m, 0); break;
    case 0xF2: da(m, 0xFA); da(m, 0); break;
    case 0xF3: case 0xE8: P->param = v; da(m, 0xFA); break;
    case 0xF4: { int w, h; mide(m, &w, &h); if (!P->on) { P->sx = w / 2; P->sy = h / 2; P->tx = P->sx; P->ty = P->sy; P->w = 0; P->quieto = 1; } P->on = 1; da(m, 0xFA); break; }      /* los sistemas empiezan con el puntero en el centro */
    case 0xF5: P->on = 0; da(m, 0xFA); break;
    case 0xF6: P->on = P->remoto = P->escala = 0; P->res = 2; P->rate = 100; da(m, 0xFA); break;
    case 0xE6: case 0xE7: P->escala = v & 1; da(m, 0xFA); break;
    case 0xEA: P->remoto = 0; da(m, 0xFA); break;
    case 0xF0: P->remoto = 1; da(m, 0xFA); break;
    case 0xEC: case 0xEE: P->eco = v == 0xEE; da(m, 0xFA); break;
    case 0xE9: da(m, 0xFA); da(m, (uint8_t)(P->remoto << 6 | P->on << 5 | P->escala << 4 | (P->bot & 1) << 2 | (P->bot >> 2 & 1) << 1 | (P->bot >> 1 & 1))); da(m, P->res); da(m, P->rate); break;
    case 0xEB: { int dx = entre(P->tx - P->sx, -255, 255), dy = entre(P->ty - P->sy, -255, 255); P->sx += dx; P->sy += dy; da(m, 0xFA); paquete(m, dx, dy); break; }
    default: da(m, 0xFE); break;
    }
}
/* la IRQ 12 con el dato del raton puesto. 1: hay un paquete entero, en 0040:00F4 los cuatro datos y en 00F0 a quien llamar */
int pcp_irq(struct pc_maq *m, uint8_t v)
{
    struct pcc *c = &m->c; if (!P->c2 || !P->man) return 0;
    if (!P->pn && !(v & 8) && P->tam == 3) return 0;                     /* a mitad de un paquete: esperar al siguiente */
    P->pk[P->pn++] = v; if (P->pn < P->tam) return 0;
    P->pn = 0; pcc_e16(c, 0x4F0, (uint16_t)P->man); pcc_e16(c, 0x4F2, (uint16_t)(P->man >> 16));
    AX = P->pk[0]; BX = P->pk[1]; CX = P->pk[2]; DX = 0; return 1;
}
int pcp_c2(struct pc_maq *m)                                             /* INT 15h, AH = C2h: 0 o el error, en AH */
{
    struct pcc *c = &m->c; uint8_t al = (uint8_t)AX, bh = (uint8_t)(BX >> 8); static const uint8_t R[7] = { 10, 20, 40, 60, 80, 100, 200 };
    switch (al) {
    case 0: if (bh > 1) return 2;
        if (bh && !P->man) return 5;
        P->c2 = bh; P->pn = 0; pcp_orden(m, bh ? 0xF4 : 0xF5); P->qn = P->qi = 0; m->k_cfg = (uint8_t)(bh ? (m->k_cfg | 2) & ~0x20 : m->k_cfg & ~2); if (bh) { c->sal(m, 0xA1, c->ent(m, 0xA1, 1) & 0xEF, 1); c->sal(m, 0x21, c->ent(m, 0x21, 1) & 0xFB, 1); } return 0;
    case 1: case 5: if (al == 5) { if (bh < 1 || bh > 8) return 2; P->tam = bh; } pcp_reinicia(m); P->c2 = 0; m->k_cfg &= (uint8_t)~2; BX = 0x00AA; return 0;
    case 2: if (bh > 6) return 2; P->rate = R[bh]; return 0;
    case 3: if (bh > 3) return 2; P->res = bh; return 0;
    case 4: BX = (uint16_t)(BX & 255); return 0;
    case 6: if (bh == 1 || bh == 2) { P->escala = bh == 2; return 0; } if (bh) return 2;
        BX = (uint16_t)((BX & 0xFF00) | P->on << 5 | P->escala << 4 | (P->bot & 1) << 2 | (P->bot >> 1 & 1)); CX = (uint16_t)((CX & 0xFF00) | P->res); DX = (uint16_t)((DX & 0xFF00) | P->rate); return 0;
    case 7: P->man = (uint32_t)c->s[PC_ES].sel << 16 | BX; if (!P->man) { P->c2 = 0; P->on = 0; } return 0;
    default: return 1;
    }
}
#undef P

/* SOMA_1257_RATON_JUEGOS: muchos juegos no miran donde esta el puntero, sino cuanto se ha movido el raton, para girar. Tres cosas:
 *  - Lo movido se cuenta con el puntero de SOMA y no con el del programa, que puede tenerlo encerrado en un trozo (o en un punto) de la pantalla.
 *  - Contra el borde de la pantalla completa se sigue contando (pcm_raton_empuja): antes se dejaba de girar.
 *  - Los que devuelven el puntero al centro despues de mirarlo (orden 4, una y otra vez): mientras lo hagan, el puntero es suyo y solo se le suma lo que se mueve */
static int libre(const struct pc_maq *m) { return m->t < m->raton.libre_t; }
void pcm_raton_empuja(struct pc_maq *m, int dx, int dy)
{
    struct pc_raton *r = &m->raton; if (!r->puesto || !(dx | dy)) return;
    dx = entre(dx, -640, 640); dy = entre(dy, -400, 400); r->mx += dx; r->my += dy; r->movido = 1; if (libre(m)) { r->x += dx; r->y += dy * (r->alto ? r->alto : 200) / 400; fijo(m); }
}
void pcm_raton(struct pc_maq *m, int fx, int fy, int bot)
{
    pcp_mueve(m, fx, fy, bot);
    struct pc_raton *r = &m->raton; if (!r->puesto) return;
    int h = r->alto ? r->alto : 200, X = entre(fx, 0, 65535) * 640 / 65536, Y = entre(fy, 0, 65535) * h / 65536, ex = r->x, ey = r->y; uint16_t ev = 0;
    if (r->x1 > 639) X = X * (r->x1 + 1) / 640;                          /* los que se ponen su propia escala */
    if (r->y1 >= h) Y = Y * (r->y1 + 1) / h;
    fx = entre(fx, 0, 65535); fy = entre(fy, 0, 65535); if (!r->hay) { r->hay = 1; r->ax = fx; r->ay = fy; }
    int dx = fx * 640 / 65536 - r->ax * 640 / 65536, dy = fy * h / 65536 - r->ay * h / 65536; r->ax = fx; r->ay = fy; r->mx += dx; r->my += dy * 2;
    if (libre(m)) { r->x += dx; r->y += dy; } else { r->x = X; r->y = Y; }
    fijo(m); if (r->x != ex || r->y != ey || dx || dy || r->movido) ev |= 1;
    r->movido = 0;
    for (int i = 0; i < 3; i++) {
        int a = r->bot >> i & 1, b = bot >> i & 1; if (a == b) continue;
        uint16_t *q = b ? r->pul[i] : r->sol[i]; q[0]++; q[1] = (uint16_t)r->x; q[2] = (uint16_t)r->y; ev |= (uint16_t)(2 << (i * 2 + !b));
    }
    r->bot = bot & 7;
    if (r->man && (ev & r->man_m)) { r->man_ev |= ev & r->man_m; if (!m->ps2.on || m->perfil->nivel < PCN_286) pcm_irq(m, m->perfil->nivel >= PCN_286 ? 12 : 4); }      /* SOMA_1288_RATON_WINDOWS: con el PS/2 encendido, el aviso ya lo trae su dato */
}
int pcr_usa(const struct pc_maq *m) { const struct pc_raton *r = &m->raton; if (m->ps2.on && !(m->k_cfg & 0x20) && (m->modo > 3 || m->sv.on)) return 1; return r->puesto && (r->ver > 0 || (r->uso && m->t - r->uso < 3ull * PC_HZ)); }
int pcr_irq(struct pc_maq *m)
{
    struct pc_raton *r = &m->raton; struct pcc *c = &m->c; uint16_t ev = r->man_ev; r->man_ev = 0;
    if (!ev || !r->man) return 0;
    r->uso = m->t;
    pcc_e16(c, 0x4F0, (uint16_t)r->man); pcc_e16(c, 0x4F2, (uint16_t)(r->man >> 16));
    AX = ev; BX = (uint16_t)r->bot; CX = (uint16_t)r->x; DX = (uint16_t)r->y; SI = (uint16_t)r->mx; DI = (uint16_t)r->my;
    c->s[PC_DS].sel = 0x40; c->s[PC_DS].base = 0x400;
    return 1;
}
void pcr_vigila(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t v = pcc_l16(c, 0xCC), s = pcc_l16(c, 0xCE), d = (s << 4) + v;
    if (s == 0xF000 && v == 0xE330) return;
    if (pcc_l16(c, 0x86) == 0xF000 || !pcc_l16(c, 0x86)) return;           /* DOS aun no esta (INT 21h) */
    if (d && pcc_l8(c, d) != 0xCF) return;                                /* hay otro controlador: ese manda */
    pcc_e16(c, 0xCC, 0xE330); pcc_e16(c, 0xCE, 0xF000); m->raton.puesto = 1;
}
void pcr_int33(struct pc_maq *m)
{
    struct pc_raton *r = &m->raton; struct pcc *c = &m->c;
    r->puesto = 1; if (AX == 3 || AX == 5 || AX == 6 || AX == 0x0B) r->uso = m->t;
    switch (AX) {
    case 0x00: case 0x21: pcr_reinicia(m); AX = 0xFFFF; BX = 2; break;
    case 0x01: if (r->ver < 1) r->ver++; break;
    case 0x02: r->ver--; break;
    case 0x03: BX = (uint16_t)r->bot; CX = (uint16_t)r->x; DX = (uint16_t)r->y; break;
    case 0x04: r->x = (int16_t)CX; r->y = (int16_t)DX; fijo(m); if (m->t - r->vez_t > PC_HZ / 2) r->vez = 0;
        r->vez_t = m->t; if (r->vez < 8) r->vez++; else r->libre_t = m->t + 2ull * PC_HZ;
        break;
    case 0x05: case 0x06: { uint16_t *q = AX == 5 ? r->pul[BX % 3] : r->sol[BX % 3]; AX = (uint16_t)r->bot; BX = q[0]; CX = q[1]; DX = q[2]; q[0] = 0; break; }
    case 0x07: { int a = (int16_t)CX, b = (int16_t)DX; r->x0 = a < b ? a : b; r->x1 = a < b ? b : a; fijo(m); break; }
    case 0x08: { int a = (int16_t)CX, b = (int16_t)DX; r->y0 = a < b ? a : b; r->y1 = a < b ? b : a; fijo(m); break; }
    case 0x09: r->px = (int16_t)BX; r->py = (int16_t)CX; for (uint32_t i = 0; i < 32; i++) r->mas[i] = pcc_l16(c, c->s[PC_ES].base + (uint16_t)(DX + i * 2)); break;
    case 0x0A: break;
    case 0x0B: CX = (uint16_t)r->mx; DX = (uint16_t)r->my; r->mx = r->my = 0; break;
    case 0x0C: r->man_m = CX; r->man = CX ? (uint32_t)c->s[PC_ES].sel << 16 | DX : 0; r->man_ev = 0; break;
    case 0x0F: r->rx = CX ? CX : 8; r->ry = DX ? DX : 16; break;
    case 0x14: { uint32_t v = r->man; uint16_t k = r->man_m; r->man_m = CX; r->man = CX ? (uint32_t)c->s[PC_ES].sel << 16 | DX : 0; CX = k; DX = (uint16_t)v; c->s[PC_ES].sel = (uint16_t)(v >> 16); c->s[PC_ES].base = (v >> 16) << 4; break; }
    case 0x15: BX = 64; break;
    case 0x1B: BX = 50; CX = 50; DX = 50; break;
    case 0x24: BX = 0x0820; CX = 0x040C; break;                           /* version 8.20, PS/2 */
    default: break;
    }
}
