/* SOMA_736_AMSTRAD_CPC: ver cpc.h */
#include "cpc.h"
#include <stddef.h>

#define EST_MAGIA 0x31435043u              /* "CPC1" */
#define VS_A_IMAGEN 36                     /* lineas del monitor desde el VSYNC hasta la primera que se ve */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- colores: los 32 codigos de la Gate Array (27 distintos) */
uint32_t cpc_color(int k)
{
    static const uint32_t C[32] = {
        0x808080, 0x808080, 0x00FF80, 0xFFFF80, 0x000080, 0xFF0080, 0x008080, 0xFF8080,
        0xFF0080, 0xFFFF80, 0xFFFF00, 0xFFFFFF, 0xFF0000, 0xFF00FF, 0xFF8000, 0xFF80FF,
        0x000080, 0x00FF80, 0x00FF00, 0x00FFFF, 0x000000, 0x0000FF, 0x008000, 0x0080FF,
        0x800080, 0x80FF80, 0x80FF00, 0x80FFFF, 0x800000, 0x8000FF, 0x808000, 0x8080FF };
    return C[k & 31];
}
/* los puntos de cada byte en cada modo (el numero de pluma) */
static uint8_t M0[256][2], M1[256][4];
static void tablas(void)
{
    static int hecho; if (hecho) return;
    for (int b = 0; b < 256; b++) {
        for (int p = 0; p < 2; p++) {
            int s = 1 - p;                                                 /* el punto 0 en los bits 7 5 3 1, el 1 en 6 4 2 0 */
            M0[b][p] = (uint8_t)(((b >> (6 + s)) & 1) | (((b >> (2 + s)) & 1) << 1) | (((b >> (4 + s)) & 1) << 2) | (((b >> s) & 1) << 3));
        }
        for (int p = 0; p < 4; p++) M1[b][p] = (uint8_t)(((b >> (7 - p)) & 1) | (((b >> (3 - p)) & 1) << 1));
    }
    hecho = 1;
}

/* ---------------------------------------------------------------- memoria */
static const uint8_t BANCOS[8][4] = { { 0, 1, 2, 3 }, { 0, 1, 2, 7 }, { 4, 5, 6, 7 }, { 0, 3, 2, 7 },
                                      { 0, 4, 2, 3 }, { 0, 5, 2, 3 }, { 0, 6, 2, 3 }, { 0, 7, 2, 3 } };
uint8_t cpc_lee(struct cpc *c, uint16_t a)
{
    int s = a >> 14;
    if (s == 0 && !(c->rmr & 4)) return c->os[a];
    if (s == 3 && !(c->rmr & 8)) return (c->rom_arriba == 7 && c->amsdos ? c->amsdos : c->basic)[a & 0x3FFF];
    return c->ram[(uint32_t)BANCOS[c->ram_cfg & 7][s] * 0x4000u + (a & 0x3FFFu)];
}
int cpc_vista(const struct cpc *c, uint16_t a)
{
    int s = a >> 14;
    if ((s == 0 && !(c->rmr & 4)) || (s == 3 && !(c->rmr & 8))) return -2;
    return c->ram[(uint32_t)BANCOS[c->ram_cfg & 7][s] * 0x4000u + (a & 0x3FFFu)];
}
void cpc_esc(struct cpc *c, uint16_t a, uint8_t v) { c->ram[(uint32_t)BANCOS[c->ram_cfg & 7][a >> 14] * 0x4000u + (a & 0x3FFFu)] = v; }

/* ---------------------------------------------------------------- el teclado y el tecleo del arranque */
/* la tecla de la matriz (fila * 8 + bit) de cada caracter que se teclea solo; 0x80: con mayusculas */
static uint8_t tecla_de(char ch)
{
    static const uint8_t LET[26] = { 69, 54, 62, 61, 58, 53, 52, 44, 35, 45, 37, 36, 38, 46, 34, 27, 67, 50, 60, 51, 42, 55, 59, 63, 43, 71 };
    static const uint8_t DIG[10] = { 32, 64, 65, 57, 56, 49, 48, 41, 40, 33 };
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch >= 'A' && ch <= 'Z') return LET[ch - 'A'];
    if (ch >= '0' && ch <= '9') return DIG[ch - '0'];
    switch (ch) {
    case '"': return 0x80 | 65;
    case '|': return 0x80 | 26;
    case '.': return 31;
    case ' ': return 47;
    case ':': return 29;
    case '-': return 25;
    case '\n': return 18;
    default: return 0xFF;
    }
}
#define TECLEA_DESDE 110                   /* cuadros: el sistema ya ha escrito "Ready" */
static int tecleando(const struct cpc *c, uint8_t *t)
{
    if (!c->teclea[0] || c->teclea_t < TECLEA_DESDE) return 0;
    uint32_t k = (c->teclea_t - TECLEA_DESDE) / 4, f = (c->teclea_t - TECLEA_DESDE) % 4;
    if (k >= (uint32_t)c->teclea_pos || f >= 2) return 0;              /* teclea_pos: los caracteres que hay */
    *t = tecla_de(c->teclea[k]);
    return *t != 0xFF;
}
static uint8_t fila(struct cpc *c, int f)
{
    if (f > 9) return 0xFF;
    uint8_t v = c->teclado[f];
    if (f == 9) v |= (uint8_t)(c->joy[0] & 0x3F);
    if (f == 6) v |= (uint8_t)(c->joy[1] & 0x3F);
    uint8_t t;
    if (tecleando(c, &t)) {
        if ((t & 0x7F) >> 3 == f) v |= (uint8_t)(1 << (t & 7));
        if ((t & 0x80) && f == 2) v |= 0x20;                           /* SHIFT */
    }
    return (uint8_t)~v;
}
/* las teclas del PC (los codigos de teclado_pulsada) en la matriz; Esc, Tab y F5-F8 son de la ventana */
static uint8_t TECLA[256];
static void prepara_teclas(void)
{
    static int hecho; if (hecho) return;
    for (int i = 0; i < 256; i++) TECLA[i] = 0xFF;
    static const uint8_t P[][2] = {
        { 0x02, 64 }, { 0x03, 65 }, { 0x04, 57 }, { 0x05, 56 }, { 0x06, 49 }, { 0x07, 48 }, { 0x08, 41 }, { 0x09, 40 }, { 0x0A, 33 }, { 0x0B, 32 },
        { 0x0C, 25 }, { 0x0D, 24 }, { 0x0E, 79 },
        { 0x10, 67 }, { 0x11, 59 }, { 0x12, 58 }, { 0x13, 50 }, { 0x14, 51 }, { 0x15, 43 }, { 0x16, 42 }, { 0x17, 35 }, { 0x18, 34 }, { 0x19, 27 },
        { 0x1A, 26 }, { 0x1B, 17 }, { 0x1C, 18 }, { 0x1D, 23 }, { 0x9D, 23 },
        { 0x1E, 69 }, { 0x1F, 60 }, { 0x20, 61 }, { 0x21, 53 }, { 0x22, 52 }, { 0x23, 44 }, { 0x24, 45 }, { 0x25, 37 }, { 0x26, 36 },
        { 0x27, 29 }, { 0x28, 28 }, { 0x2B, 19 }, { 0x2A, 21 }, { 0x36, 21 }, { 0x29, 22 }, { 0x56, 22 },
        { 0x2C, 71 }, { 0x2D, 63 }, { 0x2E, 62 }, { 0x2F, 55 }, { 0x30, 54 }, { 0x31, 46 }, { 0x32, 38 }, { 0x33, 39 }, { 0x34, 31 }, { 0x35, 30 },
        { 0x39, 47 }, { 0x3A, 70 },
        { 0x43, 66 }, { 0x44, 68 }, { 0x57, 9 }, { 0x38, 9 }, { 0xB8, 9 }, { 0xD3, 16 },            /* F9 ESC, F10 TAB, F11 y Alt COPY, Supr CLR */
        { 0xC8, 0 }, { 0xCD, 1 }, { 0xD0, 2 }, { 0xCB, 8 },
        { 0x52, 15 }, { 0x4F, 13 }, { 0x50, 14 }, { 0x51, 5 }, { 0x4B, 20 }, { 0x4C, 12 }, { 0x4D, 4 }, { 0x47, 10 }, { 0x48, 11 }, { 0x49, 3 },
        { 0x53, 7 }, { 0x9C, 6 } };
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) TECLA[P[i][0]] = P[i][1];
    hecho = 1;
}
void cpc_teclas_pc(struct cpc *c, const uint8_t *pul)
{
    prepara_teclas();
    for (int f = 0; f < 10; f++) c->teclado[f] = 0;
    for (int k = 0; k < 256; k++)
        if ((pul[k >> 3] >> (k & 7)) & 1) { uint8_t t = TECLA[k]; if (t != 0xFF) c->teclado[t >> 3] |= (uint8_t)(1 << (t & 7)); }
}

/* ---------------------------------------------------------------- puertos */
static void psg_ctl(struct cpc *c)
{
    switch (c->ppi_c >> 6) {
    case 2: ay_escribe(&c->psg, c->ppi_a); break;
    case 3: ay_dir(&c->psg, c->ppi_a); break;
    default: break;
    }
}
static void ga_esc(struct cpc *c, uint8_t v)
{
    switch (v >> 6) {
    case 0: c->pluma = (uint8_t)(v & 0x10 ? 16 : v & 15); break;
    case 1: c->paleta[c->pluma] = v & 0x1F; break;
    case 2: c->rmr = v & 0x1F; if (v & 0x10) { c->cuenta_int = 0; c->z.irq = 0; } break;
    default: c->ram_cfg = v & 7; break;
    }
}
static void crtc_esc(struct cpc *c, uint8_t v)
{
    static const uint8_t MASK[18] = { 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0x1F, 0x7F, 0x7F, 0xFF, 0x1F, 0x7F, 0x1F, 0x3F, 0xFF, 0x3F, 0xFF, 0x3F, 0xFF };
    if (c->crtc_sel < 18) c->crtc[c->crtc_sel] = v & MASK[c->crtc_sel];
}
uint8_t cpc_ent(struct cpc *c, uint16_t p)
{
    uint8_t v = 0xFF;
    if (!(p & 0x4000) && ((p >> 8) & 3) == 3) v = c->crtc_sel >= 14 && c->crtc_sel < 18 ? c->crtc[c->crtc_sel] : 0;
    if (!(p & 0x0800)) {
        switch ((p >> 8) & 3) {
        case 0:
            if (!(c->ppi_ctrl & 0x10)) v = c->ppi_a;
            else if ((c->ppi_c >> 6) == 1) v = c->psg.dir == 14 ? fila(c, c->ppi_c & 15) : c->psg.dir == 15 ? 0xFF : ay_lee_reg(&c->psg);
            break;
        case 1: v = (uint8_t)(0x5E | (c->vs_lineas > 0 ? 1 : 0)); break;   /* Amstrad, 50 Hz, sin impresora, VSYNC */
        case 2: v = c->ppi_c; break;
        default: break;
        }
    }
    if (!(p & 0x0480) && (p & 0x100)) v = (p & 1) ? cpc_fdc_lee(c) : cpc_fdc_estado(c);
    return v;
}
void cpc_sal(struct cpc *c, uint16_t p, uint8_t v)
{
    if ((p & 0xC000) == 0x4000) ga_esc(c, v);
    if (!(p & 0x4000)) { int f = (p >> 8) & 3; if (f == 0) c->crtc_sel = v & 31; else if (f == 1) crtc_esc(c, v); }
    if (!(p & 0x2000)) c->rom_arriba = v;
    if (!(p & 0x0800)) {
        switch ((p >> 8) & 3) {
        case 0: c->ppi_a = v; psg_ctl(c); break;
        case 2: c->ppi_c = v; psg_ctl(c); break;
        case 3:
            if (v & 0x80) { c->ppi_ctrl = v; c->ppi_a = 0; c->ppi_c = 0; }
            else { int b = (v >> 1) & 7; if (v & 1) c->ppi_c |= (uint8_t)(1 << b); else c->ppi_c &= (uint8_t)~(1 << b); psg_ctl(c); }
            break;
        default: break;
        }
    }
    if (!(p & 0x0480)) { if (!(p & 0x100)) c->fdc.motor = v & 1; else if (p & 1) cpc_fdc_escribe(c, v); }
}
static uint8_t z_lee(void *x, uint16_t a) { return cpc_lee((struct cpc *)x, a); }
static void z_esc(void *x, uint16_t a, uint8_t v) { cpc_esc((struct cpc *)x, a, v); }
static uint8_t z_ent(void *x, uint16_t p) { return cpc_ent((struct cpc *)x, p); }
static void z_sal(void *x, uint16_t p, uint8_t v) { cpc_sal((struct cpc *)x, p, v); }
static void engancha(struct cpc *c) { c->z.ctx = c; c->z.lee = z_lee; c->z.esc = z_esc; c->z.ent = z_ent; c->z.sal = z_sal; c->z.bus_irq = 0xFF; }

/* ---------------------------------------------------------------- la imagen: una linea del monitor */
static void pinta_linea(struct cpc *c, uint32_t *o)
{
    uint32_t col[17];
    for (int i = 0; i < 17; i++) col[i] = cpc_color(c->paleta[i]);
    int vis = !c->en_ajuste && c->vcc < c->crtc[6];
    int r1 = c->crtc[1], r0 = c->crtc[0], desp = (int)c->crtc[2] - 46;
    int modo = c->modo & 3;
    for (int k = 0; k < 48; k++, o += 8) {
        int hcc = k - 4 + desp;
        if (hcc < 0) hcc += r0 + 1;                                    /* el final de la linea anterior (el borde de la izquierda) */
        int hsw = c->crtc[3] & 15; if (!hsw) hsw = 16;
        if (hcc < 0 || hcc > r0 || (hcc >= c->crtc[2] && hcc < c->crtc[2] + hsw)) { for (int i = 0; i < 8; i++) o[i] = 0; continue; }   /* el HSYNC: negro */
        if (!vis || hcc >= r1) { for (int i = 0; i < 8; i++) o[i] = col[16]; continue; }
        uint32_t ma = (uint32_t)(c->ma_fila + hcc) & 0x3FFFu;
        uint32_t a = ((ma & 0x3000u) << 2) | ((uint32_t)(c->rc & 7) << 11) | ((ma & 0x3FFu) << 1);
        for (int b = 0; b < 2; b++) {
            uint8_t v = c->ram[(a | (uint32_t)b) & 0xFFFFu]; uint32_t *q = o + b * 4;
            switch (modo) {
            case 1: for (int i = 0; i < 4; i++) q[i] = col[M1[v][i]]; break;
            case 2:                                                        /* 8 puntos en 4: la media de cada dos */
                for (int i = 0; i < 4; i++) {
                    uint32_t x = col[(v >> (7 - 2 * i)) & 1], y = col[(v >> (6 - 2 * i)) & 1];
                    q[i] = x == y ? x : (((x & 0xFEFEFEu) >> 1) + ((y & 0xFEFEFEu) >> 1));
                }
                break;
            case 3: q[0] = q[1] = col[M0[v][0] & 3]; q[2] = q[3] = col[M0[v][1] & 3]; break;
            default: q[0] = q[1] = col[M0[v][0]]; q[2] = q[3] = col[M0[v][1]]; break;
            }
        }
    }
}

/* ---------------------------------------------------------------- una linea: 64 microsegundos */
static void cuadro_crtc(struct cpc *c) { c->vcc = 0; c->rc = 0; c->en_ajuste = 0; c->ajuste = 0; c->ma_fila = (uint16_t)(((c->crtc[12] << 8) | c->crtc[13]) & 0x3FFF); }
static int linea(struct cpc *c)
{
    /* la CPU (en el CPC cada instruccion dura un multiplo de 4 ciclos: microsegundos) */
    c->us += 64;
    while (c->us > 0) {
        int acepta = c->z.irq && c->z.iff1 && !c->z.ei;
        if (c->deco_traza) c->deco_traza(c->deco_ctx, c->z.pc);           /* SOMA_792 */
        int t = z80_paso(&c->z);
        if (t <= 0) t = 4;
        if (acepta) { c->z.irq = 0; c->cuenta_int &= 0x1F; }        /* la Gate Array ve el acuse: quita el bit 5 */
        c->us -= (t + 3) >> 2;
    }
    ay_avanza(&c->psg, 64);                                          /* a 1 MHz */
    /* la linea en el monitor */
    if (c->destino && c->y_mon >= 0 && c->y_mon < CPC_ALTO) pinta_linea(c, c->destino + c->y_mon * CPC_ANCHO);
    c->y_mon++; c->lineas++;
    /* el HSYNC: la interrupcion cada 52 lineas, y 2 lineas despues del VSYNC se ajusta */
    if (++c->cuenta_int >= 52) { c->cuenta_int = 0; c->z.irq = 1; }
    if (c->tras_vs >= 0 && ++c->tras_vs == 2) { if (c->cuenta_int >= 32) c->z.irq = 1; c->cuenta_int = 0; c->tras_vs = -1; }
    c->modo = c->rmr & 3;                                             /* el modo cambia en el HSYNC */
    if (c->vs_lineas > 0) c->vs_lineas--;
    /* el CRTC */
    if (c->en_ajuste) { if (++c->ajuste >= (c->crtc[5] & 0x1F)) cuadro_crtc(c); else c->rc++; }
    else if (c->rc >= (c->crtc[9] & 0x1F)) {
        c->rc = 0;
        if (c->vcc >= (c->crtc[4] & 0x7F)) { if (c->crtc[5] & 0x1F) { c->en_ajuste = 1; c->ajuste = 0; c->vcc++; } else cuadro_crtc(c); }
        else { c->vcc++; c->ma_fila = (uint16_t)(c->ma_fila + c->crtc[1]); }
    } else c->rc++;
    /* el VSYNC: el monitor vuelve arriba y acaba el cuadro */
    if (!c->en_ajuste && c->rc == 0 && c->vcc == (c->crtc[7] & 0x7F) && c->vs_lineas == 0) {
        c->vs_lineas = (c->crtc[3] >> 4) ? (c->crtc[3] >> 4) : 16;
        c->tras_vs = 0; c->y_mon = -VS_A_IMAGEN; c->lineas_sin_vs = 0;
        return 1;
    }
    if (++c->lineas_sin_vs > 340) { c->y_mon = 0; c->lineas_sin_vs = 0; return 1; }   /* sin VSYNC: el monitor da la vuelta solo */
    return 0;
}
void cpc_cuadro(struct cpc *c)
{
    for (int i = 0; i < 420; i++) if (linea(c)) break;
    c->cuadros++; c->teclea_t++;
}
void cpc_pon_salida(struct cpc *c, int frec) { ay_salida(&c->psg, frec); }
int cpc_saca(struct cpc *c, int16_t *o, int max) { return ay_saca(&c->psg, o, max); }

/* ---------------------------------------------------------------- el arranque de un disco */
int cpc_arranque(const struct cpc *c0, char *o, uint32_t cap)
{
    struct cpc *c = (struct cpc *)c0;
    if (cap < 20 || !c->dsk || c->tipo != CPC_DSK) return 0;
    o[0] = 0;
    uint8_t p = cpc_primer_sector(c, 0, 0);
    int pista, base, sistema = 0;
    if ((p & 0xC0) == 0xC0) { pista = 0; base = 0xC1; }              /* DATA */
    else if ((p & 0xC0) == 0x40) { pista = 2; base = 0x41; sistema = 1; }   /* SYSTEM (CP/M) */
    else return 0;
    int mejor = 99; char nombre[16] = "";
    for (int s = 0; s < 4; s++) {
        uint32_t l; uint8_t *d = cpc_sector(c, pista, 0, (uint8_t)(base + s), &l);
        if (!d) continue;
        for (uint32_t e = 0; e + 32 <= l && e < 512; e += 32) {
            const uint8_t *x = d + e;
            if (x[0] > 15 || x[12] != 0) continue;                    /* borrada (E5) o no es la primera parte */
            char n[9], ex[4]; int k = 0;
            for (int i = 1; i <= 8; i++) { char ch = (char)(x[i] & 0x7F); if (ch != ' ') n[k++] = ch; }
            n[k] = 0; k = 0;
            for (int i = 9; i <= 11; i++) { char ch = (char)(x[i] & 0x7F); if (ch != ' ') ex[k++] = ch; }
            ex[k] = 0;
            if (!n[0]) continue;
            int ok = 1; for (int i = 0; n[i]; i++) if (tecla_de(n[i]) == 0xFF) ok = 0;
            for (int i = 0; ex[i]; i++) if (tecla_de(ex[i]) == 0xFF) ok = 0;
            if (!ok) continue;
            int oculto = (x[10] & 0x80) != 0;
            int pr = (ex[0] == 'B' && ex[1] == 'A' && ex[2] == 'S') ? 0 : !ex[0] ? 1 : (ex[0] == 'B' && ex[1] == 'I' && ex[2] == 'N') ? 2 : 9;
            if (pr == 9) continue;
            pr += oculto * 3;
            if (pr < mejor) {
                mejor = pr; k = 0;
                for (int i = 0; n[i]; i++) nombre[k++] = n[i];
                if (ex[0]) { nombre[k++] = '.'; for (int i = 0; ex[i]; i++) nombre[k++] = ex[i]; }
                nombre[k] = 0;
            }
        }
    }
    uint32_t k = 0;
    if (mejor < 99) { const char *r = "RUN\""; while (*r) o[k++] = *r++; for (int i = 0; nombre[i] && k + 2 < cap; i++) o[k++] = nombre[i]; }
    else if (sistema) { const char *r = "|CPM"; while (*r) o[k++] = *r++; }
    else return 0;
    o[k++] = '\n'; o[k] = 0;
    return 1;
}

/* ---------------------------------------------------------------- las instantaneas .sna */
int cpc_es_sna(const uint8_t *d, uint32_t n)
{
    static const char M[] = "MV - SNA";
    if (n < 0x100 + 0x4000) return 0;
    for (int i = 0; M[i]; i++) if (d[i] != (uint8_t)M[i]) return 0;
    return 1;
}
/* MEM0..MEM8 de la v3: con E5 n v (n veces v; n = 0: un E5) */
static void sna_bloque(struct cpc *c, const uint8_t *d, uint32_t n, uint32_t dst)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < n && o < 65536 && dst + o < sizeof c->ram; ) {
        uint8_t b = d[i++];
        if (b == 0xE5 && i < n) {
            uint8_t k = d[i++];
            if (!k) { c->ram[dst + o++] = 0xE5; continue; }
            if (i >= n) break;
            uint8_t v = d[i++];
            for (int j = 0; j < k && o < 65536 && dst + o < sizeof c->ram; j++) c->ram[dst + o++] = v;
        } else c->ram[dst + o++] = b;
    }
}
static void aplica_sna(struct cpc *c, const uint8_t *s, uint32_t n)
{
    struct z80 *z = &c->z;
    z->f = s[0x11]; z->a = s[0x12]; z->c = s[0x13]; z->b = s[0x14]; z->e = s[0x15]; z->d = s[0x16]; z->l = s[0x17]; z->h = s[0x18];
    z->r = s[0x19]; z->i = s[0x1A]; z->iff1 = s[0x1B] & 1; z->iff2 = s[0x1C] & 1;
    z->ix = (uint16_t)(s[0x1D] | s[0x1E] << 8); z->iy = (uint16_t)(s[0x1F] | s[0x20] << 8);
    z->sp = (uint16_t)(s[0x21] | s[0x22] << 8); z->pc = (uint16_t)(s[0x23] | s[0x24] << 8); z->im = s[0x25] & 3; if (z->im > 2) z->im = 1;
    z->af2 = (uint16_t)(s[0x27] << 8 | s[0x26]); z->bc2 = (uint16_t)(s[0x29] << 8 | s[0x28]); z->de2 = (uint16_t)(s[0x2B] << 8 | s[0x2A]); z->hl2 = (uint16_t)(s[0x2D] << 8 | s[0x2C]);
    c->pluma = s[0x2E] & 0x1F; if (c->pluma > 16) c->pluma = 16;
    for (int i = 0; i < 17; i++) c->paleta[i] = s[0x2F + i] & 0x1F;
    c->rmr = s[0x40] & 0x1F; c->modo = c->rmr & 3; c->ram_cfg = s[0x41] & 7;
    c->crtc_sel = s[0x42] & 31;
    for (int i = 0; i < 18; i++) { uint8_t q = c->crtc_sel; c->crtc_sel = (uint8_t)i; crtc_esc(c, s[0x43 + i]); c->crtc_sel = q; }
    c->rom_arriba = s[0x55];
    c->ppi_a = s[0x56]; c->ppi_c = s[0x58]; c->ppi_ctrl = s[0x59];
    for (int i = 0; i < 16; i++) { ay_dir(&c->psg, (uint8_t)i); ay_escribe(&c->psg, s[0x5B + i]); }
    ay_dir(&c->psg, s[0x5A] & 15);
    uint32_t kb = (uint32_t)(s[0x6B] | s[0x6C] << 8);
    if (kb) { uint32_t t = kb * 1024u; if (t > sizeof c->ram) t = sizeof c->ram; if (t > n - 0x100) t = n - 0x100; cp(c->ram, s + 0x100, t); }
    else {                                                              /* v3: bloques MEMn comprimidos */
        for (uint32_t o = 0x100; o + 8 <= n; ) {
            uint32_t l = (uint32_t)(s[o + 4] | s[o + 5] << 8 | s[o + 6] << 16 | (uint32_t)s[o + 7] << 24);
            if (l > n - o - 8) break;
            if (s[o] == 'M' && s[o + 1] == 'E' && s[o + 2] == 'M' && s[o + 3] >= '0' && s[o + 3] <= '1') {
                uint32_t dst = (uint32_t)(s[o + 3] - '0') * 65536u;
                if (l == 65536) cp(c->ram + dst, s + o + 8, 65536); else sna_bloque(c, s + o + 8, l, dst);
            }
            o += 8 + l;
        }
    }
    cuadro_crtc(c);
}

/* ---------------------------------------------------------------- la maquina */
void cpc_reinicia(struct cpc *c)
{
    tablas();
    cero(c->ram, sizeof c->ram);
    ay_reinicia(&c->psg, 1000000u);
    cero(&c->fdc, sizeof c->fdc);
    c->pluma = 0; for (int i = 0; i < 17; i++) c->paleta[i] = 0x14;
    c->rmr = 0; c->modo = 1; c->ram_cfg = 0; c->rom_arriba = 0;
    c->cuenta_int = 0; c->tras_vs = -1;
    static const uint8_t CRTC[18] = { 63, 40, 46, 0x8E, 38, 0, 25, 30, 0, 7, 0, 0, 0x30, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 18; i++) c->crtc[i] = CRTC[i];
    c->crtc_sel = 0; c->vs_lineas = 0;
    cuadro_crtc(c);
    c->ppi_a = 0; c->ppi_c = 0; c->ppi_ctrl = 0x82; c->psg_lee = 0;
    c->y_mon = 0; c->lineas_sin_vs = 0; c->us = 0; c->lineas = 0; c->cuadros = 0;
    c->teclea_t = 0;
    z80_reinicia(&c->z); engancha(c);
    for (int i = 0; i < CPC_ANCHO * CPC_ALTO; i++) c->pantalla[i] = 0;
    if (c->tipo == CPC_SNA && c->dsk) aplica_sna(c, c->dsk, c->dsk_tam);
}
int cpc_carga(struct cpc *c, uint8_t *rom, uint32_t tam, const uint8_t *sis, uint32_t sis_tam, const uint8_t *amsdos, uint32_t amsdos_tam, const char *ruta)
{
    if (!rom || tam > CPC_ROM_MAX) return -1;
    int t = cpc_es_dsk(rom, tam) ? CPC_DSK : cpc_es_sna(rom, tam) ? CPC_SNA : 0;
    if (!t) return -1;
    if (!sis || sis_tam < 32768) return -2;
    if (t == CPC_DSK && (!amsdos || amsdos_tam < 16384)) return -3;
    int fs = c->psg.frec_salida;
    cero(c, sizeof *c);
    c->os = sis; c->basic = sis + 16384; c->amsdos = amsdos && amsdos_tam >= 16384 ? amsdos : 0;
    c->dsk = rom; c->dsk_tam = tam; c->tipo = t;
    if (t == CPC_DSK && cpc_dsk_prepara(c)) return -1;
    c->psg.frec_salida = fs;
    const char *n = ruta ? ruta : ""; for (const char *q = n; *q; q++) if (*q == '/') n = q + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { c->titulo[k] = n[k]; k++; }
    c->titulo[k] = 0;
    cpc_reinicia(c);
    if (t == CPC_DSK && cpc_arranque(c, c->teclea, sizeof c->teclea)) { int m = 0; while (c->teclea[m]) m++; c->teclea_pos = m; }
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct cpc, dsk))
uint32_t cpc_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t cpc_estado_guarda(const struct cpc *c, uint8_t *b, uint32_t cap)
{
    uint32_t t = cpc_estado_tam();
    if (cap < t) return 0;
    uint32_t mg = EST_MAGIA; cp(b, &mg, 4); cp(b + 4, &t, 4);
    cp(b + 8, c, EST_HASTA);
    return t;
}
int cpc_estado_carga(struct cpc *c, const uint8_t *b, uint32_t n)
{
    uint32_t mg, t;
    if (n < 8) return -1;
    cp(&mg, b, 4); cp(&t, b + 4, 4);
    if (mg != EST_MAGIA || t != cpc_estado_tam() || n < t) return -1;
    static struct cpc tmp;
    cp(&tmp, b + 8, EST_HASTA);
    if (tmp.tipo != c->tipo) return -1;
    int fs = c->psg.frec_salida; uint8_t joy[2] = { c->joy[0], c->joy[1] }, tec[10];
    for (int i = 0; i < 10; i++) tec[i] = c->teclado[i];
    cp(c, &tmp, EST_HASTA);
    engancha(c);
    c->joy[0] = joy[0]; c->joy[1] = joy[1]; for (int i = 0; i < 10; i++) c->teclado[i] = tec[i];
    ay_sanea(&c->psg); ay_salida(&c->psg, fs);
    /* lo que se usa como indice, dentro de su rango */
    if (c->pluma > 16) c->pluma = 16;
    for (int i = 0; i < 17; i++) c->paleta[i] &= 31;
    c->ram_cfg &= 7; c->crtc_sel &= 31; c->rmr &= 0x1F;
    struct cpc_fdc *f = &c->fdc;
    if (f->ncmd < 0 || f->ncmd > 8) f->ncmd = 0;
    if (f->largo < 1 || f->largo > 9) f->largo = 1;
    if (f->nres < 0 || f->nres > 7 || f->largo_res < 0 || f->largo_res > 7) { f->nres = 0; f->largo_res = 0; if (f->fase == 3) f->fase = 0; }
    if (f->fase < 0 || f->fase > 3) f->fase = 0;
    f->unidad &= 1; f->cara &= 1;
    if (c->us < -64 || c->us > 64) c->us = 0;
    if (c->teclea_pos < 0 || c->teclea_pos >= (int)sizeof c->teclea) c->teclea_pos = 0;
    c->teclea[sizeof c->teclea - 1] = 0;
    return 0;
}
