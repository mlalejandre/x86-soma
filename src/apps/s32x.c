/* SOMA_711_32X: ver s32x.h */
#include "s32x.h"

#define MCLK_LINEA 3420
static void cp(void *d, const void *o, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)o; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static struct s32x *S_(struct md *m) { return (struct s32x *)(void *)m; }
static int64_t a_sh(int64_t mclk) { return mclk * 3 / 7; }

/* ---------------------------------------------------------------- las BIOS propias */
/* el codigo de los SH-2 desde 0x200 (tests/asm/s32x_bios_711.s); los vectores se ponen en s32x_carga */
static const uint8_t BIOS_M[] = {
    0xAF, 0xFE, 0x00, 0x09, 0xD1, 0x04, 0x41, 0x10, 0x8B, 0xFD, 0xD0, 0x04, 0xC2, 0x08, 0xD1, 0x04, 0x62, 0x12, 0x42, 0x2B,
    0x00, 0x09, 0x00, 0x09, 0x00, 0x01, 0x00, 0x00, 0x4D, 0x5F, 0x4F, 0x4B, 0x22, 0x00, 0x03, 0xE0 };
static const uint8_t BIOS_S[] = {
    0xAF, 0xFE, 0x00, 0x09, 0xD1, 0x04, 0xC6, 0x08, 0x31, 0x00, 0x8B, 0xFC, 0xD0, 0x03, 0xC2, 0x09, 0xD1, 0x03, 0x62, 0x12,
    0x42, 0x2B, 0x00, 0x09, 0x4D, 0x5F, 0x4F, 0x4B, 0x53, 0x5F, 0x4F, 0x4B, 0x22, 0x00, 0x03, 0xE4 };
/* la de la 68000 desde 0xC0 (tests/asm/s32x_bios68_711.s); los vectores, en s32x_carga */
static const uint8_t BIOS_68[] = {
    0x4E, 0x71, 0x4E, 0x71, 0x4E, 0x71, 0x4E, 0x71, 0x12, 0x80, 0x02, 0x39, 0x00, 0xFE, 0x00, 0xA1, 0x51, 0x07, 0x4E, 0x75,
    0x48, 0xE7, 0x80, 0x40, 0x22, 0x7C, 0x00, 0xA1, 0x30, 0xF1, 0x70, 0x07, 0x12, 0xD8, 0x52, 0x89, 0x51, 0xC8, 0xFF, 0xFA,
    0x02, 0x39, 0x00, 0xFE, 0x00, 0xA1, 0x51, 0x07, 0x4C, 0xDF, 0x02, 0x01, 0x4E, 0x75 };
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void hace_bios(struct s32x *s)
{
    cero(s->bios68, sizeof s->bios68); cero(s->bios_m, sizeof s->bios_m); cero(s->bios_s, sizeof s->bios_s);
    for (int i = 1; i < 48; i++) pon32(s->bios68 + i * 4, i == 28 ? 0 : 0x880200u + (uint32_t)(i - 1) * 6);
    cp(s->bios68 + 0xC0, BIOS_68, sizeof BIOS_68);
    for (int i = 0; i < 80; i++) pon32(s->bios_m + i * 4, i == 1 || i == 3 ? 0x06040000u : i == 0 || i == 2 ? 0x204u : 0x200u);
    for (int i = 0; i < 128; i++) pon32(s->bios_s + i * 4, i == 1 || i == 3 ? 0x0603F800u : i == 0 || i == 2 ? 0x204u : 0x200u);
    cp(s->bios_m + 0x200, BIOS_M, sizeof BIOS_M);
    cp(s->bios_s + 0x200, BIOS_S, sizeof BIOS_S);
}

/* ---------------------------------------------------------------- tiempo e interrupciones */
/* SOMA_906_32X_JUEGOS: una direccion que no se emula (las 16 primeras distintas) */
static void raro(struct s32x *s, uint32_t a, char k)
{
    struct s32x_salud *z = &s->salud;
    for (uint32_t i = 0; i < z->raros_n && i < 16; i++) if (z->raro[i] == a && z->raro_k[i] == k) return;
    if (z->raros_n < 16) { z->raro[z->raros_n] = a; z->raro_k[z->raros_n] = k; }
    if (z->raros_n < 0xFFFFFFFFu) z->raros_n++;
}
static int64_t ahora(struct s32x *s)
{
    if (s->actual >= 0) return s->sh[s->actual].t * 7 / 3;
    return s->md.mclk_68k;
}
static void irq(struct s32x *s)
{
    for (int k = 0; k < 2; k++) {
        int p = (s->pend[k] | ((s->intctl >> k & 1) << 1)) & s->mascara[k];
        int niv = (p & 8) ? 12 : (p & 4) ? 10 : (p & 2) ? 8 : (p & 1) ? 6 : 0;
        sh2_pon_irl(&s->sh[k], niv);
    }
}
static void lanza(struct s32x *s, int bit)
{
    s->salud.irq[bit == 1 ? 0 : bit == 2 ? 1 : bit == 4 ? 2 : 3]++;         /* SOMA_906_32X_JUEGOS */
    for (int k = 0; k < 2; k++) if (s->mascara[k] & bit) s->pend[k] |= (uint8_t)bit;
    irq(s);
}

/* ---------------------------------------------------------------- PWM */
static int pwm_periodo(const struct s32x *s) { int c = s->pwm_ciclo & 0xFFF; if (c == 0) c = 4096; return c > 1 ? c - 1 : 1; }
static int pwm_mete(uint16_t *f, int *n, uint16_t v) { if (*n < 3) { f[(*n)++] = v & 0xFFF; return 0; } f[2] = v & 0xFFF; return 1; }   /* 1: estaba llena */
static int32_t pwm_nivel(const struct s32x *s, uint16_t p)
{
    int c = s->pwm_ciclo & 0xFFF; if (c < 2) c = 4096;
    int32_t v = ((int32_t)p * 2 - c) * 12000 / c;
    return v > 16000 ? 16000 : v < -16000 ? -16000 : v;
}
static void pwm_pulso(struct s32x *s)
{
    int lm = s->pwm_ctl & 3, rm = s->pwm_ctl >> 2 & 3;
    uint16_t l = 0, r = 0; int hl = 0, hr = 0;
    s->salud.pwm_pulsos++;
    if (((lm == 1 || rm == 2) && !s->pwm_nl) || ((rm == 1 || lm == 2) && !s->pwm_nr)) s->salud.pwm_vacios++;   /* SOMA_906: sin muestra */
    if (s->pwm_nl) { l = s->pwm_l[0]; s->pwm_l[0] = s->pwm_l[1]; s->pwm_l[1] = s->pwm_l[2]; s->pwm_nl--; hl = 1; }
    if (s->pwm_nr) { r = s->pwm_r[0]; s->pwm_r[0] = s->pwm_r[1]; s->pwm_r[1] = s->pwm_r[2]; s->pwm_nr--; hr = 1; }
    if (lm == 1 && hl) s->pwm_sal_l = pwm_nivel(s, l); else if (lm == 2 && hr) s->pwm_sal_l = pwm_nivel(s, r); else if (lm == 0 || lm == 3) s->pwm_sal_l = 0;
    if (rm == 1 && hr) s->pwm_sal_r = pwm_nivel(s, r); else if (rm == 2 && hl) s->pwm_sal_r = pwm_nivel(s, l); else if (rm == 0 || rm == 3) s->pwm_sal_r = 0;
    int tm = s->pwm_ctl >> 8 & 15; if (!tm) tm = 16;
    if (++s->pwm_tm >= tm) {
        s->pwm_tm = 0;
        lanza(s, 1);
        if (s->pwm_ctl & 0x80) {
            int hecho = 0;
            for (int k = 0; k < 2; k++) if (sh2_dma_activo(&s->sh[k], 1)) { int a = s->actual; s->actual = k; sh2_dreq(&s->sh[k], 1); s->actual = a; hecho = 1; }
            if (hecho) s->salud.pwm_dma++; else s->salud.pwm_sin_dma++;
        }
    }
}
static void pwm_muestras(struct s32x *s, int64_t ciclos)
{
    int frec = s->md.son.frec_salida;
    if (frec <= 0 || ciclos <= 0) return;
    uint64_t hz = s->md.pal ? 22801467u : 23011361u;
    s->pwm_frac += (uint64_t)ciclos * (uint64_t)frec;
    while (s->pwm_frac >= hz) {
        s->pwm_frac -= hz;
        /* SOMA_906_32X_JUEGOS: el condensador de la salida (paso alto de ~20 Hz): en la consola el PWM no deja pasar la continua. Sin
         * el, un juego que deja el PWM quieto lejos del centro (en 1, por ejemplo) sumaba un nivel fijo que saturaba el sonido de la
         * Mega Drive: un sonido estridente o roto. y = x - x_ant + y_ant * (1 - 1/512), con y en 1/256 (si no, se queda en +-511) */
        int32_t o2[2], x2[2] = { s->pwm_sal_l, s->pwm_sal_r };
        for (int c = 0; c < 2; c++) {
            int32_t y = (x2[c] - s->pwm_dc_x[c]) * 256 + s->pwm_dc_y[c] - (s->pwm_dc_y[c] >= 0 ? (s->pwm_dc_y[c] + 511) / 512 : -((-s->pwm_dc_y[c] + 511) / 512));
            s->pwm_dc_x[c] = x2[c]; s->pwm_dc_y[c] = y;
            int32_t v = y / 256;
            o2[c] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        }
        if (s->pwm_n < 4096) { s->pwm_buf[s->pwm_n * 2] = (int16_t)o2[0]; s->pwm_buf[s->pwm_n * 2 + 1] = (int16_t)o2[1]; s->pwm_n++; }
    }
}
static uint16_t pwm_lee(struct s32x *s, uint32_t o)
{
    switch (o & 0xE) {
    case 0x0: return s->pwm_ctl;
    case 0x2: return s->pwm_ciclo;
    case 0x4: return (uint16_t)((s->pwm_nl >= 3 ? 0x8000 : 0) | (s->pwm_nl == 0 ? 0x4000 : 0));
    case 0x6: return (uint16_t)((s->pwm_nr >= 3 ? 0x8000 : 0) | (s->pwm_nr == 0 ? 0x4000 : 0));
    case 0x8: { int n = s->pwm_nl > s->pwm_nr ? s->pwm_nl : s->pwm_nr; return (uint16_t)((n >= 3 ? 0x8000 : 0) | (s->pwm_nl == 0 && s->pwm_nr == 0 ? 0x4000 : 0)); }
    default: return 0;
    }
}
static void pwm_esc(struct s32x *s, uint32_t o, uint16_t v)
{
    switch (o & 0xE) {
    case 0x0: s->pwm_ctl = v & 0x0F8F; break;
    case 0x2: s->pwm_ciclo = v & 0xFFF; break;
    case 0x4: case 0x6: case 0x8: {                                       /* SOMA_920_32X_DATOS: lo que escribe el juego */
        struct s32x_salud *z = &s->salud; uint16_t w = v & 0xFFF;
        if (!z->pwm_escritas || w < z->pwm_min) z->pwm_min = w;
        if (!z->pwm_escritas || w > z->pwm_max) z->pwm_max = w;
        if (z->pwm_escritas && w != s->pwm_ult) z->pwm_cambios++;
        z->pwm_escritas++; s->pwm_ult = w;
        break; }
    default: break;
    }
    switch (o & 0xE) {
    case 0x4: s->salud.pwm_llenos += (uint32_t)pwm_mete(s->pwm_l, &s->pwm_nl, v); break;
    case 0x6: s->salud.pwm_llenos += (uint32_t)pwm_mete(s->pwm_r, &s->pwm_nr, v); break;
    case 0x8: s->salud.pwm_llenos += (uint32_t)(pwm_mete(s->pwm_l, &s->pwm_nl, v) | pwm_mete(s->pwm_r, &s->pwm_nr, v)); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- el VDP */
static uint8_t *fb_acceso(struct s32x *s) { return s->fb[s->fs_ve ^ 1]; }
static uint16_t vdp_lee(struct s32x *s, uint32_t o)
{
    switch (o & 0xE) {
    case 0x0: return (uint16_t)((s->vmodo & 0xC3) | (s->md.pal ? 0 : 0x8000));
    case 0x2: return s->vdesp & 1;
    case 0x4: return s->vlleno_lon & 0xFF;
    case 0x6: return s->vlleno_ini;
    case 0x8: return s->vlleno_dato;
    case 0xA: {
        int64_t d = ahora(s) - s->linea_mclk;
        int hb = d >= 2700 || d < 0;
        int pen = s->vblank || hb || !(s->vmodo & 3);
        return (uint16_t)((s->vblank ? 0x8000 : 0) | (hb ? 0x4000 : 0) | (pen ? 0x2000 : 0) | (s->fs_ve & 1)); }
    default: return 0;
    }
}
static void vdp_esc(struct s32x *s, uint32_t o, uint16_t v)
{
    switch (o & 0xE) {
    case 0x0: s->vmodo = v & 0xC3; break;
    case 0x2: s->vdesp = v & 1; break;
    case 0x4: s->vlleno_lon = v & 0xFF; break;
    case 0x6: s->vlleno_ini = v; break;
    case 0x8: {
        s->vlleno_dato = v;
        uint8_t *f = fb_acceso(s);
        uint16_t a = s->vlleno_ini;
        for (int i = 0; i <= (s->vlleno_lon & 0xFF); i++) {
            f[(uint32_t)a * 2] = (uint8_t)(v >> 8); f[(uint32_t)a * 2 + 1] = (uint8_t)v;
            a = (uint16_t)((a & 0xFF00) | ((a + 1) & 0xFF));
        }
        s->vlleno_ini = a;
        break; }
    case 0xA:
        s->fs_pide = v & 1;
        if (s->vblank || !(s->vmodo & 3)) s->fs_ve = s->fs_pide;
        break;
    default: break;
    }
}
static uint32_t rgb(uint16_t p)
{
    uint32_t r = p & 31, g = p >> 5 & 31, b = p >> 10 & 31;
    return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}
static void dibuja_linea(struct s32x *s, int y)
{
    int modo = s->vmodo & 3;
    s->salud.modos[modo]++; s->salud.pri_vista = (uint8_t)(s->vmodo >> 7 & 1);   /* SOMA_920_32X_DATOS */
    if (!modo || !s->md.vdp.pantalla) return;
    uint32_t *out = s->md.pantalla + (uint32_t)y * VDP_ANCHO;
    const uint8_t *f = s->fb[s->fs_ve];
    uint32_t dir = (uint32_t)(f[(y & 0xFF) * 2] << 8 | f[(y & 0xFF) * 2 + 1]);
    int ancho = vdp_ancho(&s->md.vdp);
    uint16_t pri = (s->vmodo & 0x80) ? 0x8000 : 0;
    uint16_t linea[320];
    if (modo == 1) {
        uint32_t b = dir * 2 + (s->vdesp & 1);
        for (int x = 0; x < 320; x++) linea[x] = s->cram[f[(b + (uint32_t)x) & 0x1FFFF]];
    } else if (modo == 2) {
        for (int x = 0; x < 320; x++) { uint32_t k = ((dir + (uint32_t)x) & 0xFFFF) * 2; linea[x] = (uint16_t)(f[k] << 8 | f[k + 1]); }
    } else {
        int x = 0, guarda = 320;
        while (x < 320 && guarda--) {
            uint32_t k = (dir & 0xFFFF) * 2; dir++;
            int n = f[k] + 1; uint16_t c = s->cram[f[k + 1]];
            while (n-- && x < 320) linea[x++] = c;
        }
        while (x < 320) linea[x++] = 0;
    }
    struct s32x_salud *z = &s->salud;                                     /* SOMA_920_32X_DATOS: como se mezcla */
    if (modo != 2) { z->c_cero = s->cram[0]; }
    for (int x = 0; x < ancho && x < 320; x++) {
        uint16_t p = linea[x];
        if (vdp_fondo[x]) { out[x] = rgb(p); z->px_fondo++; }
        else if ((p ^ pri) & 0x8000) { out[x] = rgb(p); z->px_pri++; }
        else z->px_md++;
        if (modo != 2 && p == s->cram[0] && (vdp_fondo[x] || ((p ^ pri) & 0x8000))) z->px_cero++;
    }
}

/* ---------------------------------------------------------------- la cola DREQ (68000 -> DMA de los SH-2) */
static uint16_t fifo_saca(struct s32x *s)
{
    if (!s->fifo_n) return 0;
    uint16_t v = s->fifo[s->fifo_i]; s->fifo_i = (s->fifo_i + 1) & 7; s->fifo_n--;
    if (s->dreq_lon) s->dreq_lon--;
    if (!s->dreq_lon) s->dreq = (uint16_t)(s->dreq & ~4u);
    return v;
}
static void fifo_drena(struct s32x *s)
{
    for (int k = 0; k < 2 && s->corren; k++) {
        int a = s->actual; s->actual = k;
        int guarda = 64;
        while (s->fifo_n && guarda-- && sh2_dreq(&s->sh[k], 0)) {}
        s->actual = a;
    }
}

/* ---------------------------------------------------------------- los SH-2: su bus */
static const uint8_t *rom_sh(struct s32x *s, uint32_t a)
{
    a &= 0x3FFFFF;
    return a < s->md.rom_tam ? s->md.rom + a : 0;
}
static uint16_t sis_lee(struct s32x *s, uint32_t o, int sh)    /* los registros del sistema; sh: 0/1 el SH-2, -1 la 68000 */
{
    o &= 0x3E;
    if (o >= 0x20 && o < 0x30) return s->comm[(o - 0x20) >> 1];
    if (o >= 0x30) return pwm_lee(s, o - 0x30);
    switch (o) {
    case 0x00:
        if (sh < 0) return (uint16_t)((s->adaptador & 0x8003) | 0x80);
        return (uint16_t)((s->adaptador & 0x8000) | ((s->adaptador & 1) << 9) | (s->hay_rom ? 0 : 0x100) | (s->hen ? 0x80 : 0) | s->mascara[sh]);
    case 0x02: return sh < 0 ? s->intctl : 0;
    case 0x04: return sh < 0 ? s->banco : s->hcuenta;
    case 0x06: return sh < 0 ? (uint16_t)(s->dreq | (s->fifo_n >= 8 ? 0x80 : 0)) : (uint16_t)((s->dreq & 7) | (s->fifo_n >= 8 ? 0x8000 : 0) | (s->fifo_n == 0 ? 0x4000 : 0));
    case 0x08: return (uint16_t)(s->dreq_ori >> 16);
    case 0x0A: return (uint16_t)s->dreq_ori;
    case 0x0C: return (uint16_t)(s->dreq_dst >> 16);
    case 0x0E: return (uint16_t)s->dreq_dst;
    case 0x10: return s->dreq_lon;
    case 0x12: return sh < 0 ? 0 : fifo_saca(s);
    default: return 0;
    }
}
static void suelta(struct s32x *s);
static void sis_esc(struct s32x *s, uint32_t o, uint16_t v, uint16_t m, int sh)   /* m: los bits que se escriben (byte o palabra) */
{
    o &= 0x3E;
    if (o >= 0x20 && o < 0x30) { uint16_t *c = &s->comm[(o - 0x20) >> 1]; *c = (uint16_t)((*c & ~m) | (v & m)); return; }
    if (o >= 0x30) { uint16_t ant = pwm_lee(s, o - 0x30); if (o < 0x34) ant = (o == 0x30) ? s->pwm_ctl : s->pwm_ciclo; pwm_esc(s, o - 0x30, (uint16_t)((ant & ~m) | (v & m))); return; }
    if (sh < 0) {
        switch (o) {
        case 0x00: {
            int antes = (s->adaptador & 3) == 3;
            s->adaptador = (uint16_t)((s->adaptador & ~m & 0x8003) | (v & m & 0x8003));
            int ahora_ = (s->adaptador & 3) == 3;
            if (ahora_ && !antes) suelta(s);
            if (!ahora_) s->corren = 0;
            return; }
        case 0x02: s->intctl = (uint16_t)((s->intctl & ~m) | (v & m & 3)); irq(s); return;
        case 0x04: s->banco = (uint16_t)((s->banco & ~m) | (v & m & 3)); return;
        case 0x06: s->dreq = (uint16_t)((s->dreq & ~m) | (v & m & 7)); if (!(s->dreq & 4)) { s->fifo_n = 0; s->fifo_i = 0; } return;
        case 0x08: if (m & 0xFF) s->dreq_ori = (s->dreq_ori & 0xFFFF) | (uint32_t)(v & 0xFF) << 16; return;
        case 0x0A: s->dreq_ori = (s->dreq_ori & 0xFF0000) | (s->dreq_ori & 0xFFFF & ~m) | (v & m & 0xFFFE); return;
        case 0x0C: if (m & 0xFF) s->dreq_dst = (s->dreq_dst & 0xFFFF) | (uint32_t)(v & 0xFF) << 16; return;
        case 0x0E: s->dreq_dst = (s->dreq_dst & 0xFF0000) | (s->dreq_dst & 0xFFFF & ~m) | (v & m); return;
        case 0x10: s->dreq_lon = (uint16_t)((s->dreq_lon & ~m) | (v & m & 0xFFFC)); return;
        case 0x12:
            if ((s->dreq & 4) && s->fifo_n < 8) { s->fifo[(s->fifo_i + s->fifo_n) & 7] = v; s->fifo_n++; fifo_drena(s); }
            return;
        default: return;
        }
    }
    switch (o) {
    case 0x00:
        if (m & 0xFF00) s->adaptador = (uint16_t)((s->adaptador & 0x7FFF) | (v & 0x8000));
        if (m & 0xFF) { s->hen = (v & 0x80) != 0; s->mascara[sh] = v & 15; s->pend[sh] &= (uint8_t)s->mascara[sh]; irq(s); }
        return;
    case 0x04: if (m & 0xFF) s->hcuenta = (uint8_t)v; return;
    case 0x14: return;
    case 0x16: s->pend[sh] &= 0xF7; irq(s); return;
    case 0x18: s->pend[sh] &= 0xFB; irq(s); return;
    case 0x1A: s->intctl &= (uint16_t)~(1u << sh); irq(s); return;
    case 0x1C: s->pend[sh] &= 0xFE; irq(s); return;
    default: return;
    }
}
static uint16_t sh_lee16_(struct s32x *s, uint32_t a)
{
    int k = s->actual < 0 ? 0 : s->actual;
    switch (a >> 24 & 0x1F) {
    case 0x00:
        if (a < 0x4000) return k ? (uint16_t)(s->bios_s[a & 0x3FE] << 8 | s->bios_s[(a & 0x3FE) + 1]) : (uint16_t)(s->bios_m[a & 0x7FE] << 8 | s->bios_m[(a & 0x7FE) + 1]);
        if (a < 0x4100) return sis_lee(s, a, k);
        if (a < 0x4200) return vdp_lee(s, a);
        if (a < 0x4400) return s->cram[(a >> 1) & 0xFF];
        raro(s, a, 'l'); return 0;
    case 0x02: case 0x03: { const uint8_t *p = rom_sh(s, a); return p ? (uint16_t)(p[0] << 8 | p[1]) : 0xFFFF; }
    case 0x04: { const uint8_t *f = fb_acceso(s); uint32_t i = a & 0x1FFFE; return (uint16_t)(f[i] << 8 | f[i + 1]); }
    case 0x06: { uint32_t i = a & 0x3FFFE; return (uint16_t)(s->sdram[i] << 8 | s->sdram[i + 1]); }
    default: raro(s, a, 'l'); return 0;
    }
}
static void fb_esc(struct s32x *s, uint32_t a, uint16_t v, int ocho)
{
    uint8_t *f = fb_acceso(s);
    uint32_t i = a & 0x1FFFF;
    int sobre = (a & 0x20000) != 0;
    if (ocho) { if (!sobre || v) f[i] = (uint8_t)v; return; }
    i &= ~1u;
    if (!sobre) { f[i] = (uint8_t)(v >> 8); f[i + 1] = (uint8_t)v; return; }
    if (v >> 8) f[i] = (uint8_t)(v >> 8);
    if (v & 0xFF) f[i + 1] = (uint8_t)v;
}
static void sh_esc16_(struct s32x *s, uint32_t a, uint16_t v, uint16_t m)
{
    int k = s->actual < 0 ? 0 : s->actual;
    switch (a >> 24 & 0x1F) {
    case 0x00:
        if (a >= 0x4000 && a < 0x4100) { sis_esc(s, a, v, m, k); return; }
        if (a >= 0x4100 && a < 0x4200) { if (m == 0xFFFF) vdp_esc(s, a, v); else { uint16_t o = vdp_lee(s, a); if ((a & 0xE) == 0xA) o = (uint16_t)s->fs_pide; vdp_esc(s, a, (uint16_t)((o & ~m) | (v & m))); } return; }
        if (a >= 0x4200 && a < 0x4400) { uint16_t *c = &s->cram[(a >> 1) & 0xFF]; *c = (uint16_t)((*c & ~m) | (v & m)); return; }
        raro(s, a, 'e'); return;
    case 0x04:
        if (m == 0xFFFF) fb_esc(s, a, v, 0);
        else fb_esc(s, (a & ~1u) | (m == 0x00FF ? 1u : 0u), m == 0x00FF ? (uint16_t)(v & 0xFF) : (uint16_t)(v >> 8), 1);
        return;
    case 0x06: {
        uint32_t i = a & 0x3FFFE;
        if (m & 0xFF00) s->sdram[i] = (uint8_t)(v >> 8);
        if (m & 0x00FF) s->sdram[i + 1] = (uint8_t)v;
        return; }
    case 0x02: case 0x03: return;                                        /* la ROM no se escribe (algun juego lo hace: no es raro) */
    default: raro(s, a, 'e'); return;
    }
}
static uint8_t sh_lee8(void *x, uint32_t a) { uint16_t w = sh_lee16_((struct s32x *)x, a & ~1u); return (a & 1) ? (uint8_t)w : (uint8_t)(w >> 8); }
static uint16_t sh_lee16(void *x, uint32_t a) { return sh_lee16_((struct s32x *)x, a); }
static uint32_t sh_lee32(void *x, uint32_t a) { struct s32x *s = (struct s32x *)x; return (uint32_t)sh_lee16_(s, a) << 16 | sh_lee16_(s, a + 2); }
static void sh_esc8(void *x, uint32_t a, uint8_t v) { sh_esc16_((struct s32x *)x, a & ~1u, (uint16_t)(v << 8 | v), (a & 1) ? 0x00FF : 0xFF00); }
static void sh_esc16(void *x, uint32_t a, uint16_t v) { sh_esc16_((struct s32x *)x, a, v, 0xFFFF); }
static void sh_esc32(void *x, uint32_t a, uint32_t v) { struct s32x *s = (struct s32x *)x; sh_esc16_(s, a, (uint16_t)(v >> 16), 0xFFFF); sh_esc16_(s, a + 2, (uint16_t)v, 0xFFFF); }
static int sh_espera(void *x, uint32_t a)
{
    (void)x;
    switch (a >> 24 & 0x1F) {
    case 0x00: return a >= 0x4100 ? 4 : 1;
    case 0x02: case 0x03: return 6;
    case 0x04: return 4;
    default: return 1;
    }
}
static void enlaza_sh(struct s32x *s)
{
    for (int k = 0; k < 2; k++) {
        struct sh2 *c = &s->sh[k];
        c->ctx = s; c->lee8 = sh_lee8; c->lee16 = sh_lee16; c->lee32 = sh_lee32; c->esc8 = sh_esc8; c->esc16 = sh_esc16; c->esc32 = sh_esc32;
        c->espera = sh_espera; c->otro = &s->sh[k ^ 1]; c->esclavo = k;
        for (int z = 0; z < SH2_ZONAS; z++) c->zona[z].p = 0;
        c->zona[0].ini = 0x06000000; c->zona[0].mascara = 0x3FFFF; c->zona[0].p = s->sdram; c->zona[0].escribible = 1;
        uint32_t t = 1; while (t * 2 <= s->md.rom_tam && t < 0x400000) t *= 2;
        if (s->md.rom && t >= 0x1000) { c->zona[1].ini = 0x02000000; c->zona[1].mascara = t - 1; c->zona[1].p = s->md.rom; c->zona[1].escribible = 0; }
        c->zona[2].ini = 0; c->zona[2].mascara = k ? 0x3FF : 0x7FF; c->zona[2].p = k ? s->bios_s : s->bios_m; c->zona[2].escribible = 0;
    }
}
/* el adaptador encendido y los SH-2 fuera de reset: lo que haria la BIOS de verdad, y a correr */
static void suelta(struct s32x *s)
{
    int64_t t = a_sh(ahora(s));
    enlaza_sh(s);
    for (int k = 0; k < 2; k++) { s->sh[k].t = t; s->actual = k; sh2_reinicia(&s->sh[k]); s->sh[k].gbr = 0x20004000; }
    s->actual = -1;
    const uint8_t *r = s->md.rom;
    if (r && s->md.rom_tam >= 0x400) {
        uint32_t ori = be32(r + 0x3D4) & 0x3FFFFF, dst = be32(r + 0x3D8) & 0x3FFFF, lon = be32(r + 0x3DC);
        if (lon > 0x40000) lon = 0x40000;
        for (uint32_t i = 0; i < lon && dst + i < 0x40000; i++) s->sdram[dst + i] = ori + i < s->md.rom_tam ? r[ori + i] : 0;
        s->sh[0].vbr = be32(r + 0x3E8); s->sh[1].vbr = be32(r + 0x3EC);
        s->comm[4] = (uint16_t)(r[0x18E] << 8 | r[0x18F]);
    }
    s->corren = 1;
}

/* ---------------------------------------------------------------- el bus de la 68000 */
static int con32(const struct s32x *s) { return (s->adaptador & 1) != 0; }
static uint8_t rom68(struct s32x *s, uint32_t a) { return a < s->md.rom_tam ? s->md.rom[a] : 0xFF; }
uint16_t s32x_lee16(struct md *m, uint32_t a)
{
    struct s32x *s = S_(m);
    a &= 0xFFFFFE;
    if (a < 0x100 && con32(s) && !(s->dreq & 1)) return (uint16_t)(s->bios68[a] << 8 | s->bios68[a + 1]);
    if (a >= 0x800000 && a < 0xA00000 && con32(s)) {
        if (a < 0x840000) return 0;
        if (a < 0x880000) { const uint8_t *f = fb_acceso(s); uint32_t i = a & 0x1FFFE; return (uint16_t)(f[i] << 8 | f[i + 1]); }
        uint32_t d = a < 0x900000 ? a - 0x880000 : ((uint32_t)(s->banco & 3) << 20) + (a - 0x900000);
        return (uint16_t)(rom68(s, d) << 8 | rom68(s, d + 1));
    }
    if ((a & 0xFFFF00) == 0xA15100) {
        if (a < 0xA15140) return sis_lee(s, a, -1);
        if (a >= 0xA15180 && a < 0xA151A0) return vdp_lee(s, a);
        raro(s, a, 'L'); return 0;
    }
    if (a >= 0xA15200 && a < 0xA15400) return s->cram[(a >> 1) & 0xFF];
    if (a == 0xA130EC) return 0x4D41;               /* "MARS" */
    if (a == 0xA130EE) return 0x5253;
    return md_lee16(m, a);
}
uint8_t s32x_lee8(struct md *m, uint32_t a)
{
    a &= 0xFFFFFF;
    struct s32x *s = S_(m);
    int nuestro = (a < 0x100 && con32(s)) || (a >= 0x800000 && a < 0xA00000) || (a & 0xFFFF00) == 0xA15100 || (a >= 0xA15200 && a < 0xA15400) || (a & 0xFFFFFC) == 0xA130EC;
    if (!nuestro) return md_lee8(m, a);
    uint16_t w = s32x_lee16(m, a & ~1u);
    return (a & 1) ? (uint8_t)w : (uint8_t)(w >> 8);
}
static void esc68(struct md *m, uint32_t a, uint16_t v, uint16_t msk)
{
    struct s32x *s = S_(m);
    if (a < 0x100 && con32(s) && !(s->dreq & 1)) {
        if ((a & 0xFC) == 0x70) { if (msk & 0xFF00) s->bios68[a] = (uint8_t)(v >> 8); if (msk & 0xFF) s->bios68[a + 1] = (uint8_t)v; }
        return;
    }
    if (a >= 0x840000 && a < 0x880000) {
        if (msk == 0xFFFF) fb_esc(s, a, v, 0); else fb_esc(s, a | (msk == 0xFF ? 1u : 0u), msk == 0xFF ? (uint16_t)(v & 0xFF) : (uint16_t)(v >> 8), 1);
        return;
    }
    if (a < 0xA00000 && a >= 0x800000) return;
    if (a < 0xA15140) { sis_esc(s, a, v, msk, -1); return; }
    if (a >= 0xA15180 && a < 0xA151A0) { if (msk == 0xFFFF) vdp_esc(s, a, v); else { uint16_t o = vdp_lee(s, a); if ((a & 0xE) == 0xA) o = (uint16_t)s->fs_pide; vdp_esc(s, a, (uint16_t)((o & ~msk) | (v & msk))); } return; }
    if (a >= 0xA15200 && a < 0xA15400) { uint16_t *c = &s->cram[(a >> 1) & 0xFF]; *c = (uint16_t)((*c & ~msk) | (v & msk)); return; }
    if ((a & 0xFFFF00) == 0xA15100) raro(s, a, 'E');                       /* SOMA_906_32X_JUEGOS */
}
static int es_nuestro_esc(const struct s32x *s, uint32_t a)
{
    return (a < 0x100 && con32(s)) || (a >= 0x800000 && a < 0xA00000) || (a & 0xFFFF00) == 0xA15100 || (a >= 0xA15200 && a < 0xA15400);
}
void s32x_esc16(struct md *m, uint32_t a, uint16_t v)
{
    a &= 0xFFFFFE;
    if (!es_nuestro_esc(S_(m), a)) { md_esc16(m, a, v); return; }
    esc68(m, a, v, 0xFFFF);
}
void s32x_esc8(struct md *m, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    if (!es_nuestro_esc(S_(m), a)) { md_esc8(m, a, v); return; }
    esc68(m, a & ~1u, (uint16_t)(v << 8 | v), (a & 1) ? 0x00FF : 0xFF00);
}

/* ---------------------------------------------------------------- los tramos y las lineas */
static void corre_sh(struct s32x *s, int64_t hasta)
{
    for (int k = 0; k < 2; k++) {
        s->actual = k;
        if (s->corren) sh2_corre(&s->sh[k], hasta); else s->sh[k].t = hasta;
    }
    s->actual = -1;
}
static void tramo(struct md *m, int64_t mclk)
{
    struct s32x *s = S_(m);
    int64_t meta = a_sh(mclk);
    int guarda = 4096;
    for (;;) {
        int64_t t = s->sh[0].t < s->sh[1].t ? s->sh[0].t : s->sh[1].t;
        if (t >= meta || !guarda--) break;
        int64_t h = meta;
        int pwm_on = (s->pwm_ctl & 15) != 0 && (s->pwm_ctl & 3) != 3;
        if (pwm_on && s->pwm_sig <= t) s->pwm_sig = t + pwm_periodo(s);
        if (pwm_on && s->pwm_sig < h) h = s->pwm_sig;
        int64_t desde = s->sh[0].t;
        corre_sh(s, h);
        pwm_muestras(s, h - desde);
        if (pwm_on && h == s->pwm_sig) { pwm_pulso(s); s->pwm_sig += pwm_periodo(s); }
        if (!pwm_on) s->pwm_sig = h;
    }
    if (s->fifo_n) fifo_drena(s);
}
static void linea(struct md *m, int l, int alto)
{
    struct s32x *s = S_(m);
    s->linea_mclk = (int64_t)m->lineas_hechas * MCLK_LINEA;
    if (l == 0) s->vblank = 0;
    if (l < alto) dibuja_linea(s, l);
    if (l == alto) {
        s->vblank = 1;
        s->fs_ve = s->fs_pide;
        lanza(s, 8);
    }
    if (l < alto || s->hen) { if (--s->hcont < 0) { s->hcont = s->hcuenta; lanza(s, 4); } }
    else s->hcont = s->hcuenta;
}
static const struct md_ext EXT = { s32x_lee8, s32x_lee16, s32x_esc8, s32x_esc16, tramo, linea, 0 };

/* ---------------------------------------------------------------- carga, reinicio, cuadro */
int s32x_es_rom(const uint8_t *c, uint32_t n)
{
    static const char M[] = "SEGA 32X";
    if (n < 0x108) return 0;
    int si = 1;
    for (int i = 0; i < 8; i++) if (c[0x100 + i] != (uint8_t)M[i]) si = 0;
    if (si) return 1;
    /* SOMA_906_32X_JUEGOS: no todos dicen "SEGA 32X" (los hechos con el kit de Chilly Willy dicen "SEGA GENESIS"); todos arrancan en
     * el codigo de arranque estandar del 32X, en 0x3F0: el vector de arranque de la 68000 lo dice (con "SEGA" en la cabecera) */
    return c[0x100] == 'S' && c[0x101] == 'E' && c[0x102] == 'G' && c[0x103] == 'A' && c[4] == 0 && c[5] == 0 && c[6] == 0x03 && c[7] == 0xF0;
}
void s32x_reinicia(struct s32x *s)
{
    s->md.ext = &EXT;
    s->adaptador = 2; s->corren = 0; s->actual = -1; s->dreq = 0;          /* antes que la 68000 lea sus vectores: los del cartucho */
    md_reinicia(&s->md);
    cero(s->sdram, sizeof s->sdram); cero(s->fb, sizeof s->fb); cero(s->cram, sizeof s->cram);
    hace_bios(s);
    s->adaptador = 2; s->intctl = 0; s->banco = 0; s->dreq = 0; s->dreq_ori = s->dreq_dst = 0; s->dreq_lon = 0;
    s->fifo_n = s->fifo_i = 0;
    cero(s->comm, sizeof s->comm);
    s->mascara[0] = s->mascara[1] = 0; s->hen = 0; s->hcuenta = 0; s->hcont = 0; s->pend[0] = s->pend[1] = 0;
    s->vmodo = 0; s->vdesp = 0; s->vlleno_lon = s->vlleno_ini = s->vlleno_dato = 0; s->fs_ve = s->fs_pide = 0; s->vblank = 0; s->linea_mclk = 0;
    s->pwm_ctl = 0; s->pwm_ciclo = 0; s->pwm_nl = s->pwm_nr = 0; s->pwm_tm = 0; s->pwm_sig = 0; s->pwm_sal_l = s->pwm_sal_r = 0; s->pwm_frac = 0;
    s->pwm_n = 0;
    cero(&s->salud, sizeof s->salud); cero(s->pwm_dc_x, sizeof s->pwm_dc_x); cero(s->pwm_dc_y, sizeof s->pwm_dc_y);   /* SOMA_906 */
    s->corren = 0; s->actual = -1;
    enlaza_sh(s);
    for (int k = 0; k < 2; k++) { s->sh[k].t = 0; s->actual = k; sh2_reinicia(&s->sh[k]); }
    s->actual = -1;
    irq(s);
}
int s32x_carga(struct s32x *s, uint8_t *rom, uint32_t tam, int region)
{
    s->md.ext = &EXT; s->adaptador = 2; s->dreq = 0; s->actual = -1; s->corren = 0;
    if (md_carga(&s->md, rom, tam, region)) return -1;
    if (s->md.rom_tam > S32X_ROM_MAX) return -1;
    s->hay_rom = 1;
    s32x_reinicia(s);
    return 0;
}
void s32x_cuadro(struct s32x *s)
{
    md_cuadro(&s->md);
    s->salud.cuadros++;                                                  /* SOMA_906_32X_JUEGOS */
    /* los SH-2 no se quedan atras ni por delante de la 68000 */
    int64_t base = a_sh((int64_t)s->md.lineas_hechas * MCLK_LINEA);
    for (int k = 0; k < 2; k++) if (s->sh[k].t < base - 100000 || s->sh[k].t > base + 100000) s->sh[k].t = base;
}
void s32x_pon_salida(struct s32x *s, int frec) { son_pon_salida(&s->md.son, frec); s->pwm_n = 0; s->pwm_frac = 0; }
int s32x_saca(struct s32x *s, int16_t *o, int max)
{
    int n = son_saca(&s->md.son, o, max);
    int k = n < s->pwm_n ? n : s->pwm_n;
    for (int i = 0; i < n; i++) {
        int j = i < k ? i : s->pwm_n - 1;
        int32_t l = o[i * 2], r = o[i * 2 + 1];
        s->salud.md_sal_suma += (uint64_t)(l < 0 ? -l : l) + (uint64_t)(r < 0 ? -r : r);   /* SOMA_920_32X_DATOS */
        if (j >= 0) { int32_t pl = s->pwm_buf[j * 2], pr = s->pwm_buf[j * 2 + 1]; s->salud.pwm_sal_suma += (uint64_t)(pl < 0 ? -pl : pl) + (uint64_t)(pr < 0 ? -pr : pr); l += pl; r += pr; }
        s->salud.sal_n += 2;
        o[i * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        o[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    int resto = s->pwm_n - k;
    if (resto > 1024) { k += resto - 1024; resto = 1024; }       /* no dejar que se acumule retraso */
    for (int i = 0; i < resto * 2; i++) s->pwm_buf[i] = s->pwm_buf[k * 2 + i];
    s->pwm_n = resto;
    return n;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_MAGIA 0x33325831u              /* "32X1" */
#define EST_PROPIO ((uint32_t)(__builtin_offsetof(struct s32x, pwm_buf) - __builtin_offsetof(struct s32x, sdram)))
uint32_t s32x_estado_tam(void) { return 8 + md_estado_tam() + 2 * SH2_ESTADO + EST_PROPIO; }
uint32_t s32x_estado_guarda(const struct s32x *s, uint8_t *b, uint32_t cap)
{
    if (cap < s32x_estado_tam()) return 0;
    uint32_t mag = EST_MAGIA, tam = s32x_estado_tam(), k = 8;
    cp(b, &mag, 4); cp(b + 4, &tam, 4);
    k += md_estado_guarda(&s->md, b + k, cap - k);
    cp(b + k, &s->sh[0], SH2_ESTADO); k += SH2_ESTADO;
    cp(b + k, &s->sh[1], SH2_ESTADO); k += SH2_ESTADO;
    cp(b + k, s->sdram, EST_PROPIO); k += EST_PROPIO;
    return k;
}
int s32x_estado_carga(struct s32x *s, const uint8_t *b, uint32_t n)
{
    uint32_t mag, tam;
    if (n < 8) return -1;
    cp(&mag, b, 4); cp(&tam, b + 4, 4);
    if (mag != EST_MAGIA || tam != s32x_estado_tam() || n < tam) return -1;
    uint32_t k = 8;
    s->md.ext = &EXT;
    if (md_estado_carga(&s->md, b + k, md_estado_tam())) return -1;
    k += md_estado_tam();
    cp(&s->sh[0], b + k, SH2_ESTADO); k += SH2_ESTADO;
    cp(&s->sh[1], b + k, SH2_ESTADO); k += SH2_ESTADO;
    cp(s->sdram, b + k, EST_PROPIO);
    /* sanear */
    s->actual = -1; s->fifo_i &= 7; if (s->fifo_n < 0 || s->fifo_n > 8) s->fifo_n = 0;
    if (s->pwm_nl < 0 || s->pwm_nl > 3) s->pwm_nl = 0;
    if (s->pwm_nr < 0 || s->pwm_nr > 3) s->pwm_nr = 0;
    s->fs_ve &= 1; s->fs_pide &= 1; s->mascara[0] &= 15; s->mascara[1] &= 15; s->banco &= 3;
    s->pwm_n = 0;
    enlaza_sh(s);
    int64_t base = a_sh((int64_t)s->md.lineas_hechas * MCLK_LINEA);
    for (int k2 = 0; k2 < 2; k2++) { if (s->sh[k2].t < base - 100000 || s->sh[k2].t > base + 100000) s->sh[k2].t = base; sh2_sanea(&s->sh[k2]); }
    if (s->pwm_sig < base - 100000 || s->pwm_sig > base + 100000) s->pwm_sig = base;
    s->pwm_frac = 0;                                                      /* SOMA_917_PARTIDAS_SEGURAS: lo que sobra entre dos muestras; enorme, un bucle sin fin */
    {   int64_t lm = (int64_t)s->md.lineas_hechas * MCLK_LINEA;          /* SOMA_917: el principio de la linea, con el reloj de la 68000 */
        if (s->linea_mclk < lm - 4 * MCLK_LINEA || s->linea_mclk > lm + 4 * MCLK_LINEA) s->linea_mclk = lm; }
    irq(s);
    return 0;
}

/* ---------------------------------------------------------------- SOMA_906_32X_JUEGOS: lo que se vio al emular, en texto */
static void ts_(char *o, uint32_t cap, uint32_t *p, const char *t) { while (*t && *p + 1u < cap) o[(*p)++] = *t++; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
static void tn_(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char b[12]; int n = 0; do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n && *p + 1u < cap) o[(*p)++] = b[--n]; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
static void th_(char *o, uint32_t cap, uint32_t *p, uint32_t v) { ts_(o, cap, p, "0x"); for (int i = 7; i >= 0 && *p + 1u < cap; i--) o[(*p)++] = "0123456789ABCDEF"[v >> (i * 4) & 15u]; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
uint32_t s32x_salud_txt(const struct s32x *s, char *o, uint32_t cap)
{
    uint32_t p = 0;
    const struct s32x_salud *z = &s->salud;
    if (cap) o[0] = 0;
    ts_(o, cap, &p, "# emulacion.txt: lo que vio el emulador del 32X al jugar (SOMA_906)\ncuadros: "); tn_(o, cap, &p, z->cuadros);
    ts_(o, cap, &p, "\nlos SH-2 sueltos: "); ts_(o, cap, &p, s->corren ? "si" : "NO (la 68000 no encendio el adaptador o no los solto)");
    for (int k = 0; k < 2; k++) {
        ts_(o, cap, &p, k ? "\nesclavo: PC " : "\nmaestro: PC "); th_(o, cap, &p, s->sh[k].pc);
        ts_(o, cap, &p, ", instrucciones ilegales "); tn_(o, cap, &p, s->sh[k].ilegales);
        if (s->sh[k].ilegales) { ts_(o, cap, &p, " (la ultima en "); th_(o, cap, &p, s->sh[k].pc_ilegal); ts_(o, cap, &p, ")"); }
    }
    ts_(o, cap, &p, "\n68000: PC "); th_(o, cap, &p, s->md.cpu.pc);
    ts_(o, cap, &p, "\nregistros de comunicacion:");
    for (int i = 0; i < 8; i++) { ts_(o, cap, &p, " "); th_(o, cap, &p, s->comm[i]); }
    ts_(o, cap, &p, "\ninterrupciones lanzadas: V "); tn_(o, cap, &p, z->irq[3]); ts_(o, cap, &p, ", H "); tn_(o, cap, &p, z->irq[2]);
    ts_(o, cap, &p, ", CMD "); tn_(o, cap, &p, z->irq[1]); ts_(o, cap, &p, ", PWM "); tn_(o, cap, &p, z->irq[0]);
    ts_(o, cap, &p, "\nPWM: control "); th_(o, cap, &p, s->pwm_ctl); ts_(o, cap, &p, ", ciclo "); tn_(o, cap, &p, s->pwm_ciclo);
    ts_(o, cap, &p, ", pulsos "); tn_(o, cap, &p, z->pwm_pulsos); ts_(o, cap, &p, " (sin muestra en la cola "); tn_(o, cap, &p, z->pwm_vacios);
    ts_(o, cap, &p, "), escrituras con la cola llena "); tn_(o, cap, &p, z->pwm_llenos); ts_(o, cap, &p, ", peticiones de DMA atendidas ");
    tn_(o, cap, &p, z->pwm_dma); ts_(o, cap, &p, " y sin DMA preparada "); tn_(o, cap, &p, z->pwm_sin_dma);
    /* SOMA_920_32X_DATOS */
    ts_(o, cap, &p, "\nPWM, lo que escribe el juego: "); tn_(o, cap, &p, z->pwm_escritas); ts_(o, cap, &p, " muestras, de ");
    tn_(o, cap, &p, z->pwm_min); ts_(o, cap, &p, " a "); tn_(o, cap, &p, z->pwm_max); ts_(o, cap, &p, ", cambian "); tn_(o, cap, &p, z->pwm_cambios);
    ts_(o, cap, &p, "\nsonido que sale (media de |muestra|): PWM "); tn_(o, cap, &p, z->sal_n ? (uint32_t)(z->pwm_sal_suma / z->sal_n) : 0);
    ts_(o, cap, &p, ", Mega Drive "); tn_(o, cap, &p, z->sal_n ? (uint32_t)(z->md_sal_suma / z->sal_n) : 0); ts_(o, cap, &p, " (de "); tn_(o, cap, &p, z->sal_n / 2); ts_(o, cap, &p, " muestras)");
    ts_(o, cap, &p, "\nimagen del 32X, lineas por modo: apagado "); tn_(o, cap, &p, z->modos[0]); ts_(o, cap, &p, ", paleta "); tn_(o, cap, &p, z->modos[1]);
    ts_(o, cap, &p, ", directo "); tn_(o, cap, &p, z->modos[2]); ts_(o, cap, &p, ", RLE "); tn_(o, cap, &p, z->modos[3]); ts_(o, cap, &p, z->pri_vista ? "; PRI puesto" : "; PRI quitado");
    {   uint64_t t = z->px_fondo + z->px_pri + z->px_md; if (!t) t = 1;
        ts_(o, cap, &p, "\npuntos (de cada 1000): 32X sobre el fondo de la Mega Drive "); tn_(o, cap, &p, (uint32_t)(z->px_fondo * 1000 / t));
        ts_(o, cap, &p, ", 32X delante por prioridad "); tn_(o, cap, &p, (uint32_t)(z->px_pri * 1000 / t));
        ts_(o, cap, &p, ", Mega Drive "); tn_(o, cap, &p, (uint32_t)(z->px_md * 1000 / t));
        ts_(o, cap, &p, "; del 32X con su color 0 ("); th_(o, cap, &p, z->c_cero); ts_(o, cap, &p, "): "); tn_(o, cap, &p, (uint32_t)(z->px_cero * 1000 / t)); }
    ts_(o, cap, &p, "\ndirecciones que no se emulan: "); tn_(o, cap, &p, z->raros_n);
    for (uint32_t i = 0; i < z->raros_n && i < 16; i++) {
        ts_(o, cap, &p, i ? ", " : " (");
        ts_(o, cap, &p, z->raro_k[i] == 'l' ? "SH-2 lee " : z->raro_k[i] == 'e' ? "SH-2 escribe " : z->raro_k[i] == 'L' ? "68000 lee " : "68000 escribe ");
        th_(o, cap, &p, z->raro[i]);
    }
    if (z->raros_n) ts_(o, cap, &p, z->raros_n > 16 ? ", ...)" : ")");
    ts_(o, cap, &p, "\n");
    return p;
}
/* para las pruebas (tests/test_32x_906.c): una peticion de DMA de pedido propio en el SH-2 k, como si se escribiera CHCR */
void s32x_prueba_dma(struct s32x *s, int k, int canal);
void s32x_prueba_dma(struct s32x *s, int k, int canal)
{
    s->actual = k;
    sh2_esc32(&s->sh[k], canal ? 0xFFFFFF9Cu : 0xFFFFFF8Cu, s->sh[k].chcr[canal]);
    s->actual = -1;
}
