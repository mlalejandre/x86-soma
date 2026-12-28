/* SOMA_1222_MAC: ver mac_maq.h. Las direcciones y los hilos, de «Guide to the Macintosh Family Hardware»; el 6522, de su hoja. */
#include "mac_maq.h"
#include "mac_sony.h"

uint64_t mac_us(uint32_t us) { return (uint64_t)us * MAC_HZ / 1000000u + 1; }

/* ---------------------------------------------------------------- VIA 6522. Cuenta a un decimo del reloj */
enum { I_CA2 = 1, I_CA1 = 2, I_SR = 4, I_CB2 = 8, I_CB1 = 16, I_T2 = 32, I_T1 = 64 };
/* SOMA_1271_MAC_LIBRE: en los de 68040, con el hilo B6 del VIA1 a cero (Apple lo puso para A/UX, su Unix), el VIA1 no avisa por el nivel 1 sino por el 6 */
#define AUX(m) ((m)->p->cpu == 40 && (m)->v.ddrb & 0x40 && !((m)->v.orb & 0x40))
static void ipl(struct mac_maq *m) { int n = m->v.ifr & m->v.ier & 0x7F ? 1 : 0; if (!m->p->ii) { m->c.ipl = n; return; } if (n && AUX(m)) n = 6; else if (m->ii.v2.ifr & m->ii.v2.ier & 0x7F) n = 2; m->c30.ipl = n; if (n > m->c30.ipm) m->queda = 0; }
void mac_via_pide(struct mac_maq *m, uint32_t bits) { m->v.ifr |= (uint8_t)bits; ipl(m); }
void mac_via2_pide(struct mac_maq *m, uint32_t bits) { m->ii.v2.ifr |= (uint8_t)bits; ipl(m); }
static void quita_(struct mac_maq *m, struct mac_via *v, uint32_t bits) { v->ifr &= (uint8_t)~bits; ipl(m); }
#define quita(m, b) quita_(m, v, b)
static void timbres_(struct mac_maq *m, struct mac_via *v)       /* lo que ya ha llegado a cero */
{
    if (v->t1_va && m->t >= v->t1) { v->ifr |= I_T1; v->pb7 ^= 1; if (v->acr & 0x40) { uint64_t p = ((uint64_t)v->t1l + 2) * 10; v->t1 += ((m->t - v->t1) / p + 1) * p; } else v->t1_va = 0; ipl(m); }
    if (v->t2_va && m->t >= v->t2) { v->ifr |= I_T2; v->t2_va = 0; ipl(m); }
}
static void timbres(struct mac_maq *m) { timbres_(m, &m->v); if (m->p->ii && !m->p->rbv && !m->p->lc) timbres_(m, &m->ii.v2); }
static uint32_t cuenta(const struct mac_maq *m, uint64_t fin) { return (uint32_t)((int64_t)(fin - m->t) / 10) & 0xFFFF; }
static uint8_t pa(struct mac_maq *m) { const struct mac_via *v = &m->v; uint8_t e = m->p->lc ? (uint8_t)mlc_pa(m) : m->p->rbv ? 0xEF : m->p->ii && !(m->p->id & 1) ? 0xBF : 0xFF; return (uint8_t)((v->ora & v->ddra) | (e & ~v->ddra)); }
static uint8_t pb(struct mac_maq *m)
{
    const struct mac_via *v = &m->v; uint8_t e = 0xC6; if (m->rtc.sal) e |= 1;                  /* 0: el dato del reloj */
    if (MAC_MCU(m->p)) e = m->mcu.pide ? 0 : 8; else if (m->p->adb) { if (!m->adb.irq) e |= 8; e |= 0x30; } else { if (!m->boton) e |= 8; if (m->linea >= MAC_H) e |= 0x40; else e &= (uint8_t)~0x40; }
    return (uint8_t)((v->orb & v->ddrb) | (e & ~v->ddrb));
}
static void cubre(struct mac_maq *m) { if (!m->p->desde_a0) m->cubre = !(m->v.ddra & 0x10) || (m->v.ora & 0x10); }      /* en el Plus la quita el programa; al reiniciar el VIA, vuelve */
uint32_t mac_via_l(struct mac_maq *m, struct mac_via *v, uint32_t r)
{
    int una = v == &m->v; timbres(m);
    switch (r) {
    case 0: quita(m, I_CB1 | ((v->pcr & 0xA0) == 0x20 ? 0 : I_CB2)); return una ? pb(m) : mai_pb(m);
    case 1: quita(m, I_CA1 | ((v->pcr & 0x0A) == 0x02 ? 0 : I_CA2)); return una ? pa(m) : mai_pa(m);
    case 2: return v->ddrb; case 3: return v->ddra;
    case 4: { uint32_t c = cuenta(m, v->t1); quita(m, I_T1); return c & 255; }
    case 5: return cuenta(m, v->t1) >> 8; case 6: return v->t1l & 255; case 7: return v->t1l >> 8;
    case 8: { uint32_t c = cuenta(m, v->t2); quita(m, I_T2); return c & 255; }
    case 9: return cuenta(m, v->t2) >> 8;
    case 10: { uint8_t s = v->sr; quita(m, I_SR); return s; }
    case 11: return v->acr; case 12: return v->pcr;
    case 13: return v->ifr | (v->ifr & v->ier & 0x7F ? 0x80 : 0); case 14: return v->ier | 0x80;
    default: return una ? pa(m) : mai_pa(m);
    }
}
void mac_via_e(struct mac_maq *m, struct mac_via *v, uint32_t r, uint8_t d)
{
    int una = v == &m->v; timbres(m); m->queda = m->c30.queda = 0;         /* que se vuelva a mirar que toca */
    switch (r) {
    case 0: quita(m, I_CB1 | ((v->pcr & 0xA0) == 0x20 ? 0 : I_CB2)); v->orb = d; ipl(m); if (una) mae_via(m); else mai_via2(m); return;
    case 1: quita(m, I_CA1 | ((v->pcr & 0x0A) == 0x02 ? 0 : I_CA2)); v->ora = d; if (una) cubre(m); return;
    case 15: v->ora = d; if (una) cubre(m); return;
    case 2: v->ddrb = d; ipl(m); if (una) mae_via(m); else mai_via2(m); return; case 3: v->ddra = d; if (una) cubre(m); return;
    case 4: case 6: v->t1l = (uint16_t)((v->t1l & 0xFF00) | d); return;
    case 5: v->t1l = (uint16_t)((v->t1l & 255) | d << 8); quita(m, I_T1); v->t1 = m->t + ((uint64_t)v->t1l + 1) * 10 + 5; v->t1_va = 1; v->pb7 = 0; return;
    case 7: v->t1l = (uint16_t)((v->t1l & 255) | d << 8); quita(m, I_T1); return;
    case 8: v->t2l = (uint16_t)((v->t2l & 0xFF00) | d); return;
    case 9: v->t2l = (uint16_t)((v->t2l & 255) | d << 8); quita(m, I_T2); v->t2 = m->t + ((uint64_t)v->t2l + 1) * 10 + 5; v->t2_va = !(v->acr & 0x20); return;
    case 10: v->sr = d; quita(m, I_SR); if (una) mae_sr(m); return;
    case 11: v->acr = d; if (una) mae_acr(m); return;
    case 12: v->pcr = d; return;
    case 13: quita(m, d & 0x7F); return;
    default: if (d & 0x80) v->ier |= d & 0x7F; else v->ier &= (uint8_t)~d; ipl(m); return;
    }
}
/* ---------------------------------------------------------------- el puerto serie (SCC 8530), sin nada enchufado; el IWM, sin disco dentro; y el SCSI, vacio */
uint32_t mac_scc_l(struct mac_maq *m, uint32_t a)
{
    int c = a >> 1 & 1; if (a & 4) return 0;                      /* dato */
    uint32_t r = m->scc_p; m->scc_p = 0; return r == 0 ? 0x44 : r == 1 ? 0x07 : r == 2 ? m->scc_r[1][2] : r == 12 || r == 13 || r == 15 ? m->scc_r[c][r] : 0;
}
void mac_scc_e(struct mac_maq *m, uint32_t a, uint8_t d)
{
    int c = a >> 1 & 1; if (a & 4) return;
    if (!m->scc_p) { if (d & 0xF8 && (d >> 3 & 7) != 1) m->scc_p = 0; else m->scc_p = d & 15; m->scc_r[c][0] = d; if ((d >> 3 & 7) == 1) m->scc_p = (uint8_t)(8 | (d & 7)); else if (!(d & 0x38)) m->scc_p = d & 7; return; }
    m->scc_r[c][m->scc_p & 15] = d; m->scc_p = 0;
}
uint32_t mac_iwm(struct mac_maq *m, uint32_t a, int esc, uint8_t d)
{
    uint32_t r = a >> 9 & 15; if (r & 1) m->iwm_l |= (uint8_t)(1 << (r >> 1)); else m->iwm_l &= (uint8_t)~(1 << (r >> 1));      /* CA0-2, LSTRB, motor, unidad, Q6 y Q7 */
    uint32_t q = m->iwm_l >> 6;
    if (esc) { if (q == 3 && !(m->iwm_l & 0x10)) m->iwm_modo = d & 0x1F; return 0; }
    return q == 1 ? 0x80u | (m->iwm_l & 0x10u) << 1 | m->iwm_modo : q == 2 ? 0xC0 : q == 0 ? (m->iwm_l & 0x10 ? 0 : 0xFF) : 0;
}
uint32_t mac_scsi_l(struct mac_maq *m, uint32_t a)
{
    const struct mac_scsi *s = &m->scsi;
    switch (a >> 4 & 7) {
    case 0: case 6: return s->icr & 1 ? s->odr : 0; case 1: return (uint32_t)(s->icr & 0x9F) | (s->mr & 1 ? 0x40u : 0); case 2: return s->mr; case 3: return s->tcr;
    case 4: return (s->icr & 0x80u) | (s->icr & 8u) << 3 | (s->icr & 4u) >> 1; case 5: return 0; default: return 0;
    }
}
void mac_scsi_e(struct mac_maq *m, uint32_t a, uint8_t d) { struct mac_scsi *s = &m->scsi; switch (a >> 4 & 7) { case 0: s->odr = d; break; case 1: s->icr = d; break; case 2: s->mr = d; break; case 3: s->tcr = d & 15; break; default: break; } }

/* ---------------------------------------------------------------- la memoria */
void mac_anota(struct mac_maq *m, uint32_t pc, uint32_t dir, uint32_t val, int esc)      /* un acceso a un aparato; los repetidos (esperar a algo) solo se cuentan */
{
    struct mac_rastro *r = &m->ras; for (uint32_t k = 1; k <= 6; k++) { uint32_t i = (r->i_io + 48u - k) % 48; if (r->io[i].n && r->io[i].pc == pc && r->io[i].dir == dir && r->io[i].esc == esc) { r->io[i].n++; r->io[i].val = val; return; } }
    r->io[r->i_io].pc = pc; r->io[r->i_io].dir = dir; r->io[r->i_io].val = val; r->io[r->i_io].n = 1; r->io[r->i_io].esc = (uint8_t)esc; r->i_io = (uint8_t)((r->i_io + 1) % 48);
}
static uint32_t ajeno_l_(struct mac_maq *m, uint32_t a)          /* un byte de lo que no es RAM ni ROM */
{
    switch (a >> 20) {
    case 5: return a >= 0x580000 && m->p->adb ? mac_scsi_l(m, a) : 0xFF;
    case 6: case 7: return m->cubre ? m->ram[a & (m->ram_n - 1)] : 0xFF;
    case 8: case 9: return a & 1 ? 0xFF : mac_scc_l(m, a);
    case 0xC: case 0xD: return a & 1 ? mac_iwm(m, a, 0, 0) : 0xFF;
    case 0xE: return a >= 0xE80000 && !(a & 1) ? mac_via_l(m, &m->v, a >> 9 & 15) : 0xFF;
    case 0xF: return a - 0xF40000 < sizeof MAC_SONY ? MAC_SONY[a - 0xF40000] : a >= 0xF80000 ? 0xFF : 0;
    default: return 0xFF;
    }
}
static uint32_t ajeno_l(struct mac_maq *m, uint32_t a) { uint32_t v = ajeno_l_(m, a); if (a >> 20 != 6 && a >> 20 != 7 && a >> 20 != 0xF) mac_anota(m, m->c.pc, a, v, 0); return v; }
static void ajeno_e(struct mac_maq *m, uint32_t a, uint8_t d)
{
    if (a >> 20 != 6 && a >> 20 != 7) mac_anota(m, m->c.pc, a, d, 1);
    switch (a >> 20) {
    case 5: if (a >= 0x580000 && m->p->adb) mac_scsi_e(m, a, d); break;
    case 6: case 7: if (m->cubre) m->ram[a & (m->ram_n - 1)] = d; break;
    case 0xA: case 0xB: mac_scc_e(m, a, d); break;
    case 0xC: case 0xD: (void)mac_iwm(m, a, 1, d); break;
    case 0xE: if (a >= 0xE80000) mac_via_e(m, &m->v, a >> 9 & 15, d); break;
    default: break;
    }
}
static uint8_t l8(void *x, uint32_t a)
{
    struct mac_maq *m = (struct mac_maq *)x;
    if (a < 0x400000) return m->cubre ? m->rom[a & (m->rom_n - 1)] : m->ram[a & (m->ram_n - 1)];
    if (a < 0x500000) { if (m->p->desde_a0) m->cubre = 0; return m->rom[a & (m->rom_n - 1)]; }
    return (uint8_t)ajeno_l(m, a);
}
static uint16_t l16(void *x, uint32_t a)
{
    struct mac_maq *m = (struct mac_maq *)x; const uint8_t *p;
    if (a < 0x400000) p = m->cubre ? m->rom + (a & (m->rom_n - 1)) : m->ram + (a & (m->ram_n - 1));
    else if (a < 0x500000) { if (m->p->desde_a0) m->cubre = 0; p = m->rom + (a & (m->rom_n - 1)); }
    else { uint32_t h = ajeno_l(m, a); return (uint16_t)(h << 8 | (a >> 20 == 0xE || (a >> 20 | 1) == 9 || a >> 20 == 5 ? h : ajeno_l(m, a + 1))); }      /* los chips de 8 bits, en una sola lectura */
    return (uint16_t)(p[0] << 8 | p[1]);
}
static void e8(void *x, uint32_t a, uint8_t d)
{
    struct mac_maq *m = (struct mac_maq *)x;
    if (a < 0x400000) { if (!m->cubre) m->ram[a & (m->ram_n - 1)] = d; return; }
    if (a < 0x500000) { if (m->p->desde_a0) m->cubre = 0; return; }
    if (a == 0xF4F000 || a == 0xF4F001) return;
    ajeno_e(m, a, d);
}
static void e16(void *x, uint32_t a, uint16_t d)
{
    struct mac_maq *m = (struct mac_maq *)x;
    if (a < 0x400000) { if (!m->cubre) { uint8_t *p = m->ram + (a & (m->ram_n - 1)); p[0] = (uint8_t)(d >> 8); p[1] = (uint8_t)d; } return; }
    if (a < 0x500000) { if (m->p->desde_a0) m->cubre = 0; return; }
    if (a == 0xF4F000) { mad_hook(m, d); return; }
    if (a >> 20 == 6 || a >> 20 == 7) { ajeno_e(m, a, (uint8_t)(d >> 8)); ajeno_e(m, a + 1, (uint8_t)d); return; }
    if (a >> 20 == 0xC || a >> 20 == 0xD || a >> 20 == 0xA || a >> 20 == 0xB) ajeno_e(m, a + 1, (uint8_t)d);        /* estos escuchan por la mitad de abajo */
    else ajeno_e(m, a, (uint8_t)(d >> 8));
}
uint32_t mac_l8(struct mac_maq *m, uint32_t a) { return m->p->ii ? mcpu_l8(&m->c30, a) : l8(m, a & 0xFFFFFF); }
void mac_e8(struct mac_maq *m, uint32_t a, uint32_t v) { if (m->p->ii) mcpu_e8(&m->c30, a, v); else e8(m, a & 0xFFFFFF, (uint8_t)v); }
uint32_t mac_l16(struct mac_maq *m, uint32_t a) { return mac_l8(m, a) << 8 | mac_l8(m, a + 1); }
void mac_e16(struct mac_maq *m, uint32_t a, uint32_t v) { mac_e8(m, a, v >> 8 & 255); mac_e8(m, a + 1, v & 255); }
uint32_t mac_l32(struct mac_maq *m, uint32_t a) { return mac_l16(m, a) << 16 | mac_l16(m, a + 2); }
void mac_e32(struct mac_maq *m, uint32_t a, uint32_t v) { mac_e16(m, a, v >> 16); mac_e16(m, a + 2, v & 0xFFFF); }

/* ---------------------------------------------------------------- encender y andar */
void mac_aparatos(struct mac_maq *m)                          /* lo que hace la instruccion RESET: los chips, no el procesador */
{
    __builtin_memset(&m->v, 0, sizeof m->v); __builtin_memset(m->scc_r, 0, sizeof m->scc_r); __builtin_memset(&m->scsi, 0, sizeof m->scsi); m->scc_p = m->iwm_l = m->iwm_modo = 0; m->c.ipl = 0; mae_reinicia(m); if (m->p->ii) mai_aparatos(m); else cubre(m);
}
static void reset_ext(void *x) { struct mac_maq *m = (struct mac_maq *)x; mac_aparatos(m); m->queda = 0; }
void mac_reinicia(struct mac_maq *m)
{
    mac_aparatos(m); if (MAC_MCU(m->p)) mcu_enciende(m);
    m->cubre = 1; m->espera = 0; m->vars = 0; m->mx = m->my = -1; m->m_hay = 0;
    for (int i = 0; i < MAC_UNID; i++) m->u[i].nuevo = 0;
    if (m->p->ii) { m->rd = m->c30.r; m->ra = m->c30.r + 8; mai_reinicia(m); m->pinta = 1; return; }
    m->rd = m->c.d; m->ra = m->c.a; m->c.doble_fallo = 0; m->c.parado = 0; m->c.sr = 0x2700; m->c.osp = 0; m68k_reinicia(&m->c); m->pinta = 1;
}
int mac_enciende(struct mac_maq *m, int modelo, uint8_t *ram, uint32_t ram_n, const uint8_t *rom, uint32_t rom_n, uint32_t segundos)
{
    if (modelo < 0 || modelo >= MACP_N || rom_n < MAC_PERFILES[modelo].rom_n || ram_n < 1u << 17 || (ram_n & (ram_n - 1))) return -1;
    m->modelo = modelo; m->p = &MAC_PERFILES[modelo]; m->w = MAC_W; m->h = MAC_H; m->ram = ram; m->ram_n = ram_n; m->rom = rom; m->rom_n = m->p->rom_n; m->segundos = segundos; if (!m->factor) m->factor = 1;
    m->c.ctx = m; m->c.lee8 = l8; m->c.lee16 = l16; m->c.esc8 = e8; m->c.esc16 = e16; m->c.reset_ext = reset_ext; m->c.ack = 0; m->c.ti = 0;
    __builtin_memset(ram, 0, ram_n); mad_busca(m); if (m->p->ii) mai_enciende(m); mac_reinicia(m); return 0;
}
static void linea(struct mac_maq *m)                             /* al empezar cada linea: una muestra de sonido, y al acabar la imagen, su aviso */
{
    m->ras.pc[m->ras.i_pc] = m->p->ii ? m->c30.pc : m->c.pc; m->ras.i_pc = (uint8_t)((m->ras.i_pc + 1) % 48);
    const struct mac_via *v = &m->v; uint32_t alto = m->ram_n, b = (m->p->adb || (v->ora & 8) || !(v->ddra & 8) ? alto - 0x300 : alto - 0x5F00) + m->linea * 2;
    int s = 0; if (m->p->ii) s = mai_linea(m); else if (!((v->acr & 0x80 ? v->pb7 : (v->orb & v->ddrb) >> 7) & 1)) s = ((int)m->ram[b & (alto - 1)] - 128) * (int)((v->ora & 7) + 1) * 28;
    if (m->son_n < sizeof m->son / sizeof *m->son) m->son[m->son_n++] = (int16_t)s;
    if (m->linea == MAC_H) {
        mac_via_pide(m, I_CA1); m->cuadros++; m->pinta = 1; if (m->cuadro) m->cuadro(m->ctx);
        if (m->t - m->seg_t >= MAC_HZ) { m->seg_t += MAC_HZ; m->segundos++; if (MAC_MCU(m->p)) mcu_segundo(m); else mac_via_pide(m, I_CA2); }
    }
    if (++m->linea >= MAC_LINEAS) m->linea = 0;
}
/* SOMA_1235_MAC_MEMORIA: el sistema esta en marcha y su memoria baja vale: ROMBase (2AEh), que la pone la ROM al acabar sus pruebas, dice donde esta la ROM; y CrsrCouple
 * (8CFh), que el puntero sigue al raton. Con mirar solo el segundo, la prueba de memoria del arranque (que lo llena todo con un dibujo) parecia un sistema en marcha: se
 * escribia el puntero en medio de la prueba y el Plus y el SE salian con la cara triste (03FFFF) */
int mac_vive(struct mac_maq *m) { return !m->cubre && (mac_l32(m, 0x2AE) & 0xFFFFFF) == (m->p->lc && m->p->lc <= LC_SPICE ? 0xA00000u : m->p->ii ? 0x800000u : 0x400000u) && mac_l8(m, 0x8CF); }
/* el puntero: el Mac guarda en la memoria baja donde esta; se le dice alli, y asi coincide con el de SOMA en todos los programas */
static void puntero(struct mac_maq *m)
{
    if (!m->m_hay || m->mx < 0 || !mac_vive(m)) return;
    uint32_t p = (uint32_t)m->my << 16 | (uint32_t)m->mx; if (mac_l32(m, 0x82C) == p) { m->m_hay = 0; return; }
    mac_e32(m, 0x828, p); mac_e32(m, 0x82C, p); mac_e8(m, 0x8CE, 0xFF); m->m_hay = 0;
}
int mac_corre(struct mac_maq *m, uint32_t us, uint32_t *faltan)
{
    uint64_t fin = m->t + mac_us(us); struct m68k *c = &m->c; uint32_t mas = m->factor * (m->p->mhz / 8u) * (m->p->cpu == 40 ? 3u : 1u); *faltan = 0;      /* los Mac II, al doble de reloj; el IIci, al triple; y el 68040 hace en cada ciclo unas tres veces mas que el 68030 */
    if (m->espera && mad_sigue(m)) { *faltan = us; return 1; }
    puntero(m);
    while (m->t < fin) {
        timbres(m); mae_pasa(m); if (m->mcu.reinicia) { mac_reinicia(m); continue; }      /* lo ha pedido el Mac: Egret tira de su hilo de reinicio */
        while (m->t >= m->linea_t) { linea(m); m->linea_t += MAC_LINEA; }
        uint64_t h = m->linea_t, a = mae_proximo(m); if (a > m->t && a < h) h = a;
        if (m->v.t1_va && m->v.t1 < h) h = m->v.t1;
        if (m->v.t2_va && m->v.t2 < h) h = m->v.t2;
        if (h > fin) h = fin;
        if (h <= m->t) h = m->t + 1;
        m->queda = (int32_t)((h - m->t) * mas);
        if (m->p->ii) { int32_t q = m->queda; mcpu_corre(&m->c30, q); int32_t n = m->c30.hechos; if (m->c30.parado || m->c30.doble_fallo) n = q; m->resto += (uint32_t)n; m->t += m->resto / mas; m->resto %= mas; m->queda = 0; }
        while (m->queda > 0 && !m->espera) {
            uint32_t d = (c->pc & 0xFFFFFF) - m->sony; if (d < 0x2000 && m->sony) for (uint32_t i = 0; i < 5; i++) if (d == m->sony_e[i]) { c->pc = 0xF40000 + i * 4; break; }      /* una entrada del controlador de la ROM: el nuestro */
            int n = m68k_paso(c); if (c->ir >> 12 == 0xA) { m->ras.trap[m->ras.i_tr] = c->ir; m->ras.i_tr = (uint8_t)((m->ras.i_tr + 1) % 48); }
            m->resto += (uint32_t)n; m->queda -= n; m->paso++;
            if (m->factor == 1) { m->t += (uint32_t)n; m->resto = 0; } else { m->t += m->resto / m->factor; m->resto %= m->factor; }
        }
        if (m->espera) { *faltan = fin > m->t ? (uint32_t)((fin - m->t) * 1000000u / MAC_HZ) : 0; return 1; }
    }
    return 0;
}
void mac_raton(struct mac_maq *m, int x, int y, int boton)
{
    if (x >= 0) { if (x > (int)m->w - 1) x = (int)m->w - 1; if (y > (int)m->h - 1) y = (int)m->h - 1; if (y < 0) y = 0; if (x != m->mx || y != m->my) { m->mx = x; m->my = y; m->m_hay = 1; } }
    m->boton = (uint8_t)(boton != 0); if (m->adb.boton != m->boton) { m->adb.boton = m->boton; }
}
void mac_imagen(const struct mac_maq *m, uint32_t *px)
{
    if (m->p->ii) { mai_imagen(m, px); return; }
    const struct mac_via *v = &m->v; uint32_t b = m->ram_n - ((v->ora & 0x40) || !(v->ddra & 0x40) ? 0x5900u : 0xD900u); const uint8_t *p = m->ram + b;
    for (uint32_t y = 0; y < MAC_H; y++) for (uint32_t x = 0; x < MAC_W; x += 8, p++) for (uint32_t i = 0; i < 8; i++) *px++ = *p >> (7 - i) & 1 ? 0x000000 : 0xFFFFFF;
}
static uint32_t sale(char *o, uint32_t cap, uint32_t n, const char *s) { while (*s && n + 1 < cap) o[n++] = *s++; o[n] = 0; return n; }
static uint32_t sale_x(char *o, uint32_t cap, uint32_t n, const char *s, uint32_t v, int d) { char t[12]; n = sale(o, cap, n, s); for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[v >> (4 * (d - 1 - i)) & 15]; t[d] = 0; return sale(o, cap, n, t); }
uint32_t mac_rastro_di(const struct mac_maq *m, char *o, uint32_t cap, uint32_t n)
{
    const struct mac_rastro *r = &m->ras; int d = m->p->ii ? 8 : 6; const uint16_t *tr = m->p->ii ? m->c30.trap : r->trap; uint32_t it = m->p->ii ? m->c30.i_tr : r->i_tr;
    n = sale(o, cap, n, "Por donde iba, linea a linea:"); for (uint32_t k = 0; k < 48; k++) n = sale_x(o, cap, n, k % 12 ? " " : "\n  ", r->pc[(r->i_pc + k) % 48], d);
    n = sale(o, cap, n, "\nLlamadas al sistema:"); for (uint32_t k = 0; k < 48; k++) if (tr[(it + k) % 48]) n = sale_x(o, cap, n, " ", tr[(it + k) % 48], 4);
    n = sale(o, cap, n, "\nAparatos (PC, direccion, dato, veces):\n"); for (uint32_t k = 0, j = 0; k < 48; k++) { uint32_t i = (r->i_io + k) % 48; if (!r->io[i].n) continue; n = sale_x(o, cap, n, "  ", r->io[i].pc, d); n = sale_x(o, cap, n, r->io[i].esc ? " >" : " <", r->io[i].dir, d); n = sale_x(o, cap, n, " ", r->io[i].val, r->io[i].val > 0xFFFF ? 8 : r->io[i].val > 255 ? 4 : 2); if (r->io[i].n > 1) n = sale_x(o, cap, n, " x", r->io[i].n, 5); n = sale(o, cap, n, ++j % 4 ? "" : "\n"); }
    return sale(o, cap, n, "\n");
}
uint32_t mac_informe(const struct mac_maq *m, char *o, uint32_t cap)
{
    if (m->p->ii) return mac_rastro_di(m, o, cap, mai_informe(m, o, cap));
    const struct m68k *c = &m->c; uint32_t n = sale(o, cap, 0, m->p->largo); struct mac_maq *q = (struct mac_maq *)(uintptr_t)m;
    n = sale_x(o, cap, n, "  ROM ", mac_l32(q, 0x400000), 8); n = sale_x(o, cap, n, "\nPC ", c->pc, 6); n = sale_x(o, cap, n, " SR ", c->sr, 4); n = sale_x(o, cap, n, " ultima ", c->ir, 4); n = sale(o, cap, n, c->doble_fallo ? " PARADO POR DOS FALLOS" : c->parado ? " en espera" : ""); n = sale(o, cap, n, m->cubre ? " ROM en el cero" : "");
    for (int i = 0; i < 8; i++) n = sale_x(o, cap, n, i ? " " : "\nD ", c->d[i], 8);
    for (int i = 0; i < 8; i++) n = sale_x(o, cap, n, i ? " " : "\nA ", c->a[i], 8);
    n = sale_x(o, cap, n, "\nPila", 0, 0); for (uint32_t i = 0; i < 12; i++) { uint32_t a = (c->a[7] + i * 2) & 0xFFFFFE; n = sale_x(o, cap, n, " ", a < 0x500000 ? mac_l16(q, a) : 0, 4); }
    n = sale_x(o, cap, n, "\nCodigo", 0, 0); for (uint32_t i = 0; i < 8; i++) { uint32_t a = (c->pc - 8 + i * 2) & 0xFFFFFE; n = sale_x(o, cap, n, i == 4 ? " >" : " ", a < 0x500000 ? mac_l16(q, a) : 0, 4); }
    n = sale_x(o, cap, n, "\nVIA A ", m->v.ora, 2); n = sale_x(o, cap, n, "/", m->v.ddra, 2); n = sale_x(o, cap, n, " B ", m->v.orb, 2); n = sale_x(o, cap, n, "/", m->v.ddrb, 2); n = sale_x(o, cap, n, " ACR ", m->v.acr, 2); n = sale_x(o, cap, n, " IFR ", m->v.ifr, 2); n = sale_x(o, cap, n, " IER ", m->v.ier, 2);
    n = sale_x(o, cap, n, "\nDiscos: controlador ", m->sony, 5); n = sale_x(o, cap, n, " unidades ", m->vars, 6); n = sale_x(o, cap, n, " ultima orden ", m->a_ult, 4); n = sale_x(o, cap, n, " hechas ", m->lineas_a, 6);
    if (!m->cubre) { n = sale_x(o, cap, n, "\nError ", mac_l16(q, 0xAF0), 4); n = sale_x(o, cap, n, " Ticks ", mac_l32(q, 0x16A), 8); n = sale_x(o, cap, n, " sistema ", mac_l16(q, 0x15A), 4); }
    n = sale_x(o, cap, n, "\nADB ", m->adb.est, 1); n = sale_x(o, cap, n, " orden ", m->adb.cmd, 2); n = sale_x(o, cap, n, "  Teclado ", m->kb_cmd, 2); n = sale_x(o, cap, n, "  Cuadros ", m->cuadros, 8);
    return mac_rastro_di(m, o, cap, sale(o, cap, n, "\n"));
}
