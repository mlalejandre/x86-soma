/* SOMA_372_MEGADRIVE: ver md_core.h */
#include "md_core.h"

#define MCLK_LINEA 3420                     /* reloj maestro por linea (NTSC y PAL) */
#define MCLK_68K   7
#define MCLK_Z80   15

static void *cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; return d; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- la ROM */
uint32_t md_prepara_rom(uint8_t *rom, uint32_t tam)
{
    /* SMD: cabecera de 512 bytes y bloques de 16 KB con los bytes pares e impares separados */
    if (tam > 512 && (tam - 512) % 16384 == 0 && rom[8] == 0xAA && rom[9] == 0xBB) {
        static uint8_t blq[16384];
        tam -= 512;
        for (uint32_t i = 0; i < tam; i++) rom[i] = rom[i + 512];
        for (uint32_t b = 0; b < tam; b += 16384) {
            for (uint32_t i = 0; i < 8192; i++) { blq[i * 2 + 1] = rom[b + i]; blq[i * 2] = rom[b + 8192 + i]; }
            cp(rom + b, blq, 16384);
        }
    }
    /* bytes cambiados ("ESAG" en lugar de "SEGA") */
    if (tam > 0x104 && rom[0x100] == 'E' && rom[0x101] == 'S' && rom[0x102] == 'A' && rom[0x103] == 'G')
        for (uint32_t i = 0; i + 1 < tam; i += 2) { uint8_t t = rom[i]; rom[i] = rom[i + 1]; rom[i + 1] = t; }
    return tam;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* ---------------------------------------------------------------- mandos */
static uint8_t pad_lee(struct md *m, int i)
{
    struct md_mando *p = &m->pad[i];
    int th = (p->ctrl & 0x40) ? (p->datos & 0x40) : 0x40;
    uint16_t b = (uint16_t)~p->botones;                         /* activo en bajo */
    uint8_t v;
    if (p->seis && th && p->cont == 3) v = (uint8_t)(0x40 | (b & 0x30) | ((b >> 8) & 0x0F));   /* C B y Modo X Y Z */
    else if (th) v = (uint8_t)(0x40 | (b & 0x3F));
    else if (p->seis && p->cont == 2) v = (uint8_t)(((b >> 2) & 0x30));            /* identificacion: los cuatro de abajo a 0 */
    else if (p->seis && p->cont == 3) v = (uint8_t)(((b >> 2) & 0x30) | 0x0F);
    else v = (uint8_t)(((b >> 2) & 0x30) | (b & 3));
    v = (uint8_t)((v & ~p->ctrl & 0x7F) | (p->datos & p->ctrl & 0x7F) | (p->datos & 0x80));
    return v;
}
static void pad_esc(struct md *m, int i, uint8_t v)
{
    struct md_mando *p = &m->pad[i];
    int th_ant = (p->ctrl & 0x40) ? (p->datos & 0x40) : 0x40;
    p->datos = v;
    int th = (p->ctrl & 0x40) ? (v & 0x40) : 0x40;
    if (p->seis) {
        if (m->lineas_hechas - p->linea_th > 24) p->cont = 0;      /* sin cambios en ~1,5 ms: vuelve al principio */
        if (!th_ant && th) { p->cont = (p->cont + 1) & 3; if (p->cont == 0) p->cont = 0; }
        p->linea_th = m->lineas_hechas;
    }
}

/* ---------------------------------------------------------------- el espacio del Z80 */
static uint8_t z80_lee(void *ctx, uint16_t a);
static void z80_esc(void *ctx, uint16_t a, uint8_t v);

/* ---------------------------------------------------------------- el bus de la 68000 */
static int es_vdp(uint32_t a) { return (a & 0xE700E0) == 0xC00000; }
static uint8_t sram_lee(struct md *m, uint32_t a) { return m->sram[(a - (m->sram_ini & ~1u)) & 0xFFFF]; }
static int sram_en(struct md *m, uint32_t a) { return m->hay_sram && m->sram_on && a >= (m->sram_ini & ~1u) && a <= (m->sram_fin | 1u); }
static uint8_t rom_lee(struct md *m, uint32_t a)
{
    if (m->hay_ssf2) { uint32_t b = a >> 19; if (b) a = (m->ssf2[b] << 19) | (a & 0x7FFFF); }
    return a < m->rom_tam ? m->rom[a] : 0xFF;
}
uint8_t md_lee8(struct md *m, uint32_t a)
{
    a &= 0xFFFFFF;
    if (a < 0x400000) { if (sram_en(m, a)) return sram_lee(m, a); return rom_lee(m, a); }
    if (a >= 0xE00000) return m->ram[a & 0xFFFF];
    if (a >= 0xA00000 && a < 0xA10000) {
        if (!m->z80_busreq && !m->z80_reset) return 0xFF;          /* el Z80 tiene su bus */
        return z80_lee(m, (uint16_t)(a & 0x7FFF));
    }
    if (a >= 0xA10000 && a < 0xA10020) {
        switch (a & 0x1F) {
        case 0x01: return (uint8_t)((m->extranjera ? 0x80 : 0) | (m->pal ? 0x40 : 0) | 0x20);
        case 0x03: return pad_lee(m, 0);
        case 0x05: return pad_lee(m, 1);
        case 0x09: return m->pad[0].ctrl;
        case 0x0B: return m->pad[1].ctrl;
        default: return 0;
        }
    }
    if ((a & 0xFFFF00) == 0xA11100) return (uint8_t)(((m->z80_busreq && !m->z80_reset) ? 0x00 : 0x01) | 0x80);   /* bit 0: 0 = bus cedido (con el Z80 en reset no lo cede) */
    if (es_vdp(a)) {
        uint16_t w = md_lee16(m, a & ~1u);
        return (a & 1) ? (uint8_t)w : (uint8_t)(w >> 8);
    }
    return 0xFF;
}
uint16_t md_lee16(struct md *m, uint32_t a)
{
    a &= 0xFFFFFE;
    if (a < 0x400000) {
        if (sram_en(m, a)) return (uint16_t)(sram_lee(m, a) << 8 | sram_lee(m, a + 1));
        if (!m->hay_ssf2 && a + 1 < m->rom_tam) return (uint16_t)(m->rom[a] << 8 | m->rom[a + 1]);
        return (uint16_t)(rom_lee(m, a) << 8 | rom_lee(m, a + 1));
    }
    if (a >= 0xE00000) return (uint16_t)(m->ram[a & 0xFFFF] << 8 | m->ram[(a + 1) & 0xFFFF]);
    if (es_vdp(a)) {
        struct vdp *v = &m->vdp;
        v->hcont_ciclos = (int)((m->mclk_68k - m->mclk_linea) / MCLK_68K);
        switch (a & 0x1C) {
        case 0x00: return vdp_lee_datos(v);
        case 0x04: { uint16_t e = vdp_lee_ctrl(v); return e; }
        case 0x08: case 0x0C: return vdp_lee_hv(v);
        default: return 0xFFFF;
        }
    }
    if (a >= 0xA00000 && a < 0xA10000) { uint8_t b = md_lee8(m, a); return (uint16_t)(b << 8 | b); }
    return (uint16_t)(md_lee8(m, a) << 8 | md_lee8(m, a + 1));
}
static void escribe_ssf2(struct md *m, uint32_t a, uint8_t v)
{
    if (a == 0xA130F1) { m->sram_on = v & 1; return; }
    if (a >= 0xA130F3 && a <= 0xA130FF && (a & 1)) { m->ssf2[(a - 0xA130F1) >> 1] = v & 0x3F; }
}
void md_esc8(struct md *m, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    if (a >= 0xE00000) { if (m->deco_esc && m->deco_esc(m->deco_ctx, a & 0xFFFF, v, m->cpu.pc)) return; m->ram[a & 0xFFFF] = v; return; }   /* SOMA_887 */
    if (a < 0x400000) { if (sram_en(m, a)) { m->sram[(a - (m->sram_ini & ~1u)) & 0xFFFF] = v; m->sram_sucia = 1; } return; }
    if (a >= 0xA00000 && a < 0xA10000) {
        if (!m->z80_busreq && !m->z80_reset) return;
        z80_esc(m, (uint16_t)(a & 0x7FFF), v);
        return;
    }
    if (a >= 0xA10000 && a < 0xA10020) {
        switch (a & 0x1F) {
        case 0x03: pad_esc(m, 0, v); return;
        case 0x05: pad_esc(m, 1, v); return;
        case 0x09: m->pad[0].ctrl = v; return;
        case 0x0B: m->pad[1].ctrl = v; return;
        default: return;
        }
    }
    if ((a & 0xFFFF00) == 0xA11100) { if (!(a & 1)) { int r = v & 1; if (r != m->z80_busreq) { m->z80_busreq = r; if (!r) m->mclk_z80 = m->mclk_68k; } } return; }
    if ((a & 0xFFFF00) == 0xA11200) {
        if (!(a & 1)) {
            int r = !(v & 1);
            if (r && !m->z80_reset) { z80_reinicia(&m->z); son_ym_reinicia(&m->son, m->mclk_68k); }
            if (!r && m->z80_reset) m->mclk_z80 = m->mclk_68k;
            m->z80_reset = r;
        }
        return;
    }
    if ((a & 0xFFFF00) == 0xA13000) { escribe_ssf2(m, a, v); return; }
    if (es_vdp(a)) {
        if ((a & 0x1F) >= 0x10 && (a & 0x1F) < 0x18) { if (a & 1) { if (m->deco_oye) m->deco_oye(m->deco_ctx, 1, 0, v, m->mclk_68k); son_psg_esc(&m->son, m->mclk_68k, v); } return; }
        md_esc16(m, a & ~1u, (uint16_t)(v << 8 | v));
        return;
    }
}
/* SOMA_718_MD_FLUIDEZ: cuanto para la DMA de la 68000 a la 68000. El VDP la hace en los huecos de acceso de cada linea: con imagen
 * hay pocos (16 bytes por linea en 32 columnas, 18 en 40) y en el borrado vertical o con la imagen apagada muchos (167 y 205). A la
 * VRAM va un byte por hueco; a la CRAM y la VSRAM, una palabra. Se cuenta linea a linea desde donde esta la 68000, asi que una DMA
 * que empieza al final del borrado y sigue con imagen paga cada parte a su precio. */
static int64_t dma_mclk(struct md *m, uint32_t n)
{
    struct vdp *v = &m->vdp;
    int alto = vdp_alto(v), h40 = v->reg[12] & 1, vram = (v->codigo & 0x0F) == 1, lc = v->lineas_cuadro > 0 ? v->lineas_cuadro : 262;
    int64_t t = m->mclk_68k, dentro = t - m->mclk_linea;
    if (dentro < 0) dentro = 0;
    int l = v->linea + (int)(dentro / MCLK_LINEA);
    int64_t fin = m->mclk_linea + (dentro / MCLK_LINEA + 1) * MCLK_LINEA;
    while (n) {
        int libre = l % lc >= alto || !(v->reg[1] & 0x40);
        int huecos = libre ? (h40 ? 205 : 167) : (h40 ? 18 : 16);
        int64_t paso = MCLK_LINEA / (vram ? huecos / 2 : huecos);           /* reloj maestro por palabra */
        int64_t caben = (fin - t) / paso;
        if (caben >= (int64_t)n) { t += (int64_t)n * paso; break; }
        n -= (uint32_t)caben; t = fin; fin += MCLK_LINEA; l++;
    }
    return t - m->mclk_68k;
}
void md_esc16(struct md *m, uint32_t a, uint16_t v)
{
    a &= 0xFFFFFE;
    if (a >= 0xE00000) {
        if (m->deco_esc) {                                               /* SOMA_887_DECO_MUSICA: byte a byte */
            if (!m->deco_esc(m->deco_ctx, a & 0xFFFF, (uint8_t)(v >> 8), m->cpu.pc)) m->ram[a & 0xFFFF] = (uint8_t)(v >> 8);
            if (!m->deco_esc(m->deco_ctx, (a + 1) & 0xFFFF, (uint8_t)v, m->cpu.pc)) m->ram[(a + 1) & 0xFFFF] = (uint8_t)v;
            return;
        }
        m->ram[a & 0xFFFF] = (uint8_t)(v >> 8); m->ram[(a + 1) & 0xFFFF] = (uint8_t)v; return;
    }
    if (es_vdp(a)) {
        struct vdp *vd = &m->vdp;
        switch (a & 0x1C) {
        case 0x00:
            if (m->ti_hay_l2 && vd->ti_np == 0) { vd->ti_pend[0] = m->ti_l2[0]; vd->ti_pend[1] = m->ti_l2[1]; vd->ti_np = 2; m->ti_hay_l2 = 0; }   /* SOMA_896 */
            if (m->deco_dato) m->deco_dato(m->deco_ctx, v);              /* SOMA_898_DECO_TABLAS */
            vdp_esc_datos(vd, v); break;
        case 0x04: vdp_esc_ctrl(vd, v); break;
        case 0x10: case 0x14: if (m->deco_oye) m->deco_oye(m->deco_ctx, 1, 0, (uint8_t)v, m->mclk_68k); son_psg_esc(&m->son, m->mclk_68k, (uint8_t)v); return;
        default: return;
        }
        if (vd->dma_ciclos) { m->mclk_68k += dma_mclk(m, (uint32_t)vd->dma_ciclos); vd->dma_ciclos = 0; }   /* SOMA_718_MD_FLUIDEZ */
        return;
    }
    if (a >= 0xA00000 && a < 0xA10000) { md_esc8(m, a, (uint8_t)(v >> 8)); return; }
    if ((a & 0xFFFF00) == 0xA11100 || (a & 0xFFFF00) == 0xA11200) { md_esc8(m, a, (uint8_t)(v >> 8)); return; }
    md_esc8(m, a, (uint8_t)(v >> 8)); md_esc8(m, a + 1, (uint8_t)v);
}

/* ---------------------------------------------------------------- el Z80 */
static uint8_t z80_lee(void *ctx, uint16_t a)
{
    struct md *m = (struct md *)ctx;
    if (a < 0x4000) return m->zram[a & 0x1FFF];
    if (a < 0x6000) return son_ym_estado(&m->son, m->z80_busreq ? m->mclk_68k : m->mclk_z80);
    if (a >= 0x8000) {
        uint32_t d = (m->banco << 15) | (a & 0x7FFF);
        if (d >= 0xE00000 || es_vdp(d)) return 0xFF;               /* el Z80 no puede leer la RAM de la 68000 ni el VDP */
        return m->ext ? m->ext->lee8(m, d) : md_lee8(m, d);      /* SOMA_922_Z80_VENTANA: con el 32X o el Mega-CD, el mapa de la 68000 de ellos
                                                                   * (el 32X: el cartucho en 0x880000/0x900000, el PWM y los registros en 0xA15100) */
    }
    return 0xFF;
}
static void z80_esc(void *ctx, uint16_t a, uint8_t v)
{
    struct md *m = (struct md *)ctx;
    int64_t t = m->z80_busreq ? m->mclk_68k : m->mclk_z80;
    if (a < 0x4000) {
        if (m->deco_esc && m->deco_esc(m->deco_ctx, 0x10000u | (a & 0x1FFF), v, m->z80_busreq ? m->cpu.pc : 0x80000000u | m->z.pc)) return;   /* SOMA_887 */
        m->zram[a & 0x1FFF] = v; return;
    }
    if (a < 0x6000) { if (!m->z80_reset) { if (m->deco_oye) m->deco_oye(m->deco_ctx, 0, a & 3, v, t); son_ym_esc(&m->son, t, a & 3, v); } return; }   /* con el Z80 en reset, el YM tambien */
    if (a < 0x6100) { m->banco = ((m->banco >> 1) | ((uint32_t)(v & 1) << 8)) & 0x1FF; return; }
    if (a == 0x7F11 || a == 0x7F13 || a == 0x7F15 || a == 0x7F17) { if (m->deco_oye) m->deco_oye(m->deco_ctx, 1, 0, v, t); son_psg_esc(&m->son, t, v); return; }
    if (a >= 0x8000) {
        uint32_t d = (m->banco << 15) | (a & 0x7FFF);
        if (es_vdp(d)) return;
        if (m->ext) m->ext->esc8(m, d, v); else md_esc8(m, d, v);   /* SOMA_922_Z80_VENTANA */
    }
}

/* ---------------------------------------------------------------- enganches de la 68000 */
/* SOMA_896_DECO_ORIGEN ---------------------------------------------------------------------------------------------------------- */
static uint32_t ti_mem(void *x, uint32_t a)
{
    struct md *m = (struct md *)x;
    a &= 0xFFFFFF;
    if (a < 0x400000) {
        if (sram_en(m, a)) return 0;
        if (m->hay_ssf2) { uint32_t b = a >> 19; if (b) a = (m->ssf2[b] << 19) | (a & 0x7FFFF); }
        if (a < m->rom_tam && m->deco_lee) m->deco_lee(m->deco_ctx, a);   /* SOMA_898_DECO_TABLAS */
        return a < m->rom_tam ? a + 1 : 0;
    }
    if (a >= 0xE00000 && m->ti_ram) return m->ti_ram[a & 0xFFFF];
    return 0;
}
static void ti_esc(void *x, uint32_t a, int n, const uint32_t *t)
{
    struct md *m = (struct md *)x;
    a &= 0xFFFFFF;
    if (a >= 0xE00000) { if (m->ti_ram) for (int i = 0; i < n; i++) m->ti_ram[(a + (uint32_t)i) & 0xFFFF] = t[i]; return; }
    if (es_vdp(a) && (a & 0x1C) == 0x00) {                               /* el puerto de datos: lo recoge el VDP al escribir */
        struct vdp *v = &m->vdp; v->ti_np = 0;
        for (int i = 0; i < n && i < 4; i++) v->ti_pend[v->ti_np++] = t[i];
        if (n == 4) {                                                    /* un .l son dos palabras: la segunda la deja para despues */
            v->ti_np = 2; m->ti_l2[0] = t[2]; m->ti_l2[1] = t[3]; m->ti_hay_l2 = 1;
        }
    }
}
void md_origen_pon(struct md *m, uint32_t *ram, uint32_t *vram, uint32_t *cram, uint32_t *regs)
{
    m->ti_ram = ram; m->vdp.ti_vram = vram; m->vdp.ti_cram = cram; m->vdp.ti_np = 0; m->ti_hay_l2 = 0;
    m->vdp.ti_bus = ram ? ti_mem : 0;
    m->cpu.ti = regs; m->cpu.ti_mem = ram ? ti_mem : 0; m->cpu.ti_esc = ram ? ti_esc : 0;
}
static uint8_t c_lee8(void *x, uint32_t a) { return md_lee8((struct md *)x, a); }
static uint16_t c_lee16(void *x, uint32_t a) { return md_lee16((struct md *)x, a); }
static void c_esc8(void *x, uint32_t a, uint8_t v) { md_esc8((struct md *)x, a, v); }
static void c_esc16(void *x, uint32_t a, uint16_t v) { md_esc16((struct md *)x, a, v); }
static void c_ack(void *x, int n) { vdp_ack(&((struct md *)x)->vdp, n); }
static uint8_t x_lee8(void *x, uint32_t a) { struct md *m = (struct md *)x; return m->ext->lee8(m, a); }       /* SOMA_711_32X */
static uint16_t x_lee16(void *x, uint32_t a) { struct md *m = (struct md *)x; return m->ext->lee16(m, a); }
static void x_esc8(void *x, uint32_t a, uint8_t v) { struct md *m = (struct md *)x; m->ext->esc8(m, a, v); }
static void x_esc16(void *x, uint32_t a, uint16_t v) { struct md *m = (struct md *)x; m->ext->esc16(m, a, v); }

static uint16_t c_dma(void *x, uint32_t a) { struct md *m = (struct md *)x; return m->ext ? (m->ext->dma16 ? m->ext->dma16(m, a) : m->ext->lee16(m, a)) : md_lee16(m, a); }   /* SOMA_716: el Mega-CD tiene la suya */

static void enlaza(struct md *m)
{
    m->cpu.ctx = m; m->cpu.lee8 = c_lee8; m->cpu.lee16 = c_lee16; m->cpu.esc8 = c_esc8; m->cpu.esc16 = c_esc16; m->cpu.ack = c_ack; m->cpu.reset_ext = 0;
    if (m->ext) {                                   /* SOMA_711_32X: la 68000 ve el bus del 32X (que devuelve lo demas a md_lee8...) */
        m->cpu.lee8 = x_lee8; m->cpu.lee16 = x_lee16; m->cpu.esc8 = x_esc8; m->cpu.esc16 = x_esc16;
    }
    m->z.ctx = m; m->z.lee = z80_lee; m->z.esc = z80_esc; m->z.ent = 0; m->z.sal = 0;
    m->vdp.ctx = m; m->vdp.lee_bus = c_dma; m->vdp.pantalla = m->pantalla;
}
void md_reinicia(struct md *m)
{
    enlaza(m);
    cero(m->ram, sizeof m->ram); cero(m->zram, sizeof m->zram);
    vdp_reinicia(&m->vdp, m->pal);
    int fs = m->son.frec_salida, vol = m->son.volumen;
    son_reinicia(&m->son, fs); m->son.volumen = vol ? vol : 256;
    z80_reinicia(&m->z);
    m->z80_busreq = 0; m->z80_reset = 1; m->banco = 0;
    for (int i = 0; i < 2; i++) { m->pad[i].datos = 0x7F; m->pad[i].ctrl = 0; m->pad[i].cont = 0; }
    for (int i = 0; i < 8; i++) m->ssf2[i] = (uint32_t)i;
    m->sram_on = 1;
    m->mclk_68k = m->mclk_z80 = m->mclk_linea = 0; m->son.mclk = 0;
    m->cpu.d[0] = 0;
    m68k_reinicia(&m->cpu);
    m->cuadros = 0;
}
int md_carga(struct md *m, uint8_t *rom, uint32_t tam, int region)
{
    tam = md_prepara_rom(rom, tam);
    if (tam < 0x200) return -1;
    int sega = (rom[0x100] == 'S' && rom[0x101] == 'E' && rom[0x102] == 'G' && rom[0x103] == 'A') || (rom[0x101] == 'S' && rom[0x102] == 'E' && rom[0x103] == 'G' && rom[0x104] == 'A');
    if (!sega) {
        /* algunas no llevan la cabecera: vale si el vector de arranque apunta dentro de la ROM */
        uint32_t pc = be32(rom + 4);
        if (pc < 0x200 || pc >= tam) return -1;
    }
    m->rom = rom; m->rom_tam = tam;
    m->hay_ssf2 = tam > 0x400000;
    /* titulo (el internacional, o el japones si falta) */
    {
        const uint8_t *t = rom + 0x150; int vacio = 1; for (int i = 0; i < 48; i++) if (t[i] != ' ' && t[i]) vacio = 0;
        if (vacio) t = rom + 0x120;
        int k = 0, esp = 0;
        for (int i = 0; i < 48; i++) { uint8_t c = t[i]; if (c < 32 || c > 126) c = ' '; if (c == ' ') { if (k && !esp) m->titulo[k++] = ' '; esp = 1; } else { m->titulo[k++] = (char)c; esp = 0; } }
        while (k && m->titulo[k - 1] == ' ') k--;
        m->titulo[k] = 0;
    }
    /* SRAM del cartucho */
    m->hay_sram = 0;
    if (rom[0x1B0] == 'R' && rom[0x1B1] == 'A') {
        uint32_t i0 = be32(rom + 0x1B4), i1 = be32(rom + 0x1B8);
        if (i0 >= 0x200000 && i0 < 0x400000 && i1 >= i0 && i1 - i0 < 0x10000) { m->sram_ini = i0; m->sram_fin = i1; m->hay_sram = 1; }
    }
    if (!m->hay_sram && tam <= 0x200000) { m->sram_ini = 0x200000; m->sram_fin = 0x20FFFF; m->hay_sram = 1; }   /* por si la usa sin decirlo */
    /* region */
    if (region < 0) {
        char r[17]; for (int i = 0; i < 16; i++) r[i] = (char)rom[0x1F0 + i]; r[16] = 0;
        int j = 0, u = 0, e = 0;
        for (int i = 0; i < 16; i++) { if (r[i] == 'J') j = 1; if (r[i] == 'U') u = 1; if (r[i] == 'E') e = 1; }
        if (r[0] >= '0' && r[0] <= '9') { int v = r[0] - '0'; j = v & 1; u = (v & 4) != 0; e = (v & 8) != 0; }
        else if (r[0] >= 'A' && r[0] <= 'F') { int v = r[0] - 'A' + 10; j = v & 1; u = (v & 4) != 0; e = (v & 8) != 0; }
        region = u ? 1 : j ? 0 : e ? 2 : 1;
    }
    m->pal = region == 2; m->extranjera = region != 0;
    md_reinicia(m);
    return 0;
}
int md_ancho(const struct md *m) { return vdp_ancho(&m->vdp); }
int md_alto(const struct md *m) { return vdp_alto(&m->vdp); }

/* ---------------------------------------------------------------- un cuadro */
static void corre_68k(struct md *m, int64_t hasta)
{
    struct vdp *v = &m->vdp;
    while (m->mclk_68k < hasta) {
        m->cpu.ipl = vdp_nivel_irq(v);
        v->hcont_ciclos = (int)((m->mclk_68k - m->mclk_linea) / MCLK_68K);
        if (m->deco_traza) m->deco_traza(m->deco_ctx, m->cpu.pc);          /* SOMA_734 */
        int c = m68k_paso(&m->cpu);
        m->mclk_68k += (int64_t)c * MCLK_68K;
    }
}
static void corre_z80(struct md *m, int64_t hasta)
{
    if (m->z80_busreq || m->z80_reset) { m->mclk_z80 = hasta; return; }
    while (m->mclk_z80 < hasta) m->mclk_z80 += (int64_t)z80_paso(&m->z) * MCLK_Z80;
}
void md_cuadro(struct md *m)
{
    struct vdp *v = &m->vdp;
    int alto = vdp_alto(v);
    for (int l = 0; l < v->lineas_cuadro; l++) {
        v->linea = l;
        int64_t ini = (int64_t)(m->lineas_hechas) * MCLK_LINEA;
        m->mclk_linea = ini;
        if (l <= alto) { if (--v->hint_cont < 0) { v->hint_cont = v->reg[10]; v->hint_pend = 1; } }
        else v->hint_cont = v->reg[10];
        if (l < alto) vdp_linea(v, l);
        if (m->ext) m->ext->linea(m, l, alto);
        int64_t fin = ini + MCLK_LINEA;
        if (m->mclk_68k < ini - MCLK_LINEA) m->mclk_68k = ini;          /* nunca mas de una linea de atraso */
        if (m->mclk_z80 < ini - MCLK_LINEA) m->mclk_z80 = ini;
        if (l == alto) {
            corre_68k(m, ini + 788);
            v->vint_pend = 1;
            m->z.irq = 1;
        }
        if (m->ext) {                                  /* SOMA_711_32X: la 68000 y los SH-2, a tramos */
            int64_t desde = m->mclk_68k > ini ? m->mclk_68k : ini;
            for (int k = 1; k <= MD_TRAMOS; k++) {
                int64_t h = ini + (int64_t)MCLK_LINEA * k / MD_TRAMOS;
                if (h <= desde) continue;
                corre_68k(m, h);
                m->ext->tramo(m, h);
            }
        } else corre_68k(m, fin);
        corre_z80(m, fin);
        if (l == alto) m->z.irq = 0;
        son_avanza(&m->son, fin);
        m->lineas_hechas++;
    }
    if (m->vdp.reg[12] & 2) v->impar ^= 1; else v->impar = 0;
    m->cuadros++;
}

/* ---------------------------------------------------------------- estados */
#define EST_MAGIA 0x534D4431u              /* "SMD1" */
uint32_t md_estado_tam(void) { return 8 + (uint32_t)sizeof(struct m68k) + (uint32_t)sizeof(struct z80) + (uint32_t)sizeof(struct vdp) + (uint32_t)sizeof(struct md_son) + 65536 + 8192 + 65536 + 64 + (uint32_t)sizeof(struct md_mando) * 2 + 64; }
uint32_t md_estado_guarda(const struct md *m, uint8_t *b, uint32_t cap)
{
    if (cap < md_estado_tam()) return 0;
    uint32_t k = 0;
    uint32_t mag = EST_MAGIA, tam = md_estado_tam();
    cp(b + k, &mag, 4); k += 4; cp(b + k, &tam, 4); k += 4;
    cp(b + k, &m->cpu, sizeof m->cpu); k += sizeof m->cpu;
    cp(b + k, &m->z, sizeof m->z); k += sizeof m->z;
    cp(b + k, &m->vdp, sizeof m->vdp); k += sizeof m->vdp;
    cp(b + k, &m->son, sizeof m->son); k += sizeof m->son;
    cp(b + k, m->ram, 65536); k += 65536;
    cp(b + k, m->zram, 8192); k += 8192;
    cp(b + k, m->sram, 65536); k += 65536;
    int32_t ex[16] = { m->z80_busreq, m->z80_reset, (int32_t)m->banco, m->sram_on, (int32_t)m->ssf2[0], (int32_t)m->ssf2[1], (int32_t)m->ssf2[2], (int32_t)m->ssf2[3],
                       (int32_t)m->ssf2[4], (int32_t)m->ssf2[5], (int32_t)m->ssf2[6], (int32_t)m->ssf2[7], 0, 0, 0, 0 };
    cp(b + k, ex, 64); k += 64;
    cp(b + k, m->pad, sizeof m->pad); k += sizeof m->pad;
    int64_t t[8] = { m->mclk_68k, m->mclk_z80, m->mclk_linea, m->lineas_hechas, (int64_t)m->cuadros, 0, 0, 0 };
    cp(b + k, t, 64); k += 64;
    return k;
}
int md_estado_carga(struct md *m, const uint8_t *b, uint32_t n)
{
    uint32_t mag, tam;
    if (n < 8) return -1;
    cp(&mag, b, 4); cp(&tam, b + 4, 4);
    if (mag != EST_MAGIA || tam != md_estado_tam() || n < tam) return -1;
    uint32_t k = 8;
    uint16_t botones[2] = { m->pad[0].botones, m->pad[1].botones };
    int seis[2] = { m->pad[0].seis, m->pad[1].seis };
    int fs = m->son.frec_salida, vol = m->son.volumen;
    uint32_t *ti_v = m->vdp.ti_vram, *ti_c = m->vdp.ti_cram, *ti_r = m->cpu.ti;   /* SOMA_896_DECO_ORIGEN: no son del estado */
    cp(&m->cpu, b + k, sizeof m->cpu); k += sizeof m->cpu;
    cp(&m->z, b + k, sizeof m->z); k += sizeof m->z;
    cp(&m->vdp, b + k, sizeof m->vdp); k += sizeof m->vdp;
    cp(&m->son, b + k, sizeof m->son); k += sizeof m->son;
    cp(m->ram, b + k, 65536); k += 65536;
    cp(m->zram, b + k, 8192); k += 8192;
    cp(m->sram, b + k, 65536); k += 65536;
    int32_t ex[16]; cp(ex, b + k, 64); k += 64;
    m->z80_busreq = ex[0] & 1; m->z80_reset = ex[1] & 1; m->banco = (uint32_t)ex[2] & 0x1FF; m->sram_on = ex[3] & 1;
    for (int i = 0; i < 8; i++) m->ssf2[i] = (uint32_t)ex[4 + i] & 0x3F;
    cp(m->pad, b + k, sizeof m->pad); k += sizeof m->pad;
    int64_t t[8]; cp(t, b + k, 64);
    m->mclk_68k = t[0]; m->mclk_z80 = t[1]; m->mclk_linea = t[2]; m->lineas_hechas = (int)t[3]; m->cuadros = (uint64_t)t[4];
    /* los relojes tienen que cuadrar entre si (un estado roto podria dejar millones de lineas por recuperar) */
    if (m->lineas_hechas < 0 || m->lineas_hechas > 0x7FFFFFF) m->lineas_hechas = 0;
    {   int64_t base = (int64_t)m->lineas_hechas * MCLK_LINEA;
        if (m->mclk_68k < base - MCLK_LINEA || m->mclk_68k > base + 4 * MCLK_LINEA) m->mclk_68k = base;
        if (m->mclk_z80 < base - MCLK_LINEA || m->mclk_z80 > base + 4 * MCLK_LINEA) m->mclk_z80 = base;
        m->mclk_linea = base;
        if (m->son.mclk > base + 4 * MCLK_LINEA || m->son.mclk < base - 2 * MCLK_LINEA) m->son.mclk = base; }
    for (int i = 0; i < 2; i++) { m->pad[i].botones = botones[i]; m->pad[i].seis = seis[i]; }
    /* punteros y valores que no son del estado */
    enlaza(m);
    md_origen_pon(m, m->ti_ram, ti_v, ti_c, ti_r);                     /* SOMA_896: el rastreo sigue como estaba (o quitado) */
    m->son.frec_salida = fs; m->son.volumen = vol; m->son.n = 0;
    m->son.paso_rs = fs ? (uint32_t)(((uint64_t)53267 << 16) / (uint64_t)fs) : 0;
    if (m->cpu.ipl < 0 || m->cpu.ipl > 7) m->cpu.ipl = 0;
    m->vdp.dir &= 0xFFFF; m->vdp.codigo &= 0x3F;
    son_sanea(&m->son);
    if (m->vdp.lineas_cuadro != 262 && m->vdp.lineas_cuadro != 313) m->vdp.lineas_cuadro = m->pal ? 313 : 262;
    if (m->vdp.linea < 0 || m->vdp.linea >= 313) m->vdp.linea = 0;
    return 0;
}
