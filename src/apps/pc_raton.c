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
    struct pc_raton *r = &m->raton; int p = r->puesto, b = r->bot;
    __builtin_memset(r, 0, sizeof *r); r->puesto = p; r->bot = b;
    r->alto = alto(m); r->x1 = 639; r->y1 = r->alto - 1; r->x = 320; r->y = r->alto / 2; r->rx = 8; r->ry = 16;
    for (int i = 0; i < 32; i++) r->mas[i] = F[i];
}
void pcm_raton(struct pc_maq *m, int fx, int fy, int bot)
{
    struct pc_raton *r = &m->raton; if (!r->puesto) return;
    int h = r->alto ? r->alto : 200, X = entre(fx, 0, 65535) * 640 / 65536, Y = entre(fy, 0, 65535) * h / 65536, ex = r->x, ey = r->y; uint16_t ev = 0;
    if (r->x1 > 639) X = X * (r->x1 + 1) / 640;                          /* los que se ponen su propia escala */
    if (r->y1 >= h) Y = Y * (r->y1 + 1) / h;
    r->x = X; r->y = Y; fijo(m);
    if (r->x != ex || r->y != ey) { r->mx += r->x - ex; r->my += (r->y - ey) * 2; ev |= 1; }
    for (int i = 0; i < 3; i++) {
        int a = r->bot >> i & 1, b = bot >> i & 1; if (a == b) continue;
        uint16_t *q = b ? r->pul[i] : r->sol[i]; q[0]++; q[1] = (uint16_t)r->x; q[2] = (uint16_t)r->y; ev |= (uint16_t)(2 << (i * 2 + !b));
    }
    r->bot = bot & 7;
    if (r->man && (ev & r->man_m)) { r->man_ev |= ev & r->man_m; pcm_irq(m, m->perfil->nivel >= PCN_286 ? 12 : 4); }
}
int pcr_usa(const struct pc_maq *m) { const struct pc_raton *r = &m->raton; return r->puesto && (r->ver > 0 || (r->uso && m->t - r->uso < 3ull * PC_HZ)); }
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
    case 0x04: r->x = (int16_t)CX; r->y = (int16_t)DX; fijo(m); break;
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
