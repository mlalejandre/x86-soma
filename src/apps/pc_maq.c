/* SOMA_1202_PC_MAQUINA: el ordenador de SOMA PC (ver pc_maq.h) */
#include "pc_maq.h"

/* las velocidades son las de la epoca: unas 0,33 MIPS un 8086 a 4,77 MHz; el resto, cuando llegue su fase, se ajusta midiendo */
const struct pc_perfil PC_PERFILES[PCP_N] = {
    { "classic", "SOMA PC Classic", "8086 a 4,77 MHz", PCN_186, 4773, 640, 256, 0, 330, 1 },
    { "vga", "SOMA PC VGA", "386 a 33 MHz", PCN_386, 33000, 4096, 1024, 0, 6000, 1 },
    { "gold", "SOMA PC Gold", "486 DX2 a 66 MHz", PCN_486, 66000, 16384, 2048, 0, 30000, 1 },
    { "turbo", "SOMA PC Turbo", "Pentium a 133 MHz", PCN_586, 133000, 32768, 4096, PCZ_MEM / 1024, 110000, 1 },
    { "286", "SOMA PC AT", "286 a 12 MHz", PCN_286, 12000, 2048, 256, 0, 1300, 1 },      /* SOMA_1217_PC_286_MMX */
    { "mmx", "SOMA PC MMX", "Pentium MMX a 200 MHz", PCN_586M, 200000, 65536, 4096, PCZ_MEM / 1024, 180000, 1 },
};

static const struct pc_perfil OTROS[] = {                      /* SOMA_1277 */
    { "classic", "SOMA PC Classic", "8086 a 8 MHz", PCN_186, 8000, 640, 256, 0, 750, 1 },
    { "vga", "SOMA PC VGA", "386 a 16 MHz", PCN_386, 16000, 4096, 1024, 0, 2700, 1 },
    { "gold", "SOMA PC Gold", "486 DX a 50 MHz", PCN_486, 50000, 16384, 2048, 0, 20000, 1 },
    { "turbo", "SOMA PC Turbo", "Pentium a 75 MHz", PCN_586, 75000, 32768, 4096, PCZ_MEM / 1024, 60000, 1 },
    { "286", "SOMA PC AT", "286 a 8 MHz", PCN_286, 8000, 2048, 256, 0, 750, 1 },
};
const struct pc_perfil *pcm_perfil(uint32_t cual, uint32_t ipms) { return cual < sizeof OTROS / sizeof *OTROS && OTROS[cual].ipms == ipms ? &OTROS[cual] : &PC_PERFILES[cual < PCP_N ? cual : 0]; }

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
/* el contador de ciclos del Pentium: a la frecuencia de su procesador por la hora de la maquina, que es como lo miden los programas (contra el 8253) */
static uint64_t ciclos(void *x)
{
    const struct pc_maq *m = (const struct pc_maq *)x; uint64_t r = 0, t = m->t + tics_de(m, m->tramo ? (uint64_t)(uint32_t)(m->tramo - m->c.quedan) : 0, &r);
    uint64_t f = m->perfil->khz * 1000ull; return t / PC_HZ * f + t % PC_HZ * f / PC_HZ + r * (f / PC_HZ) / ((uint64_t)m->ipms * 1000u);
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
void pcm_irq_baja(struct pc_maq *m, int n) { m->pic[n >> 3].irr &= (uint8_t)~(1 << (n & 7)); pic_mira(m); }
static int pic_da(struct pc_pic *p)
{
    int i = pic_toca(p);
    if (i < 0) return -1;
    p->irr &= (uint8_t)~(1 << i);
    if (!(p->icw4 & 2)) p->isr |= (uint8_t)(1 << i);
    return i;
}
/* SOMA_1282_WINDOWS_APM: la caja negra: si un sistema se queda esperando, lo ultimo que hablo con cada aparato dice a quien espera. Los accesos seguidos iguales, uno con su cuenta.
 * No entran el reloj, los controladores de avisos ni la grafica, que no paran nunca, ni los datos de los discos */
enum { CJ_TECLADO, CJ_DISCO, CJ_CD, CJ_DISQ, CJ_SONIDO, CJ_PCI, CJ_OTROS, CJ_AVISOS, CJ_INT13, CJ_RED };
static void apunta(struct pc_maq *m, uint32_t g, uint32_t p, int que, uint32_t v)
{
    struct pc_caja *q = &m->caja[g][(m->caja_n[g] + 23) % 24];
    if (!m->caja_n[g] || q->p != p || q->que != que || (q->v != v && que) || q->n == 0xFFFF) { q = &m->caja[g][m->caja_n[g]++ % 24]; if (m->caja_n[g] >= 48) m->caja_n[g] -= 24; q->p = (uint16_t)p; q->que = (uint8_t)que; q->n = 0; }
    q->v = v; q->n++; q->ms = (uint32_t)(m->t * 1000 / PC_HZ);
}
void pcm_caja_bios(struct pc_maq *m, int red) { struct pcc *c = &m->c; apunta(m, red ? CJ_RED : CJ_INT13, c->r[PC_AX].w, 1, red ? c->r[PC_CX].w : (uint32_t)c->r[PC_CX].w << 16 | c->r[PC_DX].w); }
static void mira_puerto(struct pc_maq *m, uint32_t p, int que, uint32_t v)
{
    uint32_t g = CJ_OTROS;
    if ((p >= 0x20 && p < 0x60) || p == 0x61 || p == 0x70 || p == 0x71 || p == 0xA0 || p == 0xA1 || (p >= 0x3B0 && p <= 0x3DF) || p == 0x1CE || p == 0x1CF || p == 0x1F0 || p == 0x170) return;
    if (p == 0x60 || p == 0x64) g = CJ_TECLADO; else if ((p > 0x1F0 && p <= 0x1F7) || p == 0x3F6) g = CJ_DISCO; else if ((p > 0x170 && p <= 0x177) || p == 0x376) g = CJ_CD; else if (p >= 0x3F0 && p <= 0x3F7) g = CJ_DISQ;
    else if (p < 0x20 || (p >= 0x80 && p < 0xE0 && p != 0x92) || (p >= 0x220 && p < 0x230) || (p >= 0x330 && p < 0x332) || (p >= 0x388 && p < 0x38C)) g = CJ_SONIDO; else if (p >= 0xCF8 && p <= 0xCFF) g = CJ_PCI;
    apunta(m, g, p, que, v);
}
static int pic_acepta(void *x)
{
    struct pc_maq *m = (struct pc_maq *)x;
    int i = pic_da(&m->pic[0]), v = -1;
    if (i == 2) { int j = pic_da(&m->pic[1]); v = m->pic[1].base + (j >= 0 ? j : 7); }      /* SOMA_1234: se retiro a ultima hora: la 7 del segundo, como el de verdad */
    else if (i >= 0) v = m->pic[0].base + i;
    if (i == 1) m->k_irq++;
    if (i > 0) apunta(m, CJ_AVISOS, i == 2 ? (uint32_t)(v & 7) + 8 : (uint32_t)i, 2, 0);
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
    if (a == 2 || (a == 3 && v >> 6 == 2)) pcs_hasta(m, pcm_ahora(m));       /* SOMA_1207_PC_SONIDO: el altavoz */
    if (a == 3) {
        int k = v >> 6;
        if (k == 3) {                                 /* SOMA_1220_PC_IDE: leer de golpe la cuenta y el estado de varios (8254) */
            if (m->perfil->nivel >= PCN_286) for (int i = 0; i < 3; i++) if (v >> (i + 1) & 1) {
                struct pc_pit *p = &m->pit[i]; if (!(v & 0x20) && !p->hay_p) { p->pestillo = (uint16_t)pit_cuenta(m, p); p->hay_p = 1; p->fase_l = 0; }
                if (!(v & 0x10)) { p->estado = (uint8_t)((pit_sale(m, p) ? 0x80 : 0) | p->acceso << 4 | p->modo << 1); p->hay_e = 1; }
            }
            return;
        }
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
    struct pc_pit *p = &m->pit[a]; if (p->hay_e) { p->hay_e = 0; return p->estado; }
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
    uint32_t v = m->perfil->nivel == PCN_286 ? 0xFFFFFFu : 0xFFFFFFFFu; if (!on) v &= ~0x100000u;
    if (m->c.a20 != v) { m->c.a20 = v; pcc_tlb_vacia(&m->c); }
    m->p92 = (uint8_t)((m->p92 & ~2) | (on ? 2 : 0));
}
static void kb_mete(struct pc_maq *m, uint8_t v)
{
    if (m->kq_n < PC_KBQ) m->kq[(m->kq_i + m->kq_n++) % PC_KBQ] = v;
}
/* pasa al 8042 lo siguiente que manda el teclado, si ya se leyo lo anterior; un byte cada milisegundo, como el cable */
static void kb_atasco(struct pc_maq *m)
{
    /* SOMA_1246_PC_TECLADO: el teclado y el raton comparten un solo hueco. Si el raton se queda encendido y nadie lee lo suyo (al salir de Windows a DOS, por ejemplo), su
     * dato lo tapaba para siempre y el teclado dejaba de ir. Si hay teclas esperando, ese dato del raton se tira; y si el que espera es del teclado y su aviso se perdio, se repite */
    if (!m->k_lleno || m->kq_n == 0 || (m->k_cfg & 0x10)) return;
    uint64_t t = pcm_ahora(m) - m->k_p;
    if (m->k_aux) { if (t < PC_HZ / 50) return; m->k_lleno = m->k_aux = 0; m->ps2.qn = m->ps2.qi = 0; m->pic[1].irr &= (uint8_t)~0x10; m->k_t = 0; pic_mira(m); }
    else if (t >= PC_HZ / 10 && (m->k_cfg & 1) && !((m->pic[0].irr | m->pic[0].isr) & 2)) { m->k_p = pcm_ahora(m); pcm_irq(m, 1); }
}
static void kb_pasa(struct pc_maq *m)
{
    kb_atasco(m); if (m->k_lleno || pcm_ahora(m) < m->k_t) return;
    if (!m->kq_n || (m->k_cfg & 0x10)) {              /* SOMA_1220_PC_IDE: si el teclado no tiene nada, el raton */
        int v = m->k_cfg & 0x20 || m->perfil->nivel < PCN_286 ? -1 : pcp_saca(m); if (v < 0) return;
        m->k_dato = (uint8_t)v; m->k_lleno = 1; m->k_aux = 1; m->k_p = pcm_ahora(m); if (m->k_cfg & 2) pcm_irq(m, 12);
        return;
    }
    m->k_dato = m->kq[m->kq_i]; m->kq_i = (m->kq_i + 1) % PC_KBQ; m->kq_n--;
    m->k_lleno = 1; m->k_p = pcm_ahora(m);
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
static void kbc_da(struct pc_maq *m, uint8_t v) { m->k_dato = v; m->k_lleno = 1; m->k_aux = 0; m->k_p = pcm_ahora(m); }
static uint8_t kb_l(struct pc_maq *m)
{
    /* SOMA_1260_RATON_PILA: el raton, como mucho dos bytes por milisegundo: con ocho, Windows no daba abasto (uno de verdad manda uno) */
    if (m->k_lleno) { m->k_lleno = 0; if (m->kq_n) m->c.pide_salir = 1; m->k_t = pcm_ahora(m) + (m->k_aux ? PC_HZ / 2000 : PC_HZ / 1000); m->pic[0].irr &= (uint8_t)~2; if (m->k_aux) m->pic[1].irr &= (uint8_t)~0x10; m->k_aux = 0; if (m->ps2.qn || m->ps2.on) m->c.pide_salir = 1; pic_mira(m); }
    return m->k_dato;
}
/* SOMA_1216_PC_TECLADO: el teclado contesta enseguida (una decima de milisegundo) y se mira en cuanto toca, no al acabar el tramo: quien pregunta que
 * teclado hay espera poco, y si no le contestan se queda con otra cosa */
static void kb_e(struct pc_maq *m, uint8_t v)
{
    m->k_orden = 0; m->k_t = pcm_ahora(m) + PC_HZ / 10000; m->c.pide_salir = 1;
    if (m->k_espera) {                                /* el dato de una orden del 8042 */
        uint8_t o = m->k_espera; m->k_espera = 0;
        if (o == 0x60) { uint8_t n = (uint8_t)(v & ~m->k_cfg); m->k_cfg = v; if (m->k_lleno && !m->k_aux && (n & 1)) pcm_irq(m, 1); if (m->k_lleno && m->k_aux && (n & 2)) pcm_irq(m, 12); } else if (o == 0xD1) { a20(m, v & 2); if (!(v & 1)) m->c.muerto = 1; }
        else if (o == 0xD2) { kbc_da(m, v); if (m->k_cfg & 1) pcm_irq(m, 1); }
        else if (o == 0xD3) { kbc_da(m, v); m->k_aux = 1; if (m->k_cfg & 2) pcm_irq(m, 12); }        /* SOMA_1220_PC_IDE */
        else if (o == 0xD4) { m->k_cfg &= (uint8_t)~0x20; pcp_orden(m, v); }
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
    m->k_orden = 1; m->c.pide_salir = 1;
    switch (v) {
    case 0x20: kbc_da(m, m->k_cfg); break;
    case 0x60: case 0xD1: case 0xD2: case 0xD3: case 0xD4: m->k_espera = v; break;
    case 0xAA: kbc_da(m, 0x55); break;
    case 0xAB: case 0xA9: kbc_da(m, 0); break;
    case 0xA7: m->k_cfg |= 0x20; break;
    case 0xA8: m->k_cfg &= (uint8_t)~0x20; break;
    case 0xC0: kbc_da(m, 0xBF); break;                /* las patas de entrada: el teclado, sin llave */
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
/* SOMA_1213_PC_PENTIUM: sus tres avisos (IRQ 8): el periodico, de 2 a 8192 por segundo; el de cada segundo y la alarma. Los golpes salen de la hora de la
 * maquina, sin contador: el registro C dice lo que ha pasado desde la ultima vez que se leyo */
static uint32_t rtc_hz(const struct pc_maq *m) { uint32_t r = m->cmos[0x0A] & 15; return !r ? 0 : r < 3 ? 512u >> r : 65536u >> r; }
static uint8_t rtc_num(const struct pc_maq *m, int v) { return m->cmos[0x0B] & 4 ? (uint8_t)v : pcm_bcd(v); }
static uint8_t rtc_hora(const struct pc_maq *m, int h) { return m->cmos[0x0B] & 2 ? rtc_num(m, h) : (uint8_t)(rtc_num(m, h % 12 ? h % 12 : 12) | (h >= 12 ? 0x80 : 0)); }
static void rtc_mira(struct pc_maq *m)
{
    uint64_t t = pcm_ahora(m), s = t / PC_HZ; uint32_t hz = rtc_hz(m); uint8_t *C = &m->cmos[0x0C], B = m->cmos[0x0B];
    if (B & 0x80) { m->rtc_s = s; m->rtc_t = 0; return; }                                  /* parado: lo estan poniendo en hora */
    if (hz) { uint64_t n = s * hz + t % PC_HZ * hz / PC_HZ; if (n != m->rtc_n) { m->rtc_n = n; *C |= 0x40; } }
    if (s != m->rtc_s) {
        int y, mo, d, h, mi, se, ds; m->rtc_s = s; *C |= 0x10; pcm_fecha(m, &y, &mo, &d, &h, &mi, &se, &ds);
        const uint8_t *a = m->cmos; if ((a[1] >= 0xC0 || a[1] == rtc_num(m, se)) && (a[3] >= 0xC0 || a[3] == rtc_num(m, mi)) && ((a[5] & 0xC0) == 0xC0 || a[5] == rtc_hora(m, h))) *C |= 0x20;
    }
    if (*C & B & 0x70 && !(*C & 0x80)) { *C |= 0x80; pcm_irq(m, 8); }
    m->rtc_t = 0; if (*C & 0x80) return;                                                    /* hasta que lean el C no hay mas avisos */
    if (B & 0x30) m->rtc_t = (s + 1) * PC_HZ;
    if (B & 0x40 && hz) { uint64_t n = m->rtc_n + 1, p = n / hz * PC_HZ + (n % hz * PC_HZ + hz - 1) / hz; if (!m->rtc_t || p < m->rtc_t) m->rtc_t = p; }
}
static uint8_t cmos_l(struct pc_maq *m)
{
    int y, mo, d, h, mi, s, ds; uint8_t i = m->cmos_i & 127;
    if (i < 10 || i == 0x32) {
        pcm_fecha(m, &y, &mo, &d, &h, &mi, &s, &ds);
        switch (i) {
        case 0: return rtc_num(m, s); case 2: return rtc_num(m, mi); case 4: return rtc_hora(m, h); case 6: return (uint8_t)(ds + 1);
        case 7: return rtc_num(m, d); case 8: return rtc_num(m, mo); case 9: return rtc_num(m, y % 100); case 0x32: return pcm_bcd(y / 100);
        default: break;
        }
    }
    if (i == 0x0A) return (uint8_t)((m->cmos[i] & 0x7F) | (!(m->cmos[0x0B] & 0x80) && pcm_ahora(m) % PC_HZ >= PC_HZ - 2658 ? 0x80 : 0));    /* cambiando de segundo: los ultimos 2,2 ms */
    if (i == 0x0C) { rtc_mira(m); uint8_t v = m->cmos[i]; m->cmos[i] = 0; rtc_mira(m); m->c.pide_salir = 1; return v; }
    return m->cmos[i];
}

/* ---------------------------------------------------------------- puertos */
static uint8_t in8(struct pc_maq *m, uint32_t p)
{
    int at = m->perfil->nivel >= PCN_286;
    if (p >= 0x3C0 && p <= 0x3DF) return pcv_in(m, p);
    { int v = pcs_in(m, p); if (v >= 0) return (uint8_t)v; }      /* SOMA_1207_PC_SONIDO: DMA, AdLib y Sound Blaster */
    { int v = pcid_in(m, p, 1); if (v >= 0) return (uint8_t)(p == 0x1F0 || p == 0x170 ? m->ide_dato : (uint32_t)v); }      /* SOMA_1220_PC_IDE */
    if (p < 0x20) return 0;
    switch (p) {
    case 0x20: case 0xA0: { if (p == 0xA0 && !at) break; const struct pc_pic *q = &m->pic[p == 0xA0]; return q->lee_isr ? q->isr : q->irr; }
    case 0x21: return m->pic[0].imr;
    case 0xA1: if (!at) break; return m->pic[1].imr;
    case 0x40: case 0x41: case 0x42: case 0x43: return pit_l(m, (int)(p & 3));
    case 0x60: return kb_l(m);
    case 0x61: { uint64_t t = pcm_ahora(m); return (uint8_t)((m->p61 & 0x0F) | ((t / 18) & 1) << 4 | (pit_sale(m, &m->pit[2]) ? 0x20 : 0)); }
    case 0x62: if (at) break; return (uint8_t)((m->p61 & 8) ? 2 : 0xC);               /* los interruptores del XT: 80 columnas, un disquete */
    case 0x64: if (!at) break; return (uint8_t)((m->k_lleno ? 1 : 0) | (m->k_orden ? 8 : 0) | (m->k_lleno && m->k_aux ? 0x20 : 0) | 0x14);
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
    if (p >= 0x3C0 && p <= 0x3DF) { pcv_out(m, p, v); return; }
    if (pcs_out(m, p, v) || pcid_out(m, p, v, 1)) return;
    switch (p) {
    case 0x20: case 0x21: pic_e(m, &m->pic[0], (int)(p & 1), v); break;
    case 0xA0: case 0xA1: if (at) pic_e(m, &m->pic[1], (int)(p & 1), v); break;
    case 0x40: case 0x41: case 0x42: case 0x43: pit_e(m, (int)(p & 3), v); break;
    case 0x60: if (at) kb_e(m, v); break;
    case 0x61:
        if (!at && (v & 0x80)) { m->k_lleno = 0; m->k_t = pcm_ahora(m) + PC_HZ / 1000; }   /* el XT confirma la tecla con el bit 7 */
        pcs_hasta(m, pcm_ahora(m)); m->pitido_t = 0;
        if ((v & 1) && !(m->p61 & 1) && m->pit[2].modo) m->pit[2].t0 = pcm_ahora(m);
        m->p61 = v; break;
    case 0x64: if (at) kbc_e(m, v); break;
    case 0x70: m->cmos_i = v; break;
    case 0x71: { uint8_t i = m->cmos_i & 127; if (!at || i == 0x0C || i == 0x0D || (i < 10 && i != 1 && i != 3 && i != 5)) break;
        if (i == 0x0A || i == 0x0B) rtc_mira(m);
        m->cmos[i] = v; if (i < 0x0C) { rtc_mira(m); m->c.pide_salir = 1; } break; }
    case 0x92: if (at) { a20(m, v & 2); if (v & 1) m->c.muerto = 1; } break;
    default: break;
    }
}
/* un acceso al bus ISA tarda un microsegundo por muy rapido que sea el procesador: de eso viven las esperas de la AdLib y de los juegos */
static void bus(struct pc_maq *m, int n) { m->c.quedan -= (int)(m->ipms / 1000u) * n; }
static uint32_t entra2(void *x, uint16_t p, int n)
{
    uint32_t v = 0; bus((struct pc_maq *)x, n);
    if ((p == 0x1CE || p == 0x1CF) && n >= 2 && pcg_hay((struct pc_maq *)x)) return pcg_in((struct pc_maq *)x, p);     /* SOMA_1214_PC_SVGA */
    if (p >= 0xCF8 && p <= 0xCFF && pcz_pci_in((struct pc_maq *)x, p, n, &v)) return v;      /* SOMA_1221_PC_VOODOO: el bus PCI */
    if ((p == 0x1F0 || p == 0x170) && n >= 2 && pcid_in((struct pc_maq *)x, p, n) >= 0) return ((struct pc_maq *)x)->ide_dato;      /* SOMA_1220_PC_IDE */
    for (int i = 0; i < n; i++) v |= (uint32_t)in8((struct pc_maq *)x, (uint16_t)(p + i)) << (8 * i);
    return v;
}
static uint32_t entra(void *x, uint16_t p, int n) { uint32_t v = entra2(x, p, n); mira_puerto((struct pc_maq *)x, p, 0, v); return v; }
static void sale(void *x, uint16_t p, uint32_t v, int n)
{
    bus((struct pc_maq *)x, n); mira_puerto((struct pc_maq *)x, p, 1, v);
    if ((p == 0x1CE || p == 0x1CF) && n >= 2 && pcg_hay((struct pc_maq *)x)) { pcg_out((struct pc_maq *)x, p, v & 0xFFFF); return; }
    if (p >= 0xCF8 && p <= 0xCFF && pcz_pci_out((struct pc_maq *)x, p, v, n)) return;
    if ((p == 0x1F0 || p == 0x170) && n >= 2 && pcid_out((struct pc_maq *)x, p, v, n)) return;
    for (int i = 0; i < n; i++) out8((struct pc_maq *)x, (uint16_t)(p + i), (uint8_t)(v >> (8 * i)));
}

/* ---------------------------------------------------------------- memoria */
static uint8_t *pagina(void *x, uint32_t f, int escribe)
{
    struct pc_maq *m = (struct pc_maq *)x;
    if (f < 0xA0000u) return f + 4096u <= m->ram_n ? m->ram + f : 0;
    if (f < 0x100000u) {
        if (f >= 0xF0000u) return escribe ? 0 : m->rom + (f - 0xF0000u);
        return f < 0xC0000u ? pcv_pagina(m, f) : 0;
    }
    if (f - pcir_lfb(m) < m->vga_n && pcg_hay(m)) return pcir_lineal(m, f);      /* SOMA_1245_PC_CIRRUS */
    return f <= m->ram_n && m->ram_n - f >= 4096u ? m->ram + f : 0;
}
static uint8_t mem_l(void *x, uint32_t f) { struct pc_maq *m = (struct pc_maq *)x; if (f - m->c.ancho_ini < m->c.ancho_n) return (uint8_t)pcz_lee(m, f, 1); uint8_t v; if (f >= 0x100000u && pcir_bus_l(m, f, &v)) return v; return f >= 0xA0000u && f < 0xC0000u ? pcv_lee((struct pc_maq *)x, f) : 0xFF; }
static void mem_e(void *x, uint32_t f, uint8_t v) { if (f >= 0xA0000u && f < 0xC0000u) pcv_esc((struct pc_maq *)x, f, v); else if (f >= 0x100000u) (void)pcir_bus_e((struct pc_maq *)x, f, v); }

/* ---------------------------------------------------------------- encender y correr */
void pcm_reinicia(struct pc_maq *m)
{
    m->hora0 += (int64_t)(m->t / PC_HZ);              /* SOMA_1267_PUNTERO: al reiniciar, el reloj sigue donde iba; antes volvia a la hora de encender */
    m->t = m->t_resto = 0; m->tramo = 0; m->alarma = 0; m->irq0_t = 0; m->sit_t = 0; PZ(m->caja_n, 0, sizeof m->caja_n); m->puerto_raro = 0;
    PZ(m->pic, 0, sizeof m->pic); PZ(m->pit, 0, sizeof m->pit);
    m->pic[0].imr = m->pic[1].imr = 0xFF;
    m->p61 = 0; m->p92 = 0; m->cmos_i = 0; PZ(m->cmos, 0, sizeof m->cmos); m->rtc_n = m->rtc_s = m->rtc_t = 0;
    m->kq_n = m->kq_i = 0; m->k_lleno = m->k_espera = m->k_param = m->k_orden = 0; m->k_irq = 0; m->k_cfg = 0x45; m->k_t = 0; PZ(m->puls, 0, sizeof m->puls);
    if (m->red) (void)m->red(m->ctx, m, 0xFF);        /* SOMA_1205_PC_COMPARTIDA: S.COM se ha ido con lo demas */
    PZ(&m->sv, 0, sizeof m->sv);
    m->esperando = 0; m->post = 0; m->hecho = 0; m->apm = m->apagar = 0; __builtin_memset(&m->tor, 0, sizeof m->tor); m->vacias = m->vacia_u = m->vacia_h = m->siestas = 0; m->vacia_t = m->siesta_t = 0; m->d_err = 0; m->attr_ff = 0;
    struct pcc *c = &m->c;
    c->ctx = m; c->pagina = pagina; c->lee = mem_l; c->esc = mem_e; c->ent = entra; c->sal = sale; c->acepta = pic_acepta; c->ciclos = ciclos; c->servicio = pcb_servicio;
    c->hechas = 0; c->quedan = 0;
    pcc_reinicia(c, m->perfil->nivel); pcir_enciende(m);        /* SOMA_1245_PC_CIRRUS */
    (void)pcv_modo(m, 3, 1); pcr_reinicia(m); m->raton.puesto = 0; m->k_aux = 0; pcp_reinicia(m); m->ps2.man = 0; m->ps2.tam = 3; m->ps2.c2 = 0;
    pcs_reinicia(m); m->pitido_t = 0; pcid_reinicia(m);
    pcz_enciende(m, m->z_mem);
    a20(m, 1);                                        /* como la dejan casi todas las BIOS */
}
void pcm_enciende(struct pc_maq *m, const struct pc_perfil *p, uint8_t *ram, uint32_t ram_n)
{
    m->perfil = p; m->ram = ram; m->ram_n = p->ram_kb * 1024u < ram_n ? p->ram_kb * 1024u : ram_n;
    m->ipms = p->ipms; m->puerto_raro = 0; m->t = 0;
    m->vga = m->vga0; m->vga_n = sizeof m->vga0;      /* SOMA_1214_PC_SVGA: si dan sitio, la memoria de video va detras de la RAM */
    if (p->video_kb > 256 && ram_n >= (p->ram_kb + p->video_kb) * 1024u) { m->vga = ram + m->ram_n; m->vga_n = p->video_kb * 1024u; PZ(m->vga, 0, m->vga_n); }
    PZ(ram, 0, m->ram_n);
    pcb_rom(m);
    m->z_mem = p->vudu_kb && ram_n >= (p->ram_kb + p->video_kb + p->vudu_kb) * 1024u ? ram + (p->ram_kb + p->video_kb) * 1024u : 0;
    pcm_reinicia(m);
}
int pcm_corre(struct pc_maq *m, uint32_t us)
{
    struct pcc *c = &m->c;
    uint64_t fin = m->t + (uint64_t)us * PC_HZ / 1000000u;
    while (m->t < fin) {
        if (c->muerto) {                              /* apagada por una falta triple o por el 8042: se reinicia, como un PC */
            uint8_t v = m->cmos[0x0F]; int at = m->perfil->nivel >= PCN_286;
            if (at && (v == 5 || v == 0x0A)) {        /* SOMA_1209_PC_386: asi vuelven del modo protegido los programas del 286: solo el procesador, y sigue donde diga 0040:0067 */
                m->cmos[0x0F] = 0; if (v == 5) { pic_e(m, &m->pic[1], 0, 0x20); pic_e(m, &m->pic[0], 0, 0x20); }
                uint32_t q = c->a20; pcc_reinicia(c, m->perfil->nivel); c->a20 = q; pcc_salta_a(c, pcc_l16(c, 0x469), pcc_l16(c, 0x467));
            } else { uint64_t q = fin - m->t; pcm_reinicia(m); fin = m->t + q; }      /* SOMA_1273_REINICIO: su reloj vuelve a cero; lo que queda por correr es lo mismo */
        }
        if (m->irq0_t && m->t >= m->irq0_t) {
            uint32_t n = m->pit[0].carga ? m->pit[0].carga : 65536;
            pcm_irq(m, 0);
            if (m->pit[0].modo == 2 || m->pit[0].modo == 3) { m->irq0_t += n; if (m->irq0_t <= m->t) m->irq0_t = m->t + n; }
            else m->irq0_t = 0;
        }
        if (m->rtc_t && m->t >= m->rtc_t) rtc_mira(m);
        pcs_hasta(m, m->t);
        if (m->pitido_t && m->t >= m->pitido_t) { m->pitido_t = 0; m->p61 &= 0xFC; }
        kb_pasa(m);
        if (pcid_pasa(m)) { pcs_hasta(m, m->t); return 1; }
        if (m->alarma && m->t >= m->alarma) { m->alarma = 0; c->parado = 0; }
        uint64_t h = fin;                             /* hasta lo siguiente que tenga que pasar */
        if (m->irq0_t && m->irq0_t < h) h = m->irq0_t;
        if (m->alarma && m->alarma < h) h = m->alarma;
        if (m->rtc_t && m->rtc_t < h) h = m->rtc_t;
        if (m->kq_n && !m->k_lleno && !(m->k_cfg & 0x10) && m->k_t > m->t && m->k_t < h) h = m->k_t;
        if (!m->k_lleno && !(m->k_cfg & 0x20) && m->k_t > m->t && m->k_t < h && pcp_tiene(m)) h = m->k_t;
        if (m->pitido_t && m->pitido_t < h) h = m->pitido_t;
        { uint64_t s = pcs_proximo(m); if (s && s < h) h = s; }
        { uint64_t s = pcid_proximo(m); if (s && s < h) h = s; }
        if (h <= m->t) h = m->t + 1;
        if (c->parado && !(c->intr && (c->fl & PF_I))) { m->t = h; m->t_resto = 0; continue; }   /* HLT: el tiempo salta */
        uint64_t k = ((h - m->t) * m->ipms * 1000u + PC_HZ - 1) / PC_HZ;
        if (k > 1000000u) k = 1000000u;
        m->tramo = (int32_t)k;
        int n = pcc_corre(c, (int)k);
        m->tramo = 0;
        if (m->t >= m->sit_t) { uint32_t i = m->sit_n++ & 15; m->sit_t = m->t + PC_HZ / 16; m->sit[i].ip = pcc_eip(c); m->sit[i].cs = c->s[PC_CS].sel; m->sit[i].v86 = (c->fl & PF_VM) != 0; m->sit[i].hlt = c->parado != 0; }      /* SOMA_1282_WINDOWS_APM */
        if (c->ferr) { c->ferr = 0; pcm_irq(m, 13); }      /* SOMA_1212_PC_X87: el error del coprocesador, como en el AT */
        uint64_t r = 0; m->t += tics_de(m, (uint64_t)(uint32_t)n, &r); m->t_resto = r;
        if (m->esperando) { pcs_hasta(m, m->t); return 1; }
    }
    pcs_hasta(m, m->t);
    return 0;
}
void pcm_pitido(struct pc_maq *m, uint32_t ms)
{
    struct pc_pit *p = &m->pit[2]; uint64_t t = pcm_ahora(m);
    pcs_hasta(m, t); p->modo = 3; p->acceso = 3; p->carga = 0x533; p->t0 = t; p->en_marcha = 1; p->fase_e = 0;
    m->p61 |= 3; m->pitido_t = t + (uint64_t)ms * PC_HZ / 1000u; m->c.pide_salir = 1;
}

/* ---------------------------------------------------------------- discos */
void pcm_disco(struct pc_maq *m, int u, uint32_t total, int solo_lee)
{
    static const uint16_t G[][4] = { { 320, 40, 1, 8 }, { 360, 40, 1, 9 }, { 640, 40, 2, 8 }, { 720, 40, 2, 9 }, { 1440, 80, 2, 9 },
        { 2400, 80, 2, 15 }, { 2880, 80, 2, 18 }, { 3360, 80, 2, 21 }, { 5760, 80, 2, 36 } };
    if (u < 0 || u >= PC_UNIDADES) return;
    struct pc_disco *d = &m->d[u];
    if (u < 2) m->ide.f.cambio[u] = 1;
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
void pcm_imagen(struct pc_maq *m, uint32_t *px, int *pw, int *ph, uint32_t fase) { pcv_imagen(m, px, pw, ph, fase); }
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

/* SOMA_1216_PC_TECLADO: por donde va la maquina, para `abrir somapc informe` */
static int sale_t(char *o, int cap, int n, const char *s) { while (*s && n < cap - 1) o[n++] = *s++; o[n] = 0; return n; }
static int sale_x(char *o, int cap, int n, const char *s, uint32_t v, int cifras) { char b[10]; n = sale_t(o, cap, n, s); for (int i = 0; i < cifras; i++) b[i] = "0123456789ABCDEF"[v >> (4 * (cifras - 1 - i)) & 15]; b[cifras] = 0; return sale_t(o, cap, n, b); }
/* SOMA_1282_WINDOWS_APM: un byte de la memoria como la ve el programa, con sus paginas y sin tocar nada (-1: ahi no hay) */
static int mira8(const struct pc_maq *m, uint32_t f) { return f < 0xA0000 || (f >= 0x100000 && f < m->ram_n) ? m->ram[f] : f >= 0xF0000 && f < 0x100000 ? m->rom[f - 0xF0000] : -1; }
static int sale_n(char *o, int cap, int n, uint32_t v) { char b[11]; int i = 10; b[10] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); return sale_t(o, cap, n, b + i); }
static uint32_t mira32(const struct pc_maq *m, uint32_t f) { uint32_t v = 0; for (uint32_t i = 0; i < 4; i++) { int b = mira8(m, f + i); if (b < 0) return 0; v |= (uint32_t)b << (8 * i); } return v; }
static int mira(const struct pc_maq *m, uint32_t l)
{
    const struct pcc *c = &m->c; if (!(c->cr0 & 0x80000000u)) return mira8(m, l & c->a20);
    uint32_t e = mira32(m, (c->cr3 & ~0xFFFu) + (l >> 22) * 4); if (!(e & 1)) return -1;
    if ((e & 0x80) && (c->cr4 & 16)) return mira8(m, (e & 0xFFC00000u) | (l & 0x3FFFFF));
    e = mira32(m, (e & ~0xFFFu) + (l >> 12 & 0x3FF) * 4); return e & 1 ? mira8(m, (e & ~0xFFFu) | (l & 0xFFF)) : -1;
}
int pcm_caja(struct pc_maq *m, char *o, int cap)
{
    static const char *const G[10] = { "Teclado y rat\242n", "Disco", "CD", "Disquetes", "Sonido", "PCI", "Otros", "Avisos", "Discos por la BIOS (AX>CXDX)", "D: y S: (AX>CX)" }; int n = 0; uint32_t ya = (uint32_t)(m->t * 1000 / PC_HZ);
    n = sale_t(o, cap, n, "Lo \243ltimo que ha hablado con cada aparato (< lee, > escribe, x veces; entre corchetes, hace cu\240ntos milisegundos)");
    for (uint32_t g = 0; g < 10; g++) {
        uint32_t k = m->caja_n[g], a = 0xFFFFFFFFu; n = sale_t(o, cap, n, "\n"); n = sale_t(o, cap, n, G[g]); n = sale_t(o, cap, n, ":");
        for (uint32_t i = k > 24 ? k - 24 : 0; i < k; i++) {
            const struct pc_caja *q = &m->caja[g][i % 24]; uint32_t h = ya - q->ms; if (a == 0xFFFFFFFFu || a - h > 50) { n = sale_t(o, cap, n, " ["); n = sale_n(o, cap, n, h); n = sale_t(o, cap, n, "]"); a = h; }
            if (q->que == 2) { n = sale_t(o, cap, n, " "); n = sale_n(o, cap, n, q->p); } else { n = sale_x(o, cap, n, " ", q->p, 3 + (q->p > 0xFFF)); n = sale_x(o, cap, n, q->que ? ">" : "<", q->v, q->v > 0xFFFF ? 8 : q->v > 0xFF ? 4 : 2); }
            if (q->n > 1) { n = sale_t(o, cap, n, "x"); n = sale_n(o, cap, n, q->n); }
        }
    }
    return sale_t(o, cap, n, "\n");
}
/* SOMA_1284_VUELTA: si un sistema no sale de un bucle, que vuelta da: se corre de una en una, se busca el sitio por el que pasa mas a menudo con la pila mas alta y desde ahi
 * se copia una vuelta entera: donde, los bytes de la instruccion y los registros que cambia. */
#define VUE_N 1024
int pcm_vuelta(struct pc_maq *m, char *o, int cap)
{
    static const char *const R[8] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" };
    static struct { uint32_t ip, sp, n; uint16_t cs; } t[VUE_N]; struct pcc *c = &m->c; int n = 0; uint32_t hay = 0, k, q; PZ(t, 0, sizeof t);
    for (k = 0; k < 60000 && !c->parado && !c->muerto; k++) {
        uint32_t ip = pcc_eip(c), h = (ip * 2654435761u >> 22) & (VUE_N - 1); for (q = 0; q < 16 && t[h].n && (t[h].ip != ip || t[h].cs != c->s[PC_CS].sel); q++) h = (h + 1) & (VUE_N - 1);
        if (q < 16) { if (!t[h].n) { t[h].ip = ip; t[h].cs = c->s[PC_CS].sel; hay++; } if (c->r[PC_SP].d > t[h].sp) t[h].sp = c->r[PC_SP].d; t[h].n++; }
        (void)pcc_corre(c, 1);
    }
    n = sale_t(o, cap, n, "Vuelta: "); n = sale_n(o, cap, n, k); n = sale_t(o, cap, n, " pasos, "); n = sale_n(o, cap, n, hay); n = sale_t(o, cap, n, " sitios");
    uint32_t cual = VUE_N; for (uint32_t i = 0; i < VUE_N; i++) if (t[i].n > 2 && t[i].cs == c->s[PC_CS].sel && (cual == VUE_N || t[i].sp > t[cual].sp || (t[i].sp == t[cual].sp && t[i].n < t[cual].n))) cual = i;
    if (cual == VUE_N) return sale_t(o, cap, n, ": no da vueltas\n");
    n = sale_t(o, cap, n, ", empieza en "); n = sale_x(o, cap, n, "", t[cual].cs, 4); n = sale_x(o, cap, n, ":", t[cual].ip, 8); n = sale_t(o, cap, n, " y ha pasado "); n = sale_n(o, cap, n, t[cual].n);
    for (k = 0; k < 60000 && !c->parado && !c->muerto && (pcc_eip(c) != t[cual].ip || c->s[PC_CS].sel != t[cual].cs); k++) (void)pcc_corre(c, 1);
    n = sale_t(o, cap, n, " veces\n"); for (int i = 0; i < 8; i++) { n = sale_t(o, cap, n, " "); n = sale_t(o, cap, n, R[i]); n = sale_x(o, cap, n, "=", c->r[i].d, 8); }
    uint32_t c0 = t[cual].ip, cs0 = t[cual].cs, alto = ~c0, salta = 0; PZ(t, 0, sizeof t);
    for (k = 0; k < 20000 && n < cap - 160 && !c->parado && !c->muerto; k++) {
        uint32_t ip = pcc_eip(c), cs = c->s[PC_CS].sel, b = c->s[PC_CS].base, v[8]; if (k && ip == c0 && cs == cs0) break;
        uint32_t h = (ip * 2654435761u >> 22) & (VUE_N - 1); for (q = 0; q < 16 && t[h].n && t[h].ip != ip; q++) h = (h + 1) & (VUE_N - 1);
        if (q < 16) { t[h].ip = ip; if (++t[h].n > 3) { salta++; (void)pcc_corre(c, 1); continue; } }      /* de un bucle de dentro, tres veces cada sitio */
        if (salta) { n = sale_t(o, cap, n, " | ("); n = sale_n(o, cap, n, salta); n = sale_t(o, cap, n, " pasos ya vistos)"); salta = 0; }
        for (int i = 0; i < 8; i++) v[i] = c->r[i].d;
        if ((ip ^ alto) >> 16) { n = sale_t(o, cap, n, "\n"); n = sale_x(o, cap, n, "", cs, 4); n = sale_x(o, cap, n, ":", ip >> 16, 4); alto = ip; }
        (void)pcc_corre(c, 1); uint32_t l = pcc_eip(c) - ip; if (c->s[PC_CS].sel != cs || !l || l > 11) l = 7;
        n = sale_x(o, cap, n, " | ", ip & 0xFFFF, 4); n = sale_t(o, cap, n, " "); for (uint32_t i = 0; i < l; i++) { int y = mira(m, b + ip + i); if (y >= 0) n = sale_x(o, cap, n, "", (uint32_t)y, 2); }
        for (int i = 0; i < 8; i++) if (i != PC_SP && c->r[i].d != v[i]) { n = sale_t(o, cap, n, " "); n = sale_t(o, cap, n, R[i]); n = sale_x(o, cap, n, "=", c->r[i].d, c->r[i].d > 0xFFFF ? 8 : 4); }
    }
    n = sale_t(o, cap, n, "\nPasos de la vuelta: "); n = sale_n(o, cap, n, k); return sale_t(o, cap, n, "\n");
}
/* SOMA_1284_VUELTA: en que se quedo cada hilo de Windows (o de otro sistema con anillos): la ultima vez que llamo al nucleo, desde donde, y su pila, que dice por donde venia */
static int una_llama(const struct pc_maq *m, char *o, int cap, int n, const struct pcc_llama *q)
{
    uint64_t h = m->c.hechas - q->h; n = sale_t(o, cap, n, "\n["); n = sale_n(o, cap, n, (uint32_t)(h / (m->ipms ? m->ipms : 1))); n = sale_x(o, cap, n, "] ", q->sp0, 8); n = sale_x(o, cap, n, " INT ", q->n, 2);
    n = sale_x(o, cap, n, " ax=", q->ax, 8); n = sale_x(o, cap, n, " ", q->cs, 4); n = sale_x(o, cap, n, ":", q->ip, q->ip > 0xFFFF ? 8 : 4); n = sale_t(o, cap, n, " pila"); for (int i = 0; i < 12; i++) n = sale_x(o, cap, n, " ", q->p[i], q->p[i] > 0xFFFF ? 8 : 4);
    return n;
}
int pcm_hilos(struct pc_maq *m, char *o, int cap)
{
    struct pcc *c = &m->c; int n = sale_t(o, cap, 0, "Hilos: su \243ltima llamada al sistema (entre corchetes, hace cu\240ntos milisegundos)"); uint32_t ya = 0;
    for (int k = 0; k < 32; k++) { int b = -1; for (int i = 0; i < 32; i++) if (!(ya >> i & 1) && c->hilo[i].sp0 && (b < 0 || c->hilo[i].h > c->hilo[b].h)) b = i; if (b < 0) break; ya |= 1u << b; n = una_llama(m, o, cap, n, &c->hilo[b]); }
    n = sale_t(o, cap, n, "\nLas \243ltimas llamadas:"); for (uint32_t i = c->lln > 24 ? c->lln - 24 : 0; i < c->lln; i++) n = una_llama(m, o, cap, n, &c->ll[i % 24]);
    return sale_t(o, cap, n, "\n");
}
int pcm_informe(struct pc_maq *m, char *o, int cap)
{
    struct pcc *c = &m->c; int n = 0; static const char *const R[8] = { "AX ", " CX ", " DX ", " BX ", " SP ", " BP ", " SI ", " DI " }; uint32_t ip = pcc_eip(c), d = c->s[PC_CS].base + ip;
    n = sale_x(o, cap, n, "CS:IP ", c->s[PC_CS].sel, 4); n = sale_x(o, cap, n, ":", ip, ip > 0xFFFF ? 8 : 4); n = sale_x(o, cap, n, "  FL ", pcc_flags(c), 8); n = sale_x(o, cap, n, "  CR0 ", c->cr0, 8); n = sale_t(o, cap, n, c->parado ? "  parada\n" : "  en marcha\n");
    for (int i = 0; i < 8; i++) n = sale_x(o, cap, n, R[i], c->r[i].d, 8);
    n = sale_x(o, cap, n, "\nDS ", c->s[PC_DS].sel, 4); n = sale_x(o, cap, n, " ES ", c->s[PC_ES].sel, 4); n = sale_x(o, cap, n, " SS ", c->s[PC_SS].sel, 4); n = sale_t(o, cap, n, "\nCodigo:");
    for (uint32_t i = 0; i < 32; i++) { int b = mira(m, d - 8 + i); n = sale_t(o, cap, n, i == 8 ? " >" : " "); n = b < 0 ? sale_t(o, cap, n, "--") : sale_x(o, cap, n, "", (uint32_t)b, 2); }
    { int g = (c->s[PC_SS].attr & 0x4000) && !(c->fl & PF_VM) && (c->cr0 & 1); uint32_t w = g ? 4 : 2, sp = g ? c->r[PC_SP].d : c->r[PC_SP].w; n = sale_t(o, cap, n, "\nPila:");
      for (uint32_t i = 0; i < 16; i++) { uint32_t v = 0; int mal = 0; for (uint32_t k = 0; k < w; k++) { uint32_t p = sp + i * w + k; int b = mira(m, c->s[PC_SS].base + (g ? p : (uint16_t)p)); if (b < 0) mal = 1; else v |= (uint32_t)b << (8 * k); } n = mal ? sale_t(o, cap, n, " --") : sale_x(o, cap, n, " ", v, (int)w * 2); } }
    for (int i = 0; i < 2; i++) { n = sale_x(o, cap, n, i ? "  PIC 2 " : "\nPIC 1 (pide, tapa, atiende) ", m->pic[i].irr, 2); n = sale_x(o, cap, n, " ", m->pic[i].imr, 2); n = sale_x(o, cap, n, " ", m->pic[i].isr, 2); }
    n = sale_x(o, cap, n, "\nTeclado: ordenes ", m->k_cfg, 2); n = sale_x(o, cap, n, " lleno ", m->k_lleno, 1); n = sale_x(o, cap, n, " dato ", m->k_dato, 2); n = sale_x(o, cap, n, " cola ", m->kq_n, 2); n = sale_x(o, cap, n, " espera ", m->k_espera, 2); n = sale_x(o, cap, n, " IRQ 1 ", m->k_irq, 4);
    n = sale_t(o, cap, n, "\n0040: "); static const uint8_t B[] = { 0x17, 0x18, 0x1A, 0x1B, 0x1C, 0x1D, 0x80, 0x82, 0x96, 0x97 }; for (uint32_t i = 0; i < sizeof B; i++) { n = sale_x(o, cap, n, " ", B[i], 2); n = sale_x(o, cap, n, "=", m->ram[0x400 + B[i]], 2); }
    static const uint8_t V[] = { 0x08, 0x09, 0x10, 0x13, 0x15, 0x16, 0x1C, 0x21, 0x2F, 0x33 }; n = sale_t(o, cap, n, "\nVectores:"); for (uint32_t i = 0; i < sizeof V; i++) { const uint8_t *p = m->ram + V[i] * 4; n = sale_x(o, cap, n, " ", V[i], 2); n = sale_x(o, cap, n, "=", p[2] | (uint32_t)p[3] << 8, 4); n = sale_x(o, cap, n, ":", p[0] | (uint32_t)p[1] << 8, 4); }
    n = sale_x(o, cap, n, "\nPuerto sin nadie: ", m->puerto_raro, 4); n = sale_x(o, cap, n, "  disco ", m->esperando, 1); n = sale_x(o, cap, n, " modo ", m->modo, 2); n = sale_x(o, cap, n, " tic ", m->ram[0x46C] | (uint32_t)m->ram[0x46D] << 8, 4);
    for (int i = 0; i < 2; i++) { const struct pc_ide_c *k = &m->ide.k[i]; n = sale_x(o, cap, n, i ? "  CD " : "\nIDE: orden ", i ? k->pkt[0] : k->ord, 2); n = sale_x(o, cap, n, " estado ", k->st, 2); n = sale_x(o, cap, n, " error ", k->err, 2); n = sale_x(o, cap, n, " fase ", k->fase, 1); }     /* SOMA_1220_PC_IDE */
    n = sale_x(o, cap, n, "\nDisquetes: orden ", m->ide.f.ord, 2); n = sale_x(o, cap, n, " motor ", m->ide.f.dor, 2); n = sale_x(o, cap, n, " fase ", m->ide.f.fase, 1); n = sale_x(o, cap, n, "  Rat\242n PS/2: ", m->ps2.on, 1); n = sale_x(o, cap, n, " BIOS ", m->ps2.c2, 1);
    n = sale_t(o, cap, n, "\nVGA: gc"); for (uint32_t i = 0; i < 9; i++) n = sale_x(o, cap, n, " ", m->gc[i], 2);      /* SOMA_1259_WINDOWS_95 */
    n = sale_t(o, cap, n, "  seq"); for (uint32_t i = 0; i < 5; i++) n = sale_x(o, cap, n, " ", m->seq[i], 2);
    n = sale_x(o, cap, n, "  crtc 1 ", m->crtc[1], 2); n = sale_x(o, cap, n, " 9 ", m->crtc[9], 2); n = sale_x(o, cap, n, " ini ", (uint32_t)m->crtc[12] << 8 | m->crtc[13], 4); n = sale_x(o, cap, n, " 12 ", m->crtc[0x12], 2); n = sale_x(o, cap, n, " 13 ", m->crtc[0x13], 2); n = sale_x(o, cap, n, " 14 ", m->crtc[0x14], 2); n = sale_x(o, cap, n, " 17 ", m->crtc[0x17], 2); n = sale_x(o, cap, n, "  svga ", m->sv.on, 1);
    if (c->perd.hay) { n = sale_x(o, cap, n, "\nPERDIDO: desde ", c->perd.cs, 4); n = sale_x(o, cap, n, ":", c->perd.ip, 4); if (c->perd.n >= 0) n = sale_x(o, cap, n, " con INT ", (uint32_t)c->perd.n, 2); n = sale_x(o, cap, n, " AX ", c->perd.ax, 4); n = sale_x(o, cap, n, " a ", c->perd.a_cs, 4); n = sale_x(o, cap, n, ":", c->perd.a_ip, 4); }
    n = sale_t(o, cap, n, "\nSitios:"); for (uint32_t i = m->sit_n > 16 ? m->sit_n - 16 : 0; i < m->sit_n; i++) { uint32_t k = i & 15; n = sale_x(o, cap, n, m->sit[k].v86 ? " v" : " ", m->sit[k].cs, 4); n = sale_x(o, cap, n, ":", m->sit[k].ip, m->sit[k].ip > 0xFFFF ? 8 : 4); if (m->sit[k].hlt) n = sale_t(o, cap, n, "z"); }
    n = sale_t(o, cap, n, "\nFallos (qu\202/error@sitio, p\240gina, x veces, hace milisegundos, =instrucci\242n,DX,AX<pila hilo):"); { uint32_t ya = 0; for (int q = 0; q < 24; q++) { int b = -1; for (int i = 0; i < 24; i++) if (!(ya >> i & 1) && c->uf[i].veces && (b < 0 || c->uf[i].h > c->uf[b].h)) b = i; if (b < 0) break; ya |= 1u << b;
        n = sale_x(o, cap, n, " ", c->uf[b].n, 2); n = sale_x(o, cap, n, "/", c->uf[b].err, 4); n = sale_x(o, cap, n, "@", c->uf[b].cs, 4); n = sale_x(o, cap, n, ":", c->uf[b].ip, c->uf[b].ip > 0xFFFF ? 8 : 4); if (c->uf[b].n == PCX_PF) n = sale_x(o, cap, n, ">", c->uf[b].cr2, 8); if (c->uf[b].veces > 1) { n = sale_t(o, cap, n, "x"); n = sale_n(o, cap, n, c->uf[b].veces); } n = sale_t(o, cap, n, "["); n = sale_n(o, cap, n, (uint32_t)((c->hechas - c->uf[b].h) / (m->ipms ? m->ipms : 1))); n = sale_t(o, cap, n, "]");
        if (c->uf[b].n == PCX_GP && (c->uf[b].cod[0] || c->uf[b].cod[1])) { n = sale_t(o, cap, n, "="); for (int i = 0; i < 4; i++) n = sale_x(o, cap, n, "", c->uf[b].cod[i], 2); n = sale_x(o, cap, n, ",", c->uf[b].dx, 4); n = sale_x(o, cap, n, ",", c->uf[b].ax, 4); n = sale_x(o, cap, n, "<", c->uf[b].p[0], 4); n = sale_x(o, cap, n, " ", c->uf[b].p[1], 4); n = sale_x(o, cap, n, " h", c->uf[b].hilo, 4); } } }
    n = sale_x(o, cap, n, "\nEnerg\241a: ", m->apm, 1); for (uint32_t i = m->apm_n > 8 ? m->apm_n - 8 : 0; i < m->apm_n; i++) { n = sale_x(o, cap, n, " ", m->apm_u[i & 7] >> 16, 4); n = sale_x(o, cap, n, "=", m->apm_u[i & 7] & 0xFF, 2); }
    n = sale_t(o, cap, n, "\nINT:"); for (uint32_t i = c->uin < 16 ? 16 - c->uin : 0; i < 16; i++) { uint32_t k = (c->uin - 16 + i) & 63; n = sale_x(o, cap, n, " ", c->ui[k].n, 2); n = sale_x(o, cap, n, "/", c->ui[k].ax, 4); n = sale_x(o, cap, n, "@", c->ui[k].cs, 4); n = sale_x(o, cap, n, ":", c->ui[k].ip, 4); }
    return sale_t(o, cap, n, "\n");
}
