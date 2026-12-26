/* SOMA_1202_PC_MAQUINA: el ordenador de SOMA PC (ver pc_maq.h) */
#include "pc_maq.h"
#include "pc_letra.h"

/* las velocidades son las de la epoca: unas 0,33 MIPS un 8086 a 4,77 MHz; el resto, cuando llegue su fase, se ajusta midiendo */
const struct pc_perfil PC_PERFILES[PCP_N] = {
    { "classic", "SOMA PC Classic", "8086 a 4,77 MHz", PCN_186, 640, 330, 1 },
    { "vga", "SOMA PC VGA", "386 a 33 MHz", PCN_386, 4096, 6000, 0 },
    { "gold", "SOMA PC Gold", "486 DX2 a 66 MHz", PCN_486, 16384, 30000, 0 },
    { "turbo", "SOMA PC Turbo", "Pentium a 133 MHz", PCN_586, 32768, 90000, 0 },
};

#define PZ(p, v, n) do { uint8_t *z_ = (uint8_t *)(p); for (uint32_t i_ = 0; i_ < (uint32_t)(n); i_++) z_[i_] = (uint8_t)(v); } while (0)

/* ---------------------------------------------------------------- el tiempo */
/* tics de k instrucciones, con lo que sobra */
static uint64_t tics_de(const struct pc_maq *m, uint64_t k, uint64_t *resto)
{
    uint64_t v = k * PC_HZ + m->t_resto, d = (uint64_t)m->ipms * 1000u;
    if (resto) *resto = v % d;
    return v / d;
}
uint64_t pcm_ahora(const struct pc_maq *m)
{
    if (!m->tramo) return m->t;
    int32_t h = m->tramo - (m->c.quedan > 0 ? m->c.quedan : 0);
    return m->t + tics_de(m, (uint64_t)(uint32_t)h, 0);
}
/* de un dia (desde 1970) a la fecha: cuentas del calendario gregoriano */
void pcm_fecha(const struct pc_maq *m, int *y, int *mo, int *d, int *h, int *mi, int *s, int *ds)
{
    int64_t t = m->hora0 + (int64_t)(pcm_ahora(m) / PC_HZ);
    if (t < 0) t = 0;
    int64_t dia = t / 86400; int r = (int)(t % 86400);
    *h = r / 3600; *mi = r / 60 % 60; *s = r % 60; *ds = (int)((dia + 4) % 7);
    int64_t z = dia + 719468, era = z / 146097; int doe = (int)(z - era * 146097);
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1; *mo = mp < 10 ? mp + 3 : mp - 9; *y = (int)(yoe + era * 400) + (*mo <= 2);
}
uint8_t pcm_bcd(int v) { return (uint8_t)((v / 10 % 10) << 4 | v % 10); }

/* ---------------------------------------------------------------- 8259: los dos controladores de interrupciones */
static int pic_toca(const struct pc_pic *p)          /* la de mas prioridad que puede entrar, o -1 */
{
    uint8_t q = (uint8_t)(p->irr & ~p->imr);
    for (int i = 0; i < 8; i++) { if (p->isr >> i & 1) return -1; if (q >> i & 1) return i; }
    return -1;
}
static void pic_mira(struct pc_maq *m)
{
    if (pic_toca(&m->pic[1]) >= 0) m->pic[0].irr |= 4; else m->pic[0].irr &= (uint8_t)~4;
    m->c.intr = pic_toca(&m->pic[0]) >= 0;
}
void pcm_irq(struct pc_maq *m, int n)
{
    if (n >= 8) m->pic[1].irr |= (uint8_t)(1 << (n - 8)); else m->pic[0].irr |= (uint8_t)(1 << n);
    pic_mira(m);
}
static int pic_da(struct pc_pic *p)
{
    int i = pic_toca(p);
    if (i < 0) return -1;
    p->irr &= (uint8_t)~(1 << i);
    if (!(p->icw4 & 2)) p->isr |= (uint8_t)(1 << i);
    return i;
}
static int pic_acepta(void *x)
{
    struct pc_maq *m = (struct pc_maq *)x;
    int i = pic_da(&m->pic[0]), v = -1;
    if (i == 2) { int j = pic_da(&m->pic[1]); if (j >= 0) v = m->pic[1].base + j; }
    else if (i >= 0) v = m->pic[0].base + i;
    pic_mira(m);
    return v;
}
static void pic_e(struct pc_maq *m, struct pc_pic *p, int a, uint8_t v)
{
    if (!a) {
        if (v & 0x10) { p->init = 1; p->icw = v; p->imr = p->isr = p->irr = 0; p->icw4 = 0; p->lee_isr = 0; }
        else if (v & 8) { if (v & 2) p->lee_isr = v & 1; }
        else if (v & 0x20) {                          /* fin de interrupcion: la que dice, o la de mas prioridad */
            if (v & 0x40) p->isr &= (uint8_t)~(1 << (v & 7));
            else p->isr &= (uint8_t)(p->isr - 1);
        }
    } else if (p->init == 1) { p->base = v & 0xF8; p->init = (p->icw & 2) ? ((p->icw & 1) ? 3 : 0) : 2; }
    else if (p->init == 2) p->init = (p->icw & 1) ? 3 : 0;
    else if (p->init == 3) { p->icw4 = v; p->init = 0; }
    else p->imr = v;
    pic_mira(m);
}

/* ---------------------------------------------------------------- 8253: el temporizador */
static uint32_t pit_cuenta(const struct pc_maq *m, const struct pc_pit *p)
{
    uint32_t n = p->carga ? p->carga : 65536;
    if (!p->en_marcha) return n;
    uint64_t e = pcm_ahora(m) - p->t0;
    if (p->modo == 3) return n - (uint32_t)(e * 2 % n);
    if (p->modo == 2) return n - (uint32_t)(e % n);
    return (uint32_t)(n - e) & 0xFFFF;
}
static int pit_sale(const struct pc_maq *m, const struct pc_pit *p)
{
    uint32_t n = p->carga ? p->carga : 65536;
    if (!p->en_marcha) return p->modo != 0;
    uint64_t e = pcm_ahora(m) - p->t0;
    if (p->modo == 3) return e % n < (n + 1) / 2;
    if (p->modo == 2) return e % n != n - 1;
    return e >= n;
}
static void pit_arranca(struct pc_maq *m, int k)
{
    struct pc_pit *p = &m->pit[k];
    p->t0 = pcm_ahora(m); p->en_marcha = 1;
    if (!k) { m->irq0_t = p->t0 + (p->carga ? p->carga : 65536); m->c.pide_salir = 1; }
}
static void pit_e(struct pc_maq *m, int a, uint8_t v)
{
    if (a == 3) {
        int k = v >> 6;
        if (k == 3) return;                           /* lectura de estado del 8254: no hace falta */
        struct pc_pit *p = &m->pit[k];
        if (!(v & 0x30)) { if (!p->hay_p) { p->pestillo = (uint16_t)pit_cuenta(m, p); p->hay_p = 1; p->fase_l = 0; } return; }
        p->acceso = (v >> 4) & 3; p->modo = (v >> 1) & 7; if (p->modo > 5) p->modo &= 3;
        p->fase_l = p->fase_e = p->hay_p = p->en_marcha = 0;
        if (!k) m->irq0_t = 0;
        return;
    }
    struct pc_pit *p = &m->pit[a];
    if (p->acceso == 1) p->carga = v;
    else if (p->acceso == 2) p->carga = (uint32_t)v << 8;
    else if (!p->fase_e) { p->bajo = v; p->fase_e = 1; return; }
    else { p->carga = (uint32_t)v << 8 | p->bajo; p->fase_e = 0; }
    pit_arranca(m, a);
}
static uint8_t pit_l(struct pc_maq *m, int a)
{
    if (a == 3) return 0xFF;
    struct pc_pit *p = &m->pit[a];
    uint32_t v = p->hay_p ? p->pestillo : pit_cuenta(m, p);
    if (p->acceso == 1) { p->hay_p = 0; return (uint8_t)v; }
    if (p->acceso == 2) { p->hay_p = 0; return (uint8_t)(v >> 8); }
    p->fase_l ^= 1;
    if (p->fase_l) return (uint8_t)v;
    p->hay_p = 0;
    return (uint8_t)(v >> 8);
}

/* ---------------------------------------------------------------- 8042 y el teclado */
static void a20(struct pc_maq *m, int on)
{
    if (m->perfil->nivel < PCN_286) return;
    uint32_t v = on ? 0xFFFFFFFFu : 0xFFEFFFFFu;
    if (m->c.a20 != v) { m->c.a20 = v; pcc_tlb_vacia(&m->c); }
    m->p92 = (uint8_t)((m->p92 & ~2) | (on ? 2 : 0));
}
static void kb_mete(struct pc_maq *m, uint8_t v)
{
    if (m->kq_n < PC_KBQ) m->kq[(m->kq_i + m->kq_n++) % PC_KBQ] = v;
}
/* pasa al 8042 lo siguiente que manda el teclado, si ya se leyo lo anterior; un byte cada milisegundo, como el cable */
static void kb_pasa(struct pc_maq *m)
{
    if (m->k_lleno || !m->kq_n || (m->k_cfg & 0x10) || pcm_ahora(m) < m->k_t) return;
    m->k_dato = m->kq[m->kq_i]; m->kq_i = (m->kq_i + 1) % PC_KBQ; m->kq_n--;
    m->k_lleno = 1;
    if (m->k_cfg & 1) pcm_irq(m, 1);
}
void pcm_tecla(struct pc_maq *m, uint8_t cod, int ext, int abajo)
{
    cod &= 0x7F;
    if (!cod || m->kq_n + 2 > PC_KBQ) return;
    if (ext) kb_mete(m, 0xE0);
    else if (abajo) m->puls[cod >> 3] |= (uint8_t)(1 << (cod & 7)); else m->puls[cod >> 3] &= (uint8_t)~(1 << (cod & 7));
    kb_mete(m, (uint8_t)(cod | (abajo ? 0 : 0x80)));
    m->c.pide_salir = 1;
}
void pcm_suelta_todo(struct pc_maq *m)
{
    for (int i = 1; i < 128; i++) if (m->puls[i >> 3] >> (i & 7) & 1) pcm_tecla(m, (uint8_t)i, 0, 0);
}
static void kbc_da(struct pc_maq *m, uint8_t v) { m->k_dato = v; m->k_lleno = 1; }
static uint8_t kb_l(struct pc_maq *m)
{
    if (m->k_lleno) { m->k_lleno = 0; m->k_t = pcm_ahora(m) + PC_HZ / 1000; m->pic[0].irr &= (uint8_t)~2; pic_mira(m); }
    return m->k_dato;
}
static void kb_e(struct pc_maq *m, uint8_t v)
{
    if (m->k_espera) {                                /* el dato de una orden del 8042 */
        uint8_t o = m->k_espera; m->k_espera = 0;
        if (o == 0x60) m->k_cfg = v; else if (o == 0xD1) { a20(m, v & 2); if (!(v & 1)) m->c.muerto = 1; }
        else if (o == 0xD2) { kbc_da(m, v); if (m->k_cfg & 1) pcm_irq(m, 1); }
        return;
    }
    m->k_cfg &= (uint8_t)~0x10;
    if (m->k_param) { m->k_param = 0; kb_mete(m, 0xFA); return; }          /* el dato de una orden del teclado: luces, repeticion */
    switch (v) {
    case 0xED: case 0xF0: case 0xF3: m->k_param = v; kb_mete(m, 0xFA); break;
    case 0xEE: kb_mete(m, 0xEE); break;
    case 0xF2: kb_mete(m, 0xFA); kb_mete(m, 0xAB); kb_mete(m, 0x41); break;
    case 0xFF: m->kq_n = 0; kb_mete(m, 0xFA); kb_mete(m, 0xAA); break;
    default: kb_mete(m, 0xFA); break;
    }
}
static void kbc_e(struct pc_maq *m, uint8_t v)
{
    switch (v) {
    case 0x20: kbc_da(m, m->k_cfg); break;
    case 0x60: case 0xD1: case 0xD2: case 0xD3: case 0xD4: m->k_espera = v; break;
    case 0xAA: kbc_da(m, 0x55); break;
    case 0xAB: case 0xA9: kbc_da(m, 0); break;
    case 0xAD: m->k_cfg |= 0x10; break;
    case 0xAE: m->k_cfg &= (uint8_t)~0x10; break;
    case 0xD0: kbc_da(m, (uint8_t)(0xDD | (m->c.a20 & 0x100000 ? 2 : 0))); break;
    case 0xDD: a20(m, 0); break;
    case 0xDF: a20(m, 1); break;
    case 0xFE: m->c.muerto = 1; break;                /* reiniciar */
    default: break;
    }
}

/* ---------------------------------------------------------------- CMOS */
static uint8_t cmos_l(struct pc_maq *m)
{
    int y, mo, d, h, mi, s, ds; uint8_t i = m->cmos_i & 127;
    if (i < 10 || i == 0x32) {
        pcm_fecha(m, &y, &mo, &d, &h, &mi, &s, &ds);
        switch (i) {
        case 0: return pcm_bcd(s); case 2: return pcm_bcd(mi); case 4: return pcm_bcd(h); case 6: return (uint8_t)(ds + 1);
        case 7: return pcm_bcd(d); case 8: return pcm_bcd(mo); case 9: return pcm_bcd(y % 100); case 0x32: return pcm_bcd(y / 100);
        default: break;
        }
    }
    if (i == 0x0C) { uint8_t v = m->cmos[i]; m->cmos[i] = 0; return v; }
    return m->cmos[i];
}

/* ---------------------------------------------------------------- pantalla: los registros (los modos graficos, en la fase 2) */
/* 3DAh: el barrido, a 70 cuadros por segundo y 449 lineas */
static uint8_t vga_estado(struct pc_maq *m)
{
    uint64_t t = pcm_ahora(m) * 1000000u / PC_HZ;
    uint32_t en = (uint32_t)(t % 14268), li = en * 449u / 14268u, h = (en * 449u % 14268u) * 100u / 14268u;
    m->attr_ff = 0;
    return (uint8_t)((li >= 400 || h >= 80 ? 1 : 0) | (li >= 412 && li < 414 ? 8 : 0));
}
static uint8_t vga_l(struct pc_maq *m, uint32_t p)
{
    switch (p) {
    case 0x3C0: return m->attr_i;
    case 0x3C1: return m->attr[m->attr_i & 31];
    case 0x3C2: return 0x10;
    case 0x3C4: return m->seq_i;
    case 0x3C5: return m->seq[m->seq_i & 7];
    case 0x3C6: return 0xFF;
    case 0x3C7: return 0;
    case 0x3C8: return m->dac_i;
    case 0x3C9: { uint32_t k = m->dac_l * 3u + m->dac_c; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_l++; } return m->dac[k % 768u]; }
    case 0x3CC: return m->misc;
    case 0x3CE: return m->gc_i;
    case 0x3CF: return m->gc[m->gc_i & 15];
    case 0x3D4: return m->crtc_i;
    case 0x3D5: return m->crtc[m->crtc_i & 31];
    case 0x3DA: return vga_estado(m);
    default: return 0xFF;
    }
}
static void vga_e(struct pc_maq *m, uint32_t p, uint8_t v)
{
    switch (p) {
    case 0x3C0: if (!m->attr_ff) m->attr_i = v; else m->attr[m->attr_i & 31] = v; m->attr_ff ^= 1; break;
    case 0x3C2: m->misc = v; break;
    case 0x3C4: m->seq_i = v; break;
    case 0x3C5: m->seq[m->seq_i & 7] = v; break;
    case 0x3C7: m->dac_l = v; m->dac_c = 0; break;
    case 0x3C8: m->dac_i = v; m->dac_c = 0; break;
    case 0x3C9: m->dac[m->dac_i * 3u + m->dac_c] = v & 63; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_i++; } break;
    case 0x3CE: m->gc_i = v; break;
    case 0x3CF: m->gc[m->gc_i & 15] = v; break;
    case 0x3D4: m->crtc_i = v; break;
    case 0x3D5: m->crtc[m->crtc_i & 31] = v; break;
    default: break;
    }
}

/* ---------------------------------------------------------------- puertos */
static uint8_t in8(struct pc_maq *m, uint32_t p)
{
    int at = m->perfil->nivel >= PCN_286;
    if (p >= 0x3C0 && p <= 0x3DF) return vga_l(m, p);
    if (p < 0x20 || (p >= 0x80 && p < 0x90) || (p >= 0xC0 && p < 0xE0)) return 0;     /* DMA: con el sonido (fase 2) */
    switch (p) {
    case 0x20: case 0xA0: { if (p == 0xA0 && !at) break; const struct pc_pic *q = &m->pic[p == 0xA0]; return q->lee_isr ? q->isr : q->irr; }
    case 0x21: return m->pic[0].imr;
    case 0xA1: if (!at) break; return m->pic[1].imr;
    case 0x40: case 0x41: case 0x42: case 0x43: return pit_l(m, (int)(p & 3));
    case 0x60: return kb_l(m);
    case 0x61: { uint64_t t = pcm_ahora(m); return (uint8_t)((m->p61 & 0x0F) | ((t / 18) & 1) << 4 | (pit_sale(m, &m->pit[2]) ? 0x20 : 0)); }
    case 0x62: if (at) break; return (uint8_t)((m->p61 & 8) ? 2 : 0xC);               /* los interruptores del XT: 80 columnas, un disquete */
    case 0x64: if (!at) break; return (uint8_t)((m->k_lleno ? 1 : 0) | 0x14);
    case 0x71: if (!at) break; return cmos_l(m);
    case 0x92: if (!at) break; return m->p92;
    default: break;
    }
    m->puerto_raro = p;
    return 0xFF;
}
static void out8(struct pc_maq *m, uint32_t p, uint8_t v)
{
    int at = m->perfil->nivel >= PCN_286;
    if (p >= 0x3C0 && p <= 0x3DF) { vga_e(m, p, v); return; }
    switch (p) {
    case 0x20: case 0x21: pic_e(m, &m->pic[0], (int)(p & 1), v); break;
    case 0xA0: case 0xA1: if (at) pic_e(m, &m->pic[1], (int)(p & 1), v); break;
    case 0x40: case 0x41: case 0x42: case 0x43: pit_e(m, (int)(p & 3), v); break;
    case 0x60: if (at) kb_e(m, v); break;
    case 0x61:
        if (!at && (v & 0x80)) { m->k_lleno = 0; m->k_t = pcm_ahora(m) + PC_HZ / 1000; }   /* el XT confirma la tecla con el bit 7 */
        m->p61 = v; break;
    case 0x64: if (at) kbc_e(m, v); break;
    case 0x70: m->cmos_i = v; break;
    case 0x71: if (at && (m->cmos_i & 127) > 9) m->cmos[m->cmos_i & 127] = v; break;
    case 0x92: if (at) { a20(m, v & 2); if (v & 1) m->c.muerto = 1; } break;
    default: break;
    }
}
static uint32_t entra(void *x, uint16_t p, int n)
{
    uint32_t v = 0;
    for (int i = 0; i < n; i++) v |= (uint32_t)in8((struct pc_maq *)x, (uint16_t)(p + i)) << (8 * i);
    return v;
}
static void sale(void *x, uint16_t p, uint32_t v, int n)
{
    for (int i = 0; i < n; i++) out8((struct pc_maq *)x, (uint16_t)(p + i), (uint8_t)(v >> (8 * i)));
}

/* ---------------------------------------------------------------- memoria */
static uint8_t *pagina(void *x, uint32_t f, int escribe)
{
    struct pc_maq *m = (struct pc_maq *)x;
    if (f < 0xA0000u) return f + 4096u <= m->ram_n ? m->ram + f : 0;
    if (f < 0x100000u) {
        if (f >= 0xF0000u) return escribe ? 0 : m->rom + (f - 0xF0000u);
        if (f >= 0xB8000u && f < 0xC0000u) return m->vram + (f - 0xB8000u);
        return 0;
    }
    return f <= m->ram_n && m->ram_n - f >= 4096u ? m->ram + f : 0;
}
static uint8_t mem_l(void *x, uint32_t f) { (void)x; (void)f; return 0xFF; }
static void mem_e(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }

/* ---------------------------------------------------------------- encender y correr */
static const uint8_t PALETA[16][3] = { { 0, 0, 0 }, { 0, 0, 42 }, { 0, 42, 0 }, { 0, 42, 42 }, { 42, 0, 0 }, { 42, 0, 42 }, { 42, 21, 0 }, { 42, 42, 42 },
    { 21, 21, 21 }, { 21, 21, 63 }, { 21, 63, 21 }, { 21, 63, 63 }, { 63, 21, 21 }, { 63, 21, 63 }, { 63, 63, 21 }, { 63, 63, 63 } };
void pcm_modo_texto(struct pc_maq *m, int modo)
{
    m->modo = (uint8_t)modo;
    PZ(m->crtc, 0, sizeof m->crtc);
    m->crtc[1] = modo < 2 ? 39 : 79; m->crtc[9] = 0x4F; m->crtc[10] = 13; m->crtc[11] = 14;
    for (int i = 0; i < 16; i++) { m->attr[i] = (uint8_t)i; for (int k = 0; k < 3; k++) m->dac[i * 3 + k] = PALETA[i][k]; }
    m->attr[16] = 0x0C;                               /* el bit 7 del atributo, parpadeo */
    for (uint32_t i = 0; i < sizeof m->vram; i += 2) { m->vram[i] = ' '; m->vram[i + 1] = 7; }
}
void pcm_reinicia(struct pc_maq *m)
{
    m->t = m->t_resto = 0; m->tramo = 0; m->alarma = 0; m->irq0_t = 0;
    PZ(m->pic, 0, sizeof m->pic); PZ(m->pit, 0, sizeof m->pit);
    m->pic[0].imr = m->pic[1].imr = 0xFF;
    m->p61 = 0; m->p92 = 0; m->cmos_i = 0; PZ(m->cmos, 0, sizeof m->cmos);
    m->kq_n = m->kq_i = 0; m->k_lleno = m->k_espera = m->k_param = 0; m->k_cfg = 1; m->k_t = 0; PZ(m->puls, 0, sizeof m->puls);
    if (m->red) (void)m->red(m->ctx, m, 0xFF);        /* SOMA_1205_PC_COMPARTIDA: S.COM se ha ido con lo demas */
    m->esperando = 0; m->post = 0; m->vacias = 0; m->vacia_t = 0; m->d_err = 0; m->attr_ff = 0;
    pcm_modo_texto(m, 3);
    struct pcc *c = &m->c;
    c->ctx = m; c->pagina = pagina; c->lee = mem_l; c->esc = mem_e; c->ent = entra; c->sal = sale; c->acepta = pic_acepta; c->servicio = pcb_servicio;
    c->hechas = 0; c->quedan = 0;
    pcc_reinicia(c, m->perfil->nivel);
    a20(m, 1);                                        /* como la dejan casi todas las BIOS */
}
void pcm_enciende(struct pc_maq *m, const struct pc_perfil *p, uint8_t *ram, uint32_t ram_n)
{
    m->perfil = p; m->ram = ram; m->ram_n = p->ram_kb * 1024u < ram_n ? p->ram_kb * 1024u : ram_n;
    m->ipms = p->ipms; m->puerto_raro = 0;
    PZ(ram, 0, m->ram_n);
    pcb_rom(m);
    pcm_reinicia(m);
}
int pcm_corre(struct pc_maq *m, uint32_t us)
{
    struct pcc *c = &m->c;
    uint64_t fin = m->t + (uint64_t)us * PC_HZ / 1000000u;
    while (m->t < fin) {
        if (c->muerto) pcm_reinicia(m);               /* apagada por una falta triple o por el 8042: se reinicia, como un PC */
        if (m->irq0_t && m->t >= m->irq0_t) {
            uint32_t n = m->pit[0].carga ? m->pit[0].carga : 65536;
            pcm_irq(m, 0);
            if (m->pit[0].modo == 2 || m->pit[0].modo == 3) { m->irq0_t += n; if (m->irq0_t <= m->t) m->irq0_t = m->t + n; }
            else m->irq0_t = 0;
        }
        kb_pasa(m);
        if (m->alarma && m->t >= m->alarma) { m->alarma = 0; c->parado = 0; }
        uint64_t h = fin;                             /* hasta lo siguiente que tenga que pasar */
        if (m->irq0_t && m->irq0_t < h) h = m->irq0_t;
        if (m->alarma && m->alarma < h) h = m->alarma;
        if (m->kq_n && !m->k_lleno && !(m->k_cfg & 0x10) && m->k_t > m->t && m->k_t < h) h = m->k_t;
        if (h <= m->t) h = m->t + 1;
        if (c->parado && !(c->intr && (c->fl & PF_I))) { m->t = h; m->t_resto = 0; continue; }   /* HLT: el tiempo salta */
        uint64_t k = ((h - m->t) * m->ipms * 1000u + PC_HZ - 1) / PC_HZ;
        if (k > 1000000u) k = 1000000u;
        m->tramo = (int32_t)k;
        int n = pcc_corre(c, (int)k);
        m->tramo = 0;
        uint64_t r = 0; m->t += tics_de(m, (uint64_t)(uint32_t)n, &r); m->t_resto = r;
        if (m->esperando) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- discos */
void pcm_disco(struct pc_maq *m, int u, uint32_t total, int solo_lee)
{
    static const uint16_t G[][4] = { { 320, 40, 1, 8 }, { 360, 40, 1, 9 }, { 640, 40, 2, 8 }, { 720, 40, 2, 9 }, { 1440, 80, 2, 9 },
        { 2400, 80, 2, 15 }, { 2880, 80, 2, 18 }, { 3360, 80, 2, 21 }, { 5760, 80, 2, 36 } };
    if (u < 0 || u >= PC_UNIDADES) return;
    struct pc_disco *d = &m->d[u];
    d->total = total; d->solo_lee = (uint8_t)solo_lee; d->cambiado = 1; d->cil = d->cab = d->sec = 0;
    if (!total) return;
    if (u < 2) {
        for (uint32_t i = 0; i < sizeof G / sizeof G[0]; i++) if (total <= G[i][0]) { d->cil = G[i][1]; d->cab = G[i][2]; d->sec = G[i][3]; return; }
        d->total = 0;                                 /* no es un disquete */
        return;
    }
    uint32_t c = total / (16u * 63u);
    d->cab = 16; d->sec = 63; d->cil = (uint16_t)(c > 1024 ? 1024 : c ? c : 1); d->cambiado = 0;
}
void pcm_geometria(struct pc_disco *d, const uint8_t *s)
{
    if (s[510] != 0x55 || s[511] != 0xAA) return;
    for (int i = 0; i < 4; i++) {
        const uint8_t *p = s + 446 + 16 * i;
        uint32_t h = p[5] + 1u, k = p[6] & 63u, ini = (uint32_t)p[8] | (uint32_t)p[9] << 8 | (uint32_t)p[10] << 16 | (uint32_t)p[11] << 24;
        uint32_t c0 = (uint32_t)p[3] | (p[2] & 0xC0u) << 2;
        if (!p[4] || !k || h < 2 || h > 255 || !p[2]) continue;
        if ((c0 * h + p[1]) * k + (p[2] & 63u) - 1 != ini) continue;       /* tiene que cuadrar con donde empieza */
        uint32_t c = d->total / (h * k);
        if (!c) continue;
        d->cab = (uint16_t)h; d->sec = (uint16_t)k; d->cil = (uint16_t)(c > 1024 ? 1024 : c);
        return;
    }
}

/* ---------------------------------------------------------------- la imagen */
void pcm_imagen(struct pc_maq *m, uint32_t *px, int *pw, int *ph, uint32_t fase)
{
    int col = m->crtc[1] + 1; if (col > 80) col = 80;
    if (col < 2) col = 40;
    int doble = col <= 40, W = PC_IMG_W, H = PC_IMG_H;
    uint32_t pal[16];
    for (int i = 0; i < 16; i++) {
        const uint8_t *d = &m->dac[(m->attr[i] & 15) * 3];
        pal[i] = (uint32_t)(d[0] * 255 / 63) << 16 | (uint32_t)(d[1] * 255 / 63) << 8 | (uint32_t)(d[2] * 255 / 63);
    }
    uint32_t ini = (uint32_t)m->crtc[12] << 8 | m->crtc[13], cur = (uint32_t)m->crtc[14] << 8 | m->crtc[15];
    int c0 = m->crtc[10] & 31, c1 = m->crtc[11] & 31, hay = !(m->crtc[10] & 0x20) && c0 <= c1 && (fase & 15) < 8;
    int parp = m->attr[16] & 8;
    for (int f = 0; f < 25; f++) for (int k = 0; k < col; k++) {
        uint32_t pos = ini + (uint32_t)(f * col + k), o = pos * 2 & 0x7FFF;
        uint8_t ch = m->vram[o], at = m->vram[o + 1];
        uint32_t tinta = pal[at & 15], papel = pal[parp ? (at >> 4) & 7 : at >> 4];
        if (parp && (at & 0x80) && (fase & 31) >= 16) tinta = papel;
        for (int y = 0; y < 16; y++) {
            uint32_t b = PC_LETRA[ch][y], n = b << 1 | (ch >= 0xC0 && ch <= 0xDF ? b & 1 : 0);   /* 9 puntos de ancho: los marcos llegan al noveno */
            if (hay && pos == cur && y >= c0 && y <= c1) n = 0x1FF;
            uint32_t *q = px + (f * 16 + y) * W + k * (doble ? 18 : 9);
            for (int x = 0; x < 9; x++) {
                uint32_t v = n >> (8 - x) & 1 ? tinta : papel;
                if (doble) { q[x * 2] = v; q[x * 2 + 1] = v; } else q[x] = v;
            }
        }
    }
    *pw = W; *ph = H;
}
int pcm_texto(struct pc_maq *m, char *o, int cap)
{
    int col = m->crtc[1] + 1, n = 0; if (col > 80 || col < 2) col = 80;
    uint32_t ini = (uint32_t)m->crtc[12] << 8 | m->crtc[13];
    for (int f = 0; f < 25; f++) {
        int u = n;
        for (int k = 0; k < col && n + 2 < cap; k++) {
            uint8_t ch = m->vram[(ini + (uint32_t)(f * col + k)) * 2 & 0x7FFF];
            o[n++] = (char)(ch ? ch : ' '); if (ch && ch != ' ') u = n;
        }
        n = u; if (n + 1 < cap) o[n++] = '\n';
    }
    if (cap > 0) o[n] = 0;
    return n;
}
