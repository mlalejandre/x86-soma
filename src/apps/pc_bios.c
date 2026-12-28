/* SOMA_1202_PC_MAQUINA: la BIOS propia de SOMA PC. En la ROM (F000) solo hay entradas muy cortas; cada una ejecuta 0F 3F n, que la
 * CPU entrega a pcb_servicio, aqui. Escrita de cero a partir de la interfaz documentada (IBM PC/AT Technical Reference y la lista de
 * interrupciones de Ralf Brown); no lleva codigo de ninguna otra BIOS.
 *
 * Un servicio que tiene que esperar (una tecla, un sector) devuelve 1 o 2: la CPU se queda en la misma instruccion y la repite. */
#include "pc_maq.h"
#include "pc_cd.h"
#include "pc_letra.h"
#include "pc_letra8.h"
#include "pc_hd_rom.h"
#include "pc_ventana_rom.h"

#define AL c->r[PC_AX].b[0]
#define AH c->r[PC_AX].b[1]
#define AX c->r[PC_AX].w
#define BL c->r[PC_BX].b[0]
#define BH c->r[PC_BX].b[1]
#define BX c->r[PC_BX].w
#define CL c->r[PC_CX].b[0]
#define CH c->r[PC_CX].b[1]
#define CX c->r[PC_CX].w
#define DL c->r[PC_DX].b[0]
#define DH c->r[PC_DX].b[1]
#define DX c->r[PC_DX].w
#define SI c->r[PC_SI].w
#define DI c->r[PC_DI].w
#define BP c->r[PC_BP].w
#define ES(o) (c->s[PC_ES].base + (uint16_t)(o))
#define DS(o) (c->s[PC_DS].base + (uint16_t)(o))

/* ---- la ROM: el servicio n entra por F000:(ENT + 16 n) */
#define ENT 0xE000u
enum { S_POST = 0xF0, S_IRET = 0xF1, S_EOI1 = 0xF2, S_EOI2 = 0xF3, S_RTC = 0x70 };     /* SOMA_1213_PC_PENTIUM: la IRQ 8, el reloj CMOS */
#define L16   0xB000u         /* SOMA_1206_PC_VGA: las letras: 8x16, 8x14 y 8x8 */
#define L14   0xC000u
#define L8    0xD000u
#define HDROM 0x8400u         /* SOMA_1289_DISCO_WINDOWS: la INT 13h por los puertos */
#define RAT   0xF980u         /* la IRQ del raton */
#define I_FD  0xF9E0u         /* SOMA_1220_PC_IDE: la IRQ 6 (disquetes) y la 14 (disco duro) dejan dicho en la memoria de la BIOS que ha pasado */
#define I_HD  0xFA00u
#define X87   0xF870u         /* SOMA_1212_PC_X87: la IRQ 13, el error del coprocesador */
#define TECL  0xE987u         /* SOMA_1216_PC_TECLADO: la IRQ 1, donde la tenia el AT */
#define RELOJ 0xFEA5u         /* la IRQ 0, donde la tenian todos */
#define CRTC  0xF0A4u         /* tabla del monitor (INT 1Dh) */
#define DISQ  0xF900u         /* tabla de parametros de los disquetes (INT 1Eh) */
#define CONF  0xF920u         /* INT 15h, AH=C0h */
#define HD(u) (0xF940u + 16u * (uint32_t)(u))   /* INT 41h y 46h */
static uint32_t pon(uint8_t *r, uint32_t o, const uint8_t *s, uint32_t n) { for (uint32_t i = 0; i < n; i++) r[o + i] = s[i]; return o + n; }
void pcb_rom(struct pc_maq *m)
{
    uint8_t *r = m->rom;
    for (uint32_t i = 0; i < sizeof m->rom; i++) r[i] = 0xFF;
    for (uint32_t n = 0; n < 0x80; n++) { const uint8_t s[] = { 0x0F, 0x3F, (uint8_t)n, 0xCF }; pon(r, ENT + 16 * n, s, sizeof s); }
    /* IRQ 0: cuenta, INT 1Ch y fin de interrupcion. SOMA_1274_COMO_IBM: guarda DS, AX y DX, y deja DS en 0040h, como la de IBM: hay programas (CP/M-86) que en la
     * INT 1Ch los gastan sin devolverlos, y le cambiaban los registros a quien estuviera corriendo. Y en su direccion de siempre */
    { static const uint8_t s[] = { 0xFB, 0x1E, 0x50, 0x52, 0xB8, 0x40, 0x00, 0x8E, 0xD8, 0x0F, 0x3F, 0x08, 0xCD, 0x1C, 0xFA, 0xB0, 0x20, 0xE6, 0x20, 0x5A, 0x58, 0x1F, 0xCF }; pon(r, RELOJ, s, sizeof s); }
    /* IRQ 1: la tecla; si el servicio deja el acarreo puesto, Ctrl+Inter: INT 1Bh */
    /* SOMA_1216_PC_TECLADO: antes pregunta a la INT 15h (AH = 4Fh), que puede cambiar la tecla o quedarsela (sin acarreo) */
    { static const uint8_t s[] = { 0x50, 0x53, 0x51, 0x52, 0x56, 0x57, 0x1E, 0x06, 0xE4, 0x60, 0xB4, 0x4F, 0xF9, 0xCD, 0x15, 0x0F, 0x3F, 0x09, 0x73, 0x03, 0xCD, 0x1B, 0xFA, 0xB0, 0x20, 0xE6, 0x20, 0x07, 0x1F, 0x5F, 0x5E, 0x5A, 0x59, 0x5B, 0x58, 0xCF }; pon(r, TECL, s, sizeof s); }
    { static const uint8_t s[] = { 0xCF }; pon(r, ENT + 16 * S_IRET, s, sizeof s); }
    { static const uint8_t s[] = { 0x50, 0xB0, 0x20, 0xE6, 0x20, 0x58, 0xCF }; pon(r, ENT + 0xF20, s, sizeof s); }
    { static const uint8_t s[] = { 0x50, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x58, 0xCF }; pon(r, ENT + 0xF30, s, sizeof s); }
    { static const uint8_t s[] = { 0x50, 0x53, 0x51, 0x52, 0x1E, 0x0F, 0x3F, S_RTC, 0x73, 0x03, 0xCD, 0x4A, 0xFA, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x1F, 0x5A, 0x59, 0x5B, 0x58, 0xCF }; pon(r, ENT + 16 * S_RTC, s, sizeof s); }   /* con acarreo, la alarma: INT 4Ah */
    { static const uint8_t s[] = { 0x0F, 0x3F, S_POST, 0xCD, 0x19, 0xF4, 0xEB, 0xFD }; pon(r, ENT + 0xF00, s, sizeof s); }
    for (uint32_t n = 0; n < 3; n++) { const uint8_t s[] = { 0x0F, 0x3F, (uint8_t)(0x80 + n), 0xCB }; pon(r, 0xF800 + 16 * n, s, sizeof s); }   /* SOMA_1205_PC_COMPARTIDA: las llama S.COM */
    { static const uint8_t Q[3] = { 0x83, 0x86, 0x87 }; for (uint32_t n = 0; n < 3; n++) { const uint8_t s[] = { 0x0F, 0x3F, Q[n], 0xCB }; pon(r, 0xF830 + 16 * n, s, sizeof s); } }      /* SOMA_1261_UNIDADES */
    if (m->perfil->nivel >= PCN_386) { static const uint8_t s[] = { 0xE9, 0xCD, 0xA2 }; pon(r, HDROM, PC_HDROM, sizeof PC_HDROM); pon(r, ENT + 0x130, s, sizeof s);
        static const uint8_t v[] = { 0xE9, 0xFD, 0xA4 }; pon(r, 0x8600, PC_VENROM, sizeof PC_VENROM); pon(r, ENT + 0x100, v, sizeof v); }      /* SOMA_1289_DISCO_WINDOWS y SOMA_1290_VENTANA_DOS */
    { static const uint8_t s[] = { 0x0F, 0x3F, 0xA0, 0xCB }; pon(r, 0xF860, s, sizeof s); pon(r, 0xF868, s, sizeof s); }      /* SOMA_1270_APAGAR */
    /* SOMA_1274_COMO_IBM: la INT 1Dh, los valores de la tarjeta de 1981 en cada modo (40 y 80 columnas, graficos y monocromo), lo que ocupa, sus columnas y su registro de modo */
    { static const uint8_t s[88] = { 0x38, 0x28, 0x2D, 0x0A, 0x1F, 6, 0x19, 0x1C, 2, 7, 6, 7, 0, 0, 0, 0, 0x71, 0x50, 0x5A, 0x0A, 0x1F, 6, 0x19, 0x1C, 2, 7, 6, 7, 0, 0, 0, 0, 0x38, 0x28, 0x2D, 0x0A, 0x7F, 6, 0x64, 0x70, 2, 1, 6, 7, 0, 0, 0, 0,
        0x61, 0x50, 0x52, 0x0F, 0x19, 6, 0x19, 0x19, 2, 0x0D, 0x0B, 0x0C, 0, 0, 0, 0, 0, 8, 0, 0x10, 0, 0x40, 0, 0x40, 40, 40, 80, 80, 40, 40, 80, 80, 0x2C, 0x28, 0x2D, 0x29, 0x2A, 0x2E, 0x1E, 0x29 }; pon(r, CRTC, s, sizeof s); }
    { static const uint8_t s[] = { 0xDF, 0x02, 0x25, 0x02, 0x12, 0x1B, 0xFF, 0x54, 0xF6, 0x0F, 0x08 }; pon(r, DISQ, s, sizeof s); }
    { const uint8_t s[] = { 8, 0, (uint8_t)(m->perfil->nivel >= PCN_286 ? 0xFC : 0xFE), 1, 0, (uint8_t)(m->perfil->nivel >= PCN_286 ? 0x70 : 0x20), (uint8_t)(m->perfil->nivel >= PCN_386 ? 0x40 : 0), 0, 0, 0 }; pon(r, CONF, s, sizeof s); }
    /* SOMA_1206_PC_VGA: las letras (la primera mitad de la de 8x8, tambien en su sitio de siempre) y la IRQ del raton: guarda los registros y, si el
     * servicio deja el acarreo, llama a la rutina del programa, que esta apuntada en 0040:00F0 */
    for (uint32_t i = 0; i < 256; i++) { pon(r, L16 + i * 16, PC_LETRA[i], 16); pon(r, L14 + i * 14, PC_LETRA[i] + 1, 14); pon(r, L8 + i * 8, PC_LETRA8[i], 8); if (i < 128) pon(r, 0xFA6E + i * 8, PC_LETRA8[i], 8); }
    { static const uint8_t s[] = { 0x50, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55, 0x1E, 0x06, 0x31, 0xC0, 0xE4, 0x64, 0x24, 0x21, 0x3C, 0x21, 0x75, 0x04, 0xE4, 0x60, 0xB4, 0x01, 0x0F, 0x3F, 0x74, 0x73, 0x16, 0x74, 0x07, 0xFB, 0xFF, 0x1E, 0xF0, 0x00, 0xEB, 0x0D, 0xFB, 0x50, 0x53, 0x51, 0x52, 0xFF, 0x1E, 0xF0, 0x00, 0x83, 0xC4, 0x08, 0x90, 0x07, 0x1F, 0x5D, 0x5F, 0x5E, 0x5A, 0x59, 0x5B, 0xFA, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x58, 0xCF }; pon(r, RAT, s, sizeof s); if (m->perfil->nivel < PCN_286) { static const uint8_t x[] = { 0xEB, 0x0A }; pon(r, RAT + 11, x, 2); } }      /* SOMA_1288_RATON_WINDOWS: IN AL,64h; si hay un dato y es del raton, IN AL,60h y AH a 1. Con instrucciones de verdad: Windows 3.x vigila esos puertos, y si no ve leer el dato da el aviso por pendiente y lo repite sin fin */      /* SOMA_1260_RATON_PILA: FAh, CLI: sin el, el aviso siguiente entraba antes de salir de este, y asi uno dentro de otro */
    { static const uint8_t s[] = { 0x50, 0x1E, 0xB8, 0x40, 0x00, 0x8E, 0xD8, 0x80, 0x0E, 0x3E, 0x00, 0x80, 0xB0, 0x20, 0xE6, 0x20, 0x1F, 0x58, 0xCF }; pon(r, I_FD, s, sizeof s); }
    { static const uint8_t s[] = { 0x50, 0x1E, 0xB8, 0x40, 0x00, 0x8E, 0xD8, 0xC6, 0x06, 0x8E, 0x00, 0xFF, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x1F, 0x58, 0xCF }; pon(r, I_HD, s, sizeof s); }
    { static const uint8_t s[] = { 0x50, 0x30, 0xC0, 0xE6, 0xF0, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x58, 0xCD, 0x02, 0xCF }; pon(r, X87, s, sizeof s); }   /* quita el aviso (F0h), fin de interrupcion e INT 2 */
    { static const uint8_t s[] = { 0xEA, 0x00, 0xEF, 0x00, 0xF0, '1', '2', '/', '2', '6', '/', '2', '6', 0 }; pon(r, 0xFFF0, s, 13); }
    r[0xFFFE] = m->perfil->nivel >= PCN_286 ? 0xFC : 0xFE;
    pcg_rom(m);
    { static const char s[] = "SOMA PC BIOS (C) 2026 mlalejandre"; pon(r, 0xDF00, (const uint8_t *)s, sizeof s); }
}

/* ---- memoria de la BIOS (0040:0000) */
static uint8_t b8(struct pcc *c, uint32_t o) { return pcc_l8(c, 0x400 + o); }
static uint16_t b16(struct pcc *c, uint32_t o) { return pcc_l16(c, 0x400 + o); }
static void p8(struct pcc *c, uint32_t o, uint32_t v) { pcc_e8(c, 0x400 + o, (uint8_t)v); }
static void p16(struct pcc *c, uint32_t o, uint32_t v) { pcc_e16(c, 0x400 + o, (uint16_t)v); }
/* las banderas con las que volvera el IRET */
static void bandera(struct pcc *c, uint32_t b, int si)
{
    uint32_t a = c->s[PC_SS].base + (uint16_t)(c->r[PC_SP].w + 4); uint16_t f = pcc_l16(c, a);
    pcc_e16(c, a, (uint16_t)(si ? f | b : f & ~b));
}

/* ---------------------------------------------------------------- INT 10h: la pantalla */
static uint32_t col_n(struct pcc *c) { uint32_t n = b16(c, 0x4A); return n ? n : 80; }
static uint32_t fil_n(struct pcc *c) { uint32_t n = b8(c, 0x84); return n && n < 128 ? n + 1u : 25; }
static int grafico(const struct pc_maq *m) { return m->modo > 3 && m->modo != 7; }
static uint32_t celda(struct pcc *c, uint32_t pag, uint32_t f, uint32_t k) { return 0xB8000u + ((pag * b16(c, 0x4C) + (f * col_n(c) + k) * 2) & 0x7FFF); }
static void cursor_pon(struct pc_maq *m, uint32_t pag, uint32_t f, uint32_t k)
{
    struct pcc *c = &m->c;
    p8(c, 0x50 + pag * 2, k); p8(c, 0x51 + pag * 2, f);
    if (pag == b8(c, 0x62) && !grafico(m)) { uint32_t p = pag * b16(c, 0x4C) / 2 + f * col_n(c) + k; m->crtc[14] = (uint8_t)(p >> 8); m->crtc[15] = (uint8_t)p; }
}
/* ---- SOMA_1206_PC_VGA: los modos graficos. La linea y de la columna de letra k: donde empieza y cuantos bytes ocupa una letra */
static uint8_t *trozo(struct pc_maq *m, uint32_t pag, uint32_t y, uint32_t k, uint32_t *n)
{
    if (m->sv.on && m->sv.bpp > 4) { *n = m->sv.bpp == 15 ? 16 : m->sv.bpp; uint32_t o = m->sv.ini + y * m->sv.paso + k * *n; return m->vga + (o + *n <= m->vga_n ? o : 0); }     /* SOMA_1214_PC_SVGA */
    if (m->sv.on) { *n = 4; return m->vga + (((y * m->sv.paso + k) * 4) & (m->vga_n - 1)); }
    if (m->modo <= 6) { *n = m->modo == 6 ? 1 : 2; return m->vram + (((y & 1) * 0x2000u + y / 2 * 80 + k * *n) & 0x3FFF); }
    if (m->modo == 0x13) { *n = 8; return m->vga + ((y * 320 + k * 8) & 0xFFFF); }
    *n = 4; return m->vga + (((pag * b16(&m->c, 0x4C) + y * col_n(&m->c) + k) * 4) & 0x3FFFF);
}
/* SOMA_1290_VENTANA_DOS: en una ventana de Windows, la memoria de la pantalla es la de ese programa: por sus paginas (con la CGA y los 256 colores) */
static uint32_t vig_dir(const struct pc_maq *m, const uint8_t *p) { return m->modo <= 6 ? 0xB8000u + (uint32_t)(p - m->vram) : 0xA0000u + (uint32_t)(p - m->vga); }
static uint8_t g_l(struct pc_maq *m, const uint8_t *p) { return m->vig_on ? pcc_l8(&m->c, vig_dir(m, p)) : *p; }
static void g_e(struct pc_maq *m, uint8_t *p, uint32_t v) { if (m->vig_on) pcc_e8(&m->c, vig_dir(m, p), (uint8_t)v); else *p = (uint8_t)v; }
static uint32_t punto_l(struct pc_maq *m, uint32_t pag, uint32_t x, uint32_t y)
{
    uint32_t n, b = 0; const uint8_t *p = trozo(m, pag, y, x / 8, &n); x &= 7;
    if (n == 8) return g_l(m, p + x);
    if (n > 8) { p += x * n / 8; for (uint32_t i = 0; i < n / 8; i++) b |= (uint32_t)p[i] << (8 * i); return b; }
    if (n == 4) { for (int i = 0; i < 4; i++) b |= (uint32_t)(p[i] >> (7 - x) & 1) << i; return b; }
    return n == 2 ? g_l(m, p + (x >> 2)) >> (6 - (x & 3) * 2) & 3u : g_l(m, p) >> (7 - x) & 1u;
}
static void punto_e(struct pc_maq *m, uint32_t pag, uint32_t x, uint32_t y, uint32_t v)
{
    if (m->modo != 0x13 && (v & 0x80)) v = punto_l(m, pag, x, y) ^ (v & 0x7F);     /* bit 7: XOR */
    uint32_t n; uint8_t *p = trozo(m, pag, y, x / 8, &n); x &= 7;
    if (n == 8) g_e(m, p + x, v);
    else if (n > 8) { v = pcg_tinta(m, v); p += x * n / 8; for (uint32_t i = 0; i < n / 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }
    else if (n == 4) for (int i = 0; i < 4; i++) p[i] = (uint8_t)((p[i] & ~(0x80 >> x)) | (v >> i & 1 ? 0x80 >> x : 0));
    else if (n == 2) { uint32_t s = 6 - (x & 3) * 2; p += x >> 2; g_e(m, p, (g_l(m, p) & ~(3u << s)) | (v & 3) << s); }
    else g_e(m, p, (g_l(m, p) & ~(0x80u >> x)) | (v & 1 ? 0x80u >> x : 0));
}
static void letra_g(struct pc_maq *m, uint32_t pag, uint32_t f, uint32_t k, uint8_t ch, uint32_t color)
{
    struct pcc *c = &m->c; uint32_t al = b8(c, 0x85), g = (m->modo <= 6 && ch >= 128 ? 0x1Fu : 0x43u) * 4; if (al < 8 || al > 16) al = 8;
    uint32_t dir = ((uint32_t)pcc_l16(c, g + 2) << 4) + pcc_l16(c, g) + (m->modo <= 6 && ch >= 128 ? ch - 128u : ch) * al;     /* la letra que haya puesto el programa */
    for (uint32_t y = 0; y < al; y++) { uint8_t b = pcc_l8(c, dir + y); for (uint32_t x = 0; x < 8; x++) { int si = b >> (7 - x) & 1; if (m->modo != 0x13 && (color & 0x80)) { if (si) punto_e(m, pag, k * 8 + x, f * al + y, color); } else punto_e(m, pag, k * 8 + x, f * al + y, si ? color : 0); } }
}
static void desplaza(struct pc_maq *m, uint32_t pag, int n, uint8_t at, int f0, int k0, int f1, int k1, int abajo)
{
    struct pcc *c = &m->c; int col = (int)col_n(c), fil = (int)fil_n(c);
    if (k1 >= col) k1 = col - 1;
    if (f1 >= fil) f1 = fil - 1;
    if (f0 > f1 || k0 > k1) return;
    int h = f1 - f0 + 1;
    if (!n || n > h) n = h;
    if (grafico(m)) {
        int al = b8(c, 0x85); if (al < 8 || al > 16) al = 8;
        for (int i = 0; i < h * al; i++) {
            int y = abajo ? (f1 + 1) * al - 1 - i : f0 * al + i, o = abajo ? y - n * al : y + n * al;
            for (int k = k0; k <= k1; k++) {
                uint32_t b; uint8_t *d = trozo(m, pag, (uint32_t)y, (uint32_t)k, &b);
                if (m->vig_on) { const uint8_t *z = trozo(m, pag, (uint32_t)o, (uint32_t)k, &b); for (uint32_t q = 0; q < b; q++) g_e(m, d + q, i < (h - n) * al ? g_l(m, z + q) : at); }
                else if (i < (h - n) * al) __builtin_memmove(d, trozo(m, pag, (uint32_t)o, (uint32_t)k, &b), b);
                else for (uint32_t q = 0; q < b; q++) d[q] = b >= 8 ? at : b == 4 ? (at >> q & 1 ? 0xFF : 0) : at;
            }
        }
        return;
    }
    for (int i = 0; i < h; i++) {
        int f = abajo ? f1 - i : f0 + i, o = abajo ? f - n : f + n;
        for (int k = k0; k <= k1; k++) pcc_e16(c, celda(c, pag, (uint32_t)f, (uint32_t)k), i < h - n ? pcc_l16(c, celda(c, pag, (uint32_t)o, (uint32_t)k)) : (uint16_t)(at << 8 | ' '));
    }
}
static void escribe_tty(struct pc_maq *m, uint32_t pag, uint8_t ch, int at)
{
    struct pcc *c = &m->c;
    uint32_t k = b8(c, 0x50 + pag * 2), f = b8(c, 0x51 + pag * 2), col = col_n(c), fil = fil_n(c); int g = grafico(m);
    switch (ch) {
    case 7: pcm_pitido(m, 120); break;
    case 8: if (k) k--; break;
    case 13: k = 0; break;
    case 10: f++; break;
    default: if (g) letra_g(m, pag, f, k, ch, (uint32_t)(at < 0 ? 7 : at)); else { uint32_t p = celda(c, pag, f, k); pcc_e8(c, p, ch); if (at >= 0) pcc_e8(c, p + 1, (uint8_t)at); }
        if (++k >= col) { k = 0; f++; }
        break;
    }
    if (f >= fil) { f = fil - 1; desplaza(m, pag, 1, g ? 0 : pcc_l8(c, celda(c, pag, f, k < col ? k : 0) + 1), 0, 0, (int)f, (int)col - 1, 0); }
    cursor_pon(m, pag, f, k);
}
static void dice(struct pc_maq *m, const char *s, int at) { for (; *s; s++) { if (*s == '\n') escribe_tty(m, 0, 13, at); escribe_tty(m, 0, (uint8_t)*s, at); } }
static void dice_n(struct pc_maq *m, uint32_t v, int at)
{
    char b[12]; int i = 11; b[i] = 0;
    do b[--i] = (char)('0' + v % 10); while (v /= 10);
    dice(m, b + i, at);
}
static void letra_v(struct pcc *c, uint32_t alto) { pcc_e16(c, 0x43 * 4, (uint16_t)(alto == 16 ? L16 : alto == 14 ? L14 : L8)); pcc_e16(c, 0x43 * 4 + 2, 0xF000); }
static void modo_pon(struct pc_maq *m, uint32_t modo)
{
    struct pcc *c = &m->c;
    int limpia = !(modo & 0x80); if ((modo & 0x7F) > 0x13 && pcir_modo(m, modo)) return;      /* SOMA_1245_PC_CIRRUS */
    modo &= 0x7F;
    if (modo == 0x6A || modo == 0x58) {                 /* SOMA_1291_COLORES_WINDOWS: 800 x 600 y 16 colores */
        if (!pcg_hay(m)) return;
        pcv_800(m); if (limpia && !m->vig_on) __builtin_memset(m->vga, 0, 262144u);
        p8(c, 0x49, modo); p16(c, 0x4A, 100); p16(c, 0x4C, 60000); p16(c, 0x4E, 0); for (uint32_t i = 0; i < 8; i++) p16(c, 0x50 + i * 2, 0);
        p8(c, 0x62, 0); p8(c, 0x84, 36); p16(c, 0x85, 16); letra_v(c, 16); return;
    }
    if (!pcv_modo(m, (int)modo, limpia)) return;
    uint32_t al = m->alto, pg = modo < 2 ? 2048u : modo <= 3 || modo == 7 ? 4096u : modo <= 6 ? 0x4000u : modo == 0x0D ? 0x2000u : modo == 0x0E ? 0x4000u : modo == 0x0F || modo == 0x10 ? 0x8000u : modo == 0x13 ? 0 : 0xA000u;
    p8(c, 0x49, modo); p16(c, 0x4A, m->col); p16(c, 0x4C, pg); p16(c, 0x4E, 0);
    for (uint32_t i = 0; i < 8; i++) p16(c, 0x50 + i * 2, 0);
    p16(c, 0x60, 0x0D0E); p8(c, 0x62, 0); p16(c, 0x63, 0x3D4); p8(c, 0x65, m->cga_modo); p8(c, 0x66, m->cga_color);
    p8(c, 0x84, modo == 0x11 || modo == 0x12 ? 29 : 24); p16(c, 0x85, al); p8(c, 0x87, 0x60 | (limpia ? 0 : 0x80)); p8(c, 0x88, 9); p8(c, 0x89, 0x51); p8(c, 0x8A, 0x0B);
    pcc_e16(c, 0x1F * 4, L8 + 1024); pcc_e16(c, 0x1F * 4 + 2, 0xF000); letra_v(c, al);
    if (m->raton.puesto && !m->vig_on) pcr_reinicia(m);
}
static void letra_alto(struct pc_maq *m, uint32_t al)      /* 11h: letra de otro alto en texto: 25, 28 o 50 lineas */
{
    struct pcc *c = &m->c; if (grafico(m)) return;
    if (al < 2 || al > 32) return;
    m->crtc[9] = (uint8_t)(0x40 | (al - 1)); m->crtc[10] = (uint8_t)(al - 3); m->crtc[11] = (uint8_t)(al - 2);
    p8(c, 0x84, 400 / al - 1); p16(c, 0x85, al); p16(c, 0x4C, col_n(c) * (400 / al) * 2 + 256);
}
void pcb_modo(struct pc_maq *m, uint32_t modo) { modo_pon(m, modo); }
void pcb_letra(struct pc_maq *m, uint32_t alto) { letra_v(&m->c, alto); }
static void int10(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    uint32_t pag = BH & 7;
    switch (AH) {
    case 0x00: modo_pon(m, AL); break;
    case 0x01: m->crtc[10] = CH & 0x3F; m->crtc[11] = CL & 0x1F; p16(c, 0x60, CX);
        if ((CH & 31) < 8 && (CL & 31) < 8 && b8(c, 0x85) > 8) {         /* pensado para letras de 8 lineas: aqui son de 16 */
            uint32_t a = CH & 31, b = CL & 31;
            m->crtc[10] = (uint8_t)((CH & 0x20) | (a >= 6 ? a + 7 : a * 2)); m->crtc[11] = (uint8_t)(b >= 6 ? b + 7 : b * 2 + 1);
        }
        break;
    case 0x02: cursor_pon(m, pag, DH, DL); break;
    case 0x03: DX = b16(c, 0x50 + pag * 2); CX = b16(c, 0x60); break;
    case 0x04: AH = 0; break;                         /* lapiz optico: no hay */
    case 0x05: { uint32_t p = AL & 7, o; p8(c, 0x62, p); o = p * b16(c, 0x4C); p16(c, 0x4E, o); if (!grafico(m)) o >>= 1; m->crtc[12] = (uint8_t)(o >> 8); m->crtc[13] = (uint8_t)o;
        cursor_pon(m, p, b8(c, 0x51 + p * 2), b8(c, 0x50 + p * 2)); break; }
    case 0x06: desplaza(m, b8(c, 0x62), AL, BH, CH, CL, DH, DL, 0); break;
    case 0x07: desplaza(m, b8(c, 0x62), AL, BH, CH, CL, DH, DL, 1); break;
    case 0x08:
        if (grafico(m)) {                             /* que letra hay: se compara el dibujo */
            uint32_t al = b8(c, 0x85), f = b8(c, 0x51 + pag * 2), k = b8(c, 0x50 + pag * 2); uint8_t d[16] = { 0 }; int q; if (al < 8 || al > 16) al = 8;
            for (uint32_t y = 0; y < al; y++) for (uint32_t x = 0; x < 8; x++) if (punto_l(m, pag, k * 8 + x, f * al + y)) d[y] |= (uint8_t)(0x80 >> x);
            for (q = 0; q < 256; q++) { uint32_t y = 0; while (y < al && pcv_letra((int)al, (uint8_t)q)[y] == d[y]) y++; if (y == al) break; }
            AL = (uint8_t)(q < 256 ? q : 0); AH = 0; break;
        }
        AX = pcc_l16(c, celda(c, pag, b8(c, 0x51 + pag * 2), b8(c, 0x50 + pag * 2))); break;
    case 0x09: case 0x0A: {
        if (grafico(m)) { uint32_t k = b8(c, 0x50 + pag * 2), f = b8(c, 0x51 + pag * 2); for (uint32_t i = 0; i < CX && k + i < col_n(c); i++) letra_g(m, pag, f, k + i, AL, BL); break; }
        uint32_t p = celda(c, pag, b8(c, 0x51 + pag * 2), b8(c, 0x50 + pag * 2));
        for (uint32_t i = 0; i < CX && i < 0x4000; i++) { uint32_t a = 0xB8000u + ((p - 0xB8000u + i * 2) & 0x7FFF); pcc_e8(c, a, AL); if (AH == 9) pcc_e8(c, a + 1, BL); }
        break; }
    case 0x0B:
        if (m->modo > 6 || m->modo < 4) break;
        m->cga_color = (uint8_t)(BH ? (m->cga_color & 0x1F) | (BL & 1) << 5 : (m->cga_color & 0x20) | (BL & 0x1F)); p8(c, 0x66, m->cga_color); pcv_cga(m);
        break;
    case 0x0C: if (grafico(m)) punto_e(m, pag, CX, DX, AL); break;
    case 0x0D: if (grafico(m)) AL = (uint8_t)punto_l(m, pag, CX, DX); break;
    case 0x0E: escribe_tty(m, b8(c, 0x62), AL, grafico(m) ? BL : -1); break;
    case 0x0F: AH = (uint8_t)col_n(c); AL = b8(c, 0x49); BH = b8(c, 0x62); break;
    case 0x10:                                        /* paleta */
        if (AL == 0) { if (BL < 32) m->attr[BL] = BH; }
        else if (AL == 1) m->attr[17] = BH;
        else if (AL == 2) { for (uint32_t i = 0; i < 17; i++) m->attr[i == 16 ? 17 : i] = pcc_l8(c, ES(DX + i)); }
        else if (AL == 3) m->attr[16] = (uint8_t)((m->attr[16] & ~8) | (BL & 1) << 3);
        else if (AL == 7) { if (BL < 32) BH = m->attr[BL]; }
        else if (AL == 0x10) { m->dac[(BX & 255) * 3] = DH & 63; m->dac[(BX & 255) * 3 + 1] = CH & 63; m->dac[(BX & 255) * 3 + 2] = CL & 63; }
        else if (AL == 0x12) { for (uint32_t i = 0; i < CX * 3u && BX * 3u + i < 768; i++) m->dac[BX * 3u + i] = pcc_l8(c, ES(DX + i)) & 63; }
        else if (AL == 0x13) { if (!BL) m->attr[16] = (uint8_t)((m->attr[16] & 0x7F) | (BH & 1) << 7); else m->attr[20] = m->attr[16] & 0x80 ? BH & 15 : (uint8_t)((BH & 3) << 2); }
        else if (AL == 0x1A) { BL = m->attr[16] >> 7; BH = m->attr[16] & 0x80 ? m->attr[20] & 15 : (m->attr[20] >> 2) & 3; }
        else if (AL == 0x1B) { for (uint32_t i = 0; i < CX && BX + i < 256; i++) { uint8_t *d = &m->dac[(BX + i) * 3]; d[0] = d[1] = d[2] = (uint8_t)((d[0] * 77u + d[1] * 151u + d[2] * 28u) >> 8); } }
        else if (AL == 0x15) { DH = m->dac[(BX & 255) * 3]; CH = m->dac[(BX & 255) * 3 + 1]; CL = m->dac[(BX & 255) * 3 + 2]; }
        else if (AL == 0x17) { for (uint32_t i = 0; i < CX * 3u && BX * 3u + i < 768; i++) pcc_e8(c, ES(DX + i), m->dac[BX * 3u + i]); }
        break;
    case 0x11:
        if (AL == 0x30) {
            uint32_t o = BH == 0 ? pcc_l16(c, 0x1F * 4) : BH == 1 ? pcc_l16(c, 0x43 * 4) : BH == 2 || BH == 5 ? L14 : BH == 3 ? L8 : BH == 4 ? L8 + 1024 : L16, s = BH == 0 ? pcc_l16(c, 0x1F * 4 + 2) : BH == 1 ? pcc_l16(c, 0x43 * 4 + 2) : 0xF000;
            CX = b16(c, 0x85); DL = b8(c, 0x84); BP = (uint16_t)o; c->s[PC_ES].sel = (uint16_t)s; c->s[PC_ES].base = s << 4;
        } else if ((AL & 0xEF) == 0) {                                      /* la del programa: CX letras de BH bytes desde la DX, en ES:BP */
            for (uint32_t i = 0; i < CX && i < 256; i++) for (uint32_t y = 0; y < BH && y < 32; y++) pcv_carga_una(m, BL, DX + i, y, pcc_l8(c, ES(BP + i * BH + y)));
            if (AL & 0x10) letra_alto(m, BH);
        } else if ((AL & 0xEF) == 1 || (AL & 0xEF) == 2 || (AL & 0xEF) == 4) {
            uint32_t al = (AL & 15) == 1 ? 14 : (AL & 15) == 2 ? 8 : 16; if (!grafico(m)) pcv_carga(m, (int)al, BL);
            if (AL & 0x10) letra_alto(m, al);
        } else if (AL == 3) m->seq[3] = BL;
        else if (AL == 0x20) { pcc_e16(c, 0x1F * 4, BP); pcc_e16(c, 0x1F * 4 + 2, c->s[PC_ES].sel); }
        else if (AL == 0x21) { pcc_e16(c, 0x43 * 4, BP); pcc_e16(c, 0x43 * 4 + 2, c->s[PC_ES].sel); p16(c, 0x85, CX); p8(c, 0x84, BL == 1 ? 13 : BL == 2 ? 24 : BL == 3 ? 42 : DL - 1); }
        else if (AL >= 0x22 && AL <= 0x24) { uint32_t al = AL == 0x22 ? 14 : AL == 0x23 ? 8 : 16; letra_v(c, al); p16(c, 0x85, al); p8(c, 0x84, BL == 1 ? 13 : BL == 2 ? 24 : BL == 3 ? 42 : DL - 1); }
        break;
    case 0x12: if (BL >= 0x80 && pcir_pregunta(m)) break;      /* SOMA_1245_PC_CIRRUS */
        if (BL == 0x10) { BH = 0; BL = 3; CX = 9; } else if (BL >= 0x30 && BL <= 0x36) AL = 0x12; break;
    case 0x13: {                                      /* escribir una cadena */
        uint32_t k0 = b8(c, 0x50 + pag * 2), f0 = b8(c, 0x51 + pag * 2), o = BP;
        cursor_pon(m, pag, DH, DL);
        for (uint32_t i = 0; i < CX; i++) { uint8_t ch = pcc_l8(c, ES(o++)); int at = BL; if (AL & 2) at = pcc_l8(c, ES(o++)); escribe_tty(m, pag, ch, at); }
        if (!(AL & 1)) cursor_pon(m, pag, f0, k0);
        break; }
    case 0x1A: if (AL == 0) { AL = 0x1A; BX = 8; } else AL = 0x1A; break;  /* VGA en color */
    default: break;
    }
}

#include "pc_ventana.inc"

/* ---------------------------------------------------------------- INT 13h: discos */
static int unidad(struct pc_maq *m, uint8_t dl)      /* indice, o -1 */
{
    int u = dl < 2 ? dl : dl == 0x80 ? 2 : dl == 0x81 ? 3 : -1;
    if (dl == 0x81 && !m->d[2].total) return -1;
    return u >= 0 && (u < 2 || m->d[u].total) ? u : -1;
}
static int fin13(struct pc_maq *m, int e)
{
    struct pcc *c = &m->c;
    AH = (uint8_t)e; bandera(c, PF_C, e != 0); m->d_err = (uint8_t)e;
    p8(c, DL & 0x80 ? 0x74 : 0x41, (uint32_t)e);
    return 0;
}
static int tor_lee(struct pc_maq *m, uint32_t lba, uint32_t n, uint32_t dir);
/* lee o escribe n sectores entre el disco y dir (lineal). 0; 1 falta (pedido fuera); si no, el error de la BIOS en -e */
static int pasa_sectores(struct pc_maq *m, int u, uint32_t lba, uint32_t n, uint32_t dir, int escribe)
{
    struct pcc *c = &m->c; if (m->tor.en && !u) return tor_lee(m, lba, n, dir);
    if (!m->sectores) return -0x80;
    if (escribe && !m->esperando) for (uint32_t i = 0; i < n * 512u; i++) m->sec_buf[i] = pcc_l8(c, dir + i);
    int r = m->sectores(m->ctx, u, lba, n, m->sec_buf, escribe);
    if (r == 1) { m->esperando = 1; return 1; }
    m->esperando = 0;
    if (r) return escribe ? -0xCC : -0x20;
    if (!escribe) for (uint32_t i = 0; i < n * 512u; i++) pcc_e8(c, dir + i, m->sec_buf[i]);
    return 0;
}
#include "pc_torito.inc"
static int int13(struct pc_maq *m)
{
    struct pcc *c = &m->c; int t = tor_int13(m); if (t >= 0) return t;
    int u = unidad(m, DL);
    struct pc_disco *d = u >= 0 ? &m->d[u] : 0; m->tor.en = 0; if (m->tor.tipo == 2 && DL < 2) { m->tor.en = !DL; u = 0; d = DL ? &m->d[0] : &m->tor.d; }
    uint8_t f = AH;
    if (f == 0) return fin13(m, u < 0 && DL >= 0x80 ? 1 : 0);
    if (f == 1) { uint8_t e = m->d_err; AH = e; bandera(c, PF_C, e != 0); return 0; }
    if (!d) return fin13(m, 1);
    switch (f) {
    case 0x02: case 0x03: case 0x04: case 0x05: {
        uint32_t n = f == 5 ? d->sec : AL, cil = CH | (uint32_t)(CL & 0xC0) << 2, s = CL & 63, h = DH;
        if (u < 2) { cil = CH; s = CL; }
        if (!d->total) { AL = 0; return fin13(m, 0x80); }                  /* sin disquete: no contesta */
        if (d->cambiado) { d->cambiado = 0; AL = 0; return fin13(m, 6); }
        if (f == 5) s = 1;
        if (!n || n > PC_SEC_MAX) return fin13(m, 1);
        if (!s || s > d->sec || h >= d->cab || cil >= d->cil) { AL = 0; return fin13(m, 4); }
        uint32_t lba = (cil * d->cab + h) * d->sec + s - 1;
        if (lba >= d->total || n > d->total - lba) { AL = 0; return fin13(m, 4); }
        if (f == 4) return fin13(m, 0);
        if (f != 2 && d->solo_lee) { AL = 0; return fin13(m, 3); }
        if (f == 5) {                                 /* dar formato a una pista: la deja a F6 */
            if (!m->esperando) for (uint32_t i = 0; i < n * 512u; i++) m->sec_buf[i] = 0xF6;
            int r = m->sectores ? m->sectores(m->ctx, u, lba, n, m->sec_buf, 1) : -1;
            if (r == 1) { m->esperando = 1; return 2; }
            m->esperando = 0;
            return fin13(m, r ? 0xCC : 0);
        }
        int r = pasa_sectores(m, u, lba, n, ES(BX), f == 3);
        if (r == 1) return 2;
        if (r) AL = 0;
        return fin13(m, -r); }
    case 0x08: {
        uint32_t cc = d->cil; const struct pc_disco *q = d; struct pc_disco t = { 2880, 80, 2, 18, 0, 0 };
        if (u < 2 && !d->total) { q = &t; cc = 80; }  /* la unidad, aunque este vacia, es de 1,44 */
        cc = u < 2 ? cc - 1 : cc >= 2 ? cc - 2 : 0;
        CH = (uint8_t)cc; CL = (uint8_t)(q->sec | (cc >> 2 & 0xC0)); DH = (uint8_t)(q->cab - 1);
        if (u < 2) { DL = 2; BX = q->sec > 18 ? 6 : q->sec == 18 ? 4 : q->sec == 15 ? 2 : q->cil == 80 ? 3 : 1; c->s[PC_ES].sel = 0xF000; c->s[PC_ES].base = 0xF0000; DI = DISQ; }
        else DL = (uint8_t)(1 + (m->d[3].total != 0));
        AL = 0; { uint8_t dl = DL; DL = (uint8_t)(u < 2 ? 0 : 0x80); fin13(m, 0); DL = dl; }
        return 0; }
    case 0x15: fin13(m, 0);
        if (u < 2) AH = 2;                            /* disquete que avisa de que lo han cambiado */
        else { uint32_t n = (uint32_t)d->cil * d->cab * d->sec; AH = 3; CX = (uint16_t)(n >> 16); DX = (uint16_t)n; }
        return 0;
    case 0x16: if (u >= 2) return fin13(m, 1);
        if (!d->total) return fin13(m, 0x80);
        if (d->cambiado) { d->cambiado = 0; return fin13(m, 6); }
        return fin13(m, 0);
    case 0x17: return fin13(m, 0);
    case 0x18: { if (!d->total) return fin13(m, 0x80); c->s[PC_ES].sel = 0xF000; c->s[PC_ES].base = 0xF0000; DI = DISQ;
        return fin13(m, (CL & 63) == d->sec && CH == d->cil - 1 ? 0 : 0x0C); }
    case 0x09: case 0x0C: case 0x0D: case 0x10: case 0x11: case 0x14: return fin13(m, u < 2 ? 1 : 0);
    case 0x41: if (u < 2 || BX != 0x55AA) return fin13(m, 1); fin13(m, 0); AH = 1; BX = 0xAA55; CX = 1; return 0;
    case 0x42: case 0x43: case 0x44: {
        if (u < 2) return fin13(m, 1);
        uint32_t n = pcc_l16(c, DS(SI + 2)), dir = ((uint32_t)pcc_l16(c, DS(SI + 6)) << 4) + pcc_l16(c, DS(SI + 4)), lba = pcc_l16(c, DS(SI + 8)) | (uint32_t)pcc_l16(c, DS(SI + 10)) << 16;
        if (!n || n > PC_SEC_MAX || lba >= d->total || n > d->total - lba) return fin13(m, 1);
        if (f == 0x44) return fin13(m, 0);
        if (f == 0x43 && d->solo_lee) return fin13(m, 3);
        int r = pasa_sectores(m, u, lba, n, dir, f == 0x43);
        return r == 1 ? 2 : fin13(m, -r); }
    case 0x48: {
        if (u < 2 || pcc_l16(c, DS(SI)) < 26) return fin13(m, 1);
        uint32_t v[6] = { d->cil, d->cab, d->sec, d->total, 0, 512 };
        pcc_e16(c, DS(SI), 26); pcc_e16(c, DS(SI + 2), 2);
        for (uint32_t i = 0; i < 5; i++) { pcc_e16(c, DS(SI + 4 + i * 4), (uint16_t)v[i]); pcc_e16(c, DS(SI + 6 + i * 4), (uint16_t)(v[i] >> 16)); }
        pcc_e16(c, DS(SI + 24), 512);
        return fin13(m, 0); }
    default: return fin13(m, 1);
    }
}

/* ---------------------------------------------------------------- INT 9 e INT 16h: el teclado (distribucion de EE. UU.; las demas, con KEYB) */
static const uint8_t T_BAJA[0x54] = { 0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 8, 9, 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 13, 0,
    'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ' };
static const uint8_t T_ALTA[0x54] = { 0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', 8, 0, 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', 13, 0,
    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0, '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' ' };
static const char T_NUM[] = "789-456+1230.";         /* 47h-53h con Bloq Num */
/* Ctrl con las teclas del cursor y las de alrededor (47h-53h) */
static const uint8_t T_CTRL[13] = { 0x77, 0x8D, 0x84, 0x8E, 0x73, 0x8F, 0x74, 0x90, 0x75, 0x91, 0x76, 0x92, 0x93 };
static void cola_mete(struct pcc *c, uint16_t v)
{
    uint32_t t = b16(c, 0x1C), n = t + 2;
    if (n >= b16(c, 0x82)) n = b16(c, 0x80);
    if (n == b16(c, 0x1A)) return;                    /* llena */
    p16(c, t, v); p16(c, 0x1C, n);
}
/* 1: Ctrl+Inter */
static int tecla(struct pc_maq *m, uint8_t s)
{
    struct pcc *c = &m->c;
    uint32_t f = b8(c, 0x17), g = b8(c, 0x18), e = b8(c, 0x96) & 2, x = b8(c, 0x96);
    if (s == 0xFA || s == 0xFE) { p8(c, 0x97, b8(c, 0x97) | (s == 0xFA ? 0x10 : 0x20)); return 0; }      /* el teclado contesta a una orden */
    /* SOMA_1286_QUE_TECLADO: un programa (el KEYB de MS-DOS) ha pedido al teclado que diga cual es (F2h) y lo avisa en el bit 7. Contesta ABh y 41h: no son teclas, y dicen que es de 102 */
    if (x & 0x80) { p8(c, 0x96, (x & 0x3F) | (s == 0xAB ? 0x40 : 0)); return 0; }
    if (x & 0x40) { p8(c, 0x96, (x & 0xBF) | (s == 0x41 || s == 0x54 ? 0x10 : 0)); return 0; }
    if (s == 0xE0) { p8(c, 0x96, x | 2); return 0; }
    if (s == 0xE1) return 0;
    p8(c, 0x96, x & ~2u);
    int sube = s & 0x80; uint32_t k = s & 0x7F, bit = 0;
    if (e && (k == 0x2A || k == 0x36)) return 0;      /* mayusculas falsas de las teclas grises */
    if (k == 0x36) bit = 1; else if (k == 0x2A) bit = 2; else if (k == 0x1D) bit = 4; else if (k == 0x38) bit = 8;
    if (bit) {
        p8(c, 0x17, sube ? f & ~bit : f | bit);
        if (!e && bit >= 4) p8(c, 0x18, sube ? g & ~(bit >> 2) : g | bit >> 2);
        if (e && bit >= 4) p8(c, 0x96, (x & ~2u & (sube ? ~(bit) : 0xFFu)) | (sube ? 0 : bit));
        if (sube && bit == 8 && b8(c, 0x19)) { cola_mete(c, b8(c, 0x19)); p8(c, 0x19, 0); }     /* Alt + codigo */
        return 0;
    }
    uint32_t fijo = k == 0x3A ? 0x40 : k == 0x45 ? 0x20 : k == 0x46 ? 0x10 : 0;
    if (fijo && !(f & 4)) {
        if (sube) p8(c, 0x18, g & ~fijo); else if (!(g & fijo)) { p8(c, 0x18, g | fijo); p8(c, 0x17, f ^ fijo); }
        return 0;
    }
    if (sube || k >= 0x59) return 0;
    if (k == 0x46 && (f & 4)) { p8(c, 0x71, 0x80); p16(c, 0x1A, b16(c, 0x80)); p16(c, 0x1C, b16(c, 0x80)); cola_mete(c, 0); return 1; }
    if ((f & 12) == 12 && k == 0x53) { p16(c, 0x72, 0x1234); c->muerto = 1; return 0; }          /* Ctrl+Alt+Supr */
    uint32_t may = (f & 3) != 0, v;
    if (k >= 0x3B && k <= 0x44) v = (f & 8 ? k + 0x2D : f & 4 ? k + 0x23 : may ? k + 0x19 : k) << 8;                  /* F1-F10 */
    else if (k == 0x57 || k == 0x58) v = (k - 0x57 + (f & 8 ? 0x8B : f & 4 ? 0x89 : may ? 0x87 : 0x85)) << 8;           /* F11 y F12 */
    else if (k >= 0x47 && k <= 0x53) {
        uint32_t i = k - 0x47; int num = T_NUM[i] >= '0' && T_NUM[i] <= '9';
        if (f & 8) { if (num && !e) { p8(c, 0x19, b8(c, 0x19) * 10u + (uint32_t)(T_NUM[i] - '0')); return 0; } v = e ? (k + 0x50) << 8 : k << 8; }
        else if (k == 0x4A || k == 0x4E) v = k << 8 | (uint8_t)T_NUM[i];
        else if (f & 4) v = (uint32_t)T_CTRL[i] << 8 | (e ? 0xE0 : 0);
        else if (e) v = k << 8 | 0xE0;
        else if (((f & 0x20) != 0) != (may != 0)) v = k << 8 | (uint8_t)T_NUM[i];
        else v = k == 0x4C ? 0x4C00 : k << 8;
    } else if (k == 0x56) v = k << 8 | (may ? '>' : '<');
    else if (k < 0x3A) {
        uint8_t a = T_BAJA[k], b = T_ALTA[k];
        if (e && k == 0x35) { v = f & 8 ? 0xA400 : f & 4 ? 0x9500 : 0xE02F; cola_mete(c, (uint16_t)v); return 0; }
        if (e && k == 0x1C) { v = f & 8 ? 0xA600 : f & 4 ? 0xE00A : 0xE00D; cola_mete(c, (uint16_t)v); return 0; }
        if (f & 8) { v = k >= 2 && k <= 13 ? (k + 0x76) << 8 : k == 0x39 ? 0x3920 : k << 8; }
        else if (f & 4) {
            if (a >= 'a' && a <= 'z') v = k << 8 | (a & 31u);
            else switch (k) { case 0x03: v = 0x0300; break; case 0x07: v = 0x071E; break; case 0x0C: v = 0x0C1F; break; case 0x0E: v = 0x0E7F; break; case 0x1A: v = 0x1A1B; break;
                case 0x1B: v = 0x1B1D; break; case 0x1C: v = 0x1C0A; break; case 0x2B: v = 0x2B1C; break; case 0x39: v = 0x3920; break; case 0x01: v = 0x011B; break; case 0x0F: v = 0x9400; break;
                case 0x37: v = 0x9600; break; default: return 0; }
        } else {
            uint32_t alta = may; if (a >= 'a' && a <= 'z' && (f & 0x40)) alta = !alta;
            v = k << 8 | (alta ? b : a);
        }
    } else return 0;
    cola_mete(c, (uint16_t)v);
    return 0;
}
static uint16_t tecla_vieja(uint16_t v)              /* INT 16h, 00h y 01h: sin lo que anadio el teclado de 101 teclas */
{
    if ((v & 0xFF) == 0xE0 && v >> 8) return v & 0xFF00;
    if (v >> 8 == 0xE0) return (uint16_t)((v & 0xFF) == '/' ? 0x352F : 0x1C00 | (v & 0xFF));
    return v;
}
/* SOMA_1264_SIESTA: desde la pregunta anterior, el programa ha hecho algo? Se mira en las ultimas INT: todo lo que no sea preguntar es trabajo. Devuelve cuantas
 * preguntas ha hecho, o 0 si ha trabajado. Con una sola (la del teclado), los registros tienen que estar como la otra vez: si no, es que esta con sus cuentas */
static uint32_t pregunta(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t n = c->uin - m->vacia_u, h = 0; m->vacia_u = c->uin; if (n > 64) return 0;
    for (int i = 0; i < 8; i++) if (i != PC_AX) h = h * 31 + c->r[i].d;
    h = h * 31 + pcc_l16(c, c->s[PC_SS].base + c->r[PC_SP].w); { uint32_t a = m->vacia_h; m->vacia_h = h; if (n <= 1 && a != h) return 0; }
    for (uint32_t i = 1; i <= n; i++) { uint32_t k = (c->uin - i) & 63; if (c->ui[k].n == 0x28 || (c->ui[k].n == 0x2F && c->ui[k].ax == 0x1680)) return 64; }      /* SOMA_1265_BIOS: lo dice el mismo: no tiene nada que hacer (GEM, y muchos de los 90) */
    for (uint32_t i = 1; i <= n; i++) {
        uint32_t k = (c->uin - i) & 63, a = c->ui[k].ax >> 8;
        switch (c->ui[k].n) {
        case 0x21: if (a == 0x01 || (a >= 0x06 && a <= 0x08) || (a >= 0x0A && a <= 0x0C) || a == 0x19 || a == 0x2A || a == 0x2C || a == 0x30 || a == 0x33 || a == 0x44 || a == 0x50 || a == 0x51 || a == 0x62) break; return 0;
        case 0x10: if ((a >= 1 && a <= 3) || a == 8 || a == 0x0F || a == 0x1A || a == 0x1B) break; return 0;
        case 0x2F: if (a != 0x11) break; return 0;
        case 0x08: case 0x11: case 0x12: case 0x15: case 0x16: case 0x1A: case 0x1C: case 0x28: case 0x2A: case 0x33: case 0x4A: case 0x67: break;
        default: return 0;
        }
    }
    return n ? n : 1;
}
static int int16(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    uint32_t h = b16(c, 0x1A), t = b16(c, 0x1C);
    switch (AH) {
    case 0x00: case 0x10:
        if (h == t) return 1;                         /* hasta que llegue una tecla, la CPU descansa */
        { uint16_t v = b16(c, h); h += 2; if (h >= b16(c, 0x82)) h = b16(c, 0x80); p16(c, 0x1A, h); AX = AH ? v : tecla_vieja(v); }
        m->vacias = 0;
        return 0;
    case 0x01: case 0x11:
        bandera(c, PF_Z, h == t);
        if (h != t) { uint16_t v = b16(c, h); AX = AH == 0x11 ? v : tecla_vieja(v); m->vacias = 0; return 0; }
        /* quien pregunta sin parar por una tecla no hace nada mas: a las veinte preguntas seguidas, a descansar. El tiempo de la maquina corre igual; la CPU
         * del anfitrion, no. SOMA_1264_SIESTA: antes, a las diez y hasta el siguiente aviso del reloj (55 ms), y sin mirar que hacia entre medias: DOS pregunta
         * por Ctrl+C en cada lectura, y un programa que leia letra a letra (el instalador de FreeDOS) o que calculaba y miraba el teclado iba cien veces mas despacio.
         * Ahora no cuenta si ha hecho algo o si han pasado mas de 700 instrucciones por cada cosa que pregunta, y la siesta es de un milisegundo (de cuatro,
         * tras cien seguidas) */
        { uint64_t a = pcm_ahora(m), d = a > m->vacia_t ? a - m->vacia_t : 0; uint32_t k = pregunta(m); m->vacia_t = a;
          if (!k || d >= PC_HZ / 1000 || d * m->ipms * 1000u >= 700ull * k * PC_HZ) m->vacias = m->siestas = 0;
          else if (++m->vacias > 20 && (!m->alarma || m->alarma == m->siesta_t)) { if (m->siestas < 100) m->siestas++; m->vacias = m->siestas < 100 ? 15 : 20; m->vacia_t = m->siesta_t = m->alarma = a + PC_HZ / (m->siestas < 100 ? 1000 : 250); c->fl |= PF_I; c->parado = 1; } }
        return 0;
    case 0x02: AL = b8(c, 0x17); return 0;
    case 0x12: AL = b8(c, 0x17); AH = (uint8_t)((b8(c, 0x18) & 0x73) | (b8(c, 0x96) & 0x0C)); return 0;
    case 0x05: { uint32_t n = t + 2; if (n >= b16(c, 0x82)) n = b16(c, 0x80); AL = n == h; if (!AL) cola_mete(c, CX); return 0; }      /* SOMA_1286_QUE_TECLADO: 1, llena */
    case 0x09: if (m->perfil->nivel >= PCN_386) AL = 0x34; return 0;          /* que se puede pedir: el ritmo de repeticion, que teclado es y las de 102 teclas */
    case 0x0A: if (m->perfil->nivel >= PCN_386) BX = 0x41AB; return 0;         /* cual es: lo que contesta a F2h */
    case 0x03: return 0;
    default: return 0;
    }
}

/* ---------------------------------------------------------------- INT 15h y 1Ah */
static void cmos_pon(struct pc_maq *m, uint8_t i, uint8_t mas, uint8_t v) { m->c.sal(m, 0x70, i, 1); v |= (uint8_t)(m->c.ent(m, 0x71, 1) & ~mas); m->c.sal(m, 0x71, v, 1); }
/* la IRQ 8: descuenta la espera de INT 15h, 83h (golpes de 976 microsegundos) y dice si toca la alarma */
static int int70(struct pc_maq *m)
{
    struct pcc *c = &m->c; c->sal(m, 0x70, 0x0C, 1); uint8_t v = (uint8_t)c->ent(m, 0x71, 1);
    if ((v & 0x40) && (b8(c, 0xA0) & 1)) {
        uint32_t q = b16(c, 0x9C) | (uint32_t)b16(c, 0x9E) << 16; q = q > 976 ? q - 976 : 0; p16(c, 0x9C, q); p16(c, 0x9E, q >> 16);
        if (!q) { uint32_t a = ((uint32_t)b16(c, 0x9A) << 4) + b16(c, 0x98); pcc_e8(c, a, pcc_l8(c, a) | 0x80); p8(c, 0xA0, 0x80); cmos_pon(m, 0x0B, 0x40, 0); }
    }
    return (v & 0x20) != 0;
}
/* SOMA_1289_DISCO_WINDOWS: Windows 95 pide un sector a la BIOS con los puertos del disco vigilados, y si no la ve tocarlos no se fia: «ESDI trap handler not called», y el disco se queda en
 * modo de compatibilidad. Con ellos vedados, la ROM (tests/asm/pc_hd_1289.asm) hace la orden por los puertos, como las BIOS de verdad. n: 8Ah, por donde se hace; 8Bh, la prepara; 8Ch, acaba */
static int hd_puertos(struct pc_maq *m, uint8_t n)
{
    struct pcc *c = &m->c; uint32_t f = AH, u = DL & 0x7F, k = AL; const struct pc_disco *d = &m->d[2 + (u & 1)];
    uint32_t cil = CH | (uint32_t)(CL & 0xC0) << 2, s = CL & 63, h = DH;
    if (n == 0x8A) {
        int si = (DL & 0x80) && u < 2 && d->total && !m->esperando && !m->tor.tipo && (f == 2 || f == 3 || f == 4 || f == 0x0C || f == 0x10 || f == 0x11) && pcc_vedado(c, 0x1F7);
        if (si && f <= 4) { uint32_t l = s ? (cil * d->cab + h) * d->sec + s - 1 : 0; si = s && s <= d->sec && h < d->cab && cil < d->cil && k && k < 128 && l < d->total && k <= d->total - l && !(f == 3 && d->solo_lee); }
        pcc_flags_pon(c, (pcc_flags(c) & ~(uint32_t)PF_C) | (si ? PF_C : 0)); return si ? 0 : int13(m);
    }
    if (n == 0x8B) {
        const struct pc_ide_c *i = &m->ide.k[0]; uint32_t l = s ? (cil * d->cab + h) * d->sec + s - 1 : 0, o = f == 2 ? 0x20 : f == 3 ? 0x30 : f == 4 ? 0x40 : f == 0x0C ? 0x70 : f == 0x11 ? 0x10 : 0, t = ES(BX);
        uint32_t dev = 0xA0 | (u & 1) << 4; if (d->cab == i->cab[u & 1] && d->sec == i->spt[u & 1]) dev |= h; else { dev |= 0x40 | (l >> 24 & 15); cil = l >> 8 & 0xFFFF; s = l & 0xFF; }      /* con otra cuenta de cabezas, por numero de sector */
        SI = (uint16_t)(dev << 8 | o); BX = (uint16_t)(s << 8 | k); CX = (uint16_t)cil; c->r[PC_BP].w = f == 2 ? 1 : f == 3 ? 2 : 0; DI = t & 15; c->s[PC_ES].sel = (uint16_t)(t >> 4); c->s[PC_ES].base = t & ~15u;
        return 0;
    }
    uint32_t p = c->s[PC_SS].base + c->r[PC_SP].w, a = pcc_l16(c, p + 16), e = !AL ? 0 : AH & 0x80 ? 0x80 : AH & 0x40 ? 0x10 : AH & 0x10 ? 4 : AH & 4 ? 1 : 0x20;      /* la pila de la rutina: AX, el ultimo; y luego IP, CS y las banderas */
    pcc_e16(c, p + 16, (uint16_t)(e << 8 | (e ? 0 : a & 0xFF))); pcc_e16(c, p + 22, (uint16_t)((pcc_l16(c, p + 22) & ~1u) | (e != 0))); m->d_err = (uint8_t)e; p8(c, 0x74, e);
    return 0;
}
/* SOMA_1270_APAGAR: la gestion de energia (APM 1.2, desde el 486): lo que usan Windows 95, FreeDOS o KolibriOS para apagar el PC de verdad y para decir que no tienen nada que hacer.
 * Escrito a partir de la especificacion de Intel y Microsoft. 0, o el error en AH. Se llega por la INT 15h (53h) o por las puertas de F000:F860 (16 bits) y F868 (32) */
static int apm(struct pc_maq *m, int real)
{
    struct pcc *c = &m->c;
    if (real && AL == 0xFF && BX == 0x534F && CX == 0x4D41) { m->apagar = 1; c->fl &= ~(uint32_t)PF_I; c->parado = 1; c->pide_salir = 1; return 0; }      /* SOMA_1281_INSTALAR: C:\SOMA\FIN.COM, en todos los modelos: se acabo el juego */
    if (m->perfil->nivel < PCN_486) return 0x86;
    if (AL > 4 && AL != 0x0E && !m->apm) return 3;                      /* aun no se han presentado */
    switch (AL) {
    case 0x00: if (BX) return 9; AX = 0x0102; BX = 0x504D; CX = 3; return 0;          /* 1.2; con puertas de 16 y de 32 bits */
    case 0x01: case 0x02: case 0x03: {
        if (BX || !real) return real ? 9 : 2 + 3 * (AL > 1);
        if (m->apm) return AL == 1 ? 2 : AL == 2 ? 5 : 7;
        m->apm = AL; if (AL == 1) return 0;
        uint32_t t = AL == 3; AX = CX = DX = 0xF000; if (t) { c->r[PC_BX].d = 0xF868; c->r[PC_SI].d = 0xFFFFFFFFu; DX = 0x40; } else { BX = 0xF860; CX = 0x40; SI = 0xFFFF; }
        DI = 0x100; return 0; }
    case 0x04: if (!m->apm) return 3; m->apm = 0; return 0;
    case 0x05: if (!real && !(c->fl & PF_I)) return 0;                  /* SOMA_1282_WINDOWS_APM: por la puerta y con los avisos cortados, no se tocan: el que llama cuenta con ello */
        m->alarma = pcm_ahora(m) + PC_HZ / 250; c->fl |= PF_I; c->parado = 1; return 0;      /* sin nada que hacer: hasta el proximo aviso, o cuatro milisegundos */
    case 0x06: return 0;
    case 0x07: if (BX != 1 && (BX & 0xFF) != 0xFF && !(BX >> 8)) return 9;
        if (CX > 4) return 0x0A;
        if (CX == 3 && BX == 1) { m->apagar = 1; c->fl &= ~(uint32_t)PF_I; c->parado = 1; c->pide_salir = 1; }      /* apagar: la ventana se entera en pc_motor.c */
        return 0;
    case 0x08: case 0x09: case 0x0D: case 0x0F: return 0;
    case 0x0A: if (BX != 1) return 9; BX = 0x01FF; CX = 0x80FF; DX = 0xFFFF; return 0;      /* enchufado y sin bateria */
    case 0x0B: return 0x80;                                              /* no ha pasado nada */
    case 0x0C: CX = 0; return 0;
    case 0x0E: AX = 0x0102; return 0;
    case 0x10: if (BX) return 9; BX = 0; CX = 0; return 0;
    default: return 0x0C;
    }
}
static int apm_n(struct pc_maq *m, int real)      /* SOMA_1282_WINDOWS_APM: apuntada, para el informe; las seguidas iguales, una vez */
{
    struct pcc *c = &m->c; uint32_t o = (uint32_t)AX << 16; int e = apm(m, real); o |= (uint32_t)e; if (!m->apm_n || m->apm_u[(m->apm_n - 1) & 7] != o) m->apm_u[m->apm_n++ & 7] = o;
    return e;
}
static int int15(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    int at = m->perfil->nivel >= PCN_286;
    uint32_t ext = m->ram_n > 0x100000 ? (m->ram_n - 0x100000) / 1024 : 0;
    switch (AH) {
    case 0x88: if (!at) break; AX = (uint16_t)(ext > 0xFC00 ? 0xFC00 : ext); bandera(c, PF_C, 0); return 0;
    case 0xC0: c->s[PC_ES].sel = 0xF000; c->s[PC_ES].base = 0xF0000; BX = CONF; AH = 0; bandera(c, PF_C, 0); return 0;
    case 0xC2: { if (!at) break; int e = pcp_c2(m); AH = (uint8_t)e; bandera(c, PF_C, e != 0); return 0; }     /* SOMA_1220_PC_IDE */
    case 0x53: { int e = apm_n(m, 1); if (e) AH = (uint8_t)e; bandera(c, PF_C, e != 0); return 0; }      /* SOMA_1270_APAGAR */
    case 0x4F: bandera(c, PF_C, 1); return 0;         /* la tecla, tal cual */
    case 0x84:                                        /* SOMA_1265_BIOS: el joystick, que no hay: botones sin apretar y los cuatro ejes a cero. Sin esto, un juego lo daba por puesto y lo calibraba sin fin */
        if (DX > 1) break;
        if (DX) AX = BX = CX = DX = 0; else AL = 0xF0;
        bandera(c, PF_C, 0); return 0;
    case 0x83:                                        /* SOMA_1213_PC_PENTIUM: avisar en ES:BX dentro de CX:DX microsegundos */
        if (!at) break;
        if (AL == 1) { p8(c, 0xA0, 0); cmos_pon(m, 0x0B, 0x40, 0); bandera(c, PF_C, 0); return 0; }
        if (b8(c, 0xA0) & 1) { bandera(c, PF_C, 1); return 0; }
        p16(c, 0x98, BX); p16(c, 0x9A, c->s[PC_ES].sel); p16(c, 0x9C, DX); p16(c, 0x9E, CX); p8(c, 0xA0, 1);
        c->sal(m, 0xA1, c->ent(m, 0xA1, 1) & 0xFE, 1); cmos_pon(m, 0x0B, 0x40, 0x40); bandera(c, PF_C, 0); return 0;
    case 0x86: {                                      /* esperar CX:DX microsegundos */
        if (!at) break;
        uint64_t a = pcm_ahora(m);
if (!(m->post & 0x80)) { m->post |= 0x80; m->alarma = a + ((uint64_t)CX << 16 | DX) * PC_HZ / 1000000u + 1; return 1; }
        if (m->alarma) return 1;
        m->post &= 0x7F; bandera(c, PF_C, 0); return 0; }
    case 0x24: if (!at) break;
        if (AL < 2) { m->c.sal(m, 0x92, AL ? 2 : 0, 1); AH = 0; } else if (AL == 2) { AL = (c->a20 & 0x100000) != 0; AH = 0; } else if (AL == 3) { BX = 3; AH = 0; } else break;
        bandera(c, PF_C, 0); return 0;
    case 0x87: {                                      /* mover memoria por encima de 1 MB */
        if (!at) break;
        uint32_t t = ES(SI), s = pcc_l16(c, t + 0x12) | (uint32_t)pcc_l8(c, t + 0x14) << 16 | (uint32_t)pcc_l8(c, t + 0x17) << 24;
        uint32_t d = pcc_l16(c, t + 0x1A) | (uint32_t)pcc_l8(c, t + 0x1C) << 16 | (uint32_t)pcc_l8(c, t + 0x1F) << 24, v = c->a20;
        c->a20 = 0xFFFFFFFF; pcc_tlb_vacia(c);
        for (uint32_t i = 0; i < CX * 2u && i < 65536; i++) pcc_e8(c, d + i, pcc_l8(c, s + i));
        c->a20 = v; pcc_tlb_vacia(c);
        AH = 0; bandera(c, PF_C, 0); bandera(c, PF_Z, 1); return 0; }
    case 0xE8:
        if (at && AL == 0x20 && c->r[PC_DX].d == 0x534D4150 && c->r[PC_CX].d >= 20) {      /* el mapa de la memoria */
            static const uint32_t T[3][3] = { { 0, 0xA0000, 1 }, { 0xF0000, 0x10000, 2 }, { 0x100000, 0, 1 } }; uint32_t i = c->r[PC_BX].d, t = ES(DI); if (i > 2) break;
            uint32_t v[5] = { T[i][0], 0, i == 2 ? m->ram_n - 0x100000 : T[i][1], 0, T[i][2] };
            for (uint32_t j = 0; j < 5; j++) { pcc_e16(c, t + 4 * j, (uint16_t)v[j]); pcc_e16(c, t + 4 * j + 2, (uint16_t)(v[j] >> 16)); }
            c->r[PC_AX].d = 0x534D4150; c->r[PC_CX].d = 20; c->r[PC_BX].d = i < 2 ? i + 1 : 0; bandera(c, PF_C, 0); return 0;
        }
        if (at && AL == 1) { uint32_t a = ext > 15 * 1024 ? 15 * 1024 : ext, b = ext > 15 * 1024 ? (ext - 15 * 1024) / 64 : 0; AX = CX = (uint16_t)a; BX = DX = (uint16_t)b; bandera(c, PF_C, 0); return 0; } break;
    default: break;
    }
    AH = 0x86; bandera(c, PF_C, 1);
    return 0;
}
static void int1a(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    int y, mo, d, h, mi, s, ds;
    switch (AH) {
    case 0xB1: { int e = pcz_bios(m); AH = (uint8_t)e; bandera(c, PF_C, e != 0); break; }      /* SOMA_1221_PC_VOODOO: la BIOS del bus PCI */
    case 0: DX = b16(c, 0x6C); CX = b16(c, 0x6E); AL = b8(c, 0x70); p8(c, 0x70, 0); break;
    case 1: p16(c, 0x6C, DX); p16(c, 0x6E, CX); p8(c, 0x70, 0); break;
    case 2: pcm_fecha(m, &y, &mo, &d, &h, &mi, &s, &ds); CH = pcm_bcd(h); CL = pcm_bcd(mi); DH = pcm_bcd(s); DL = 0; bandera(c, PF_C, 0); break;
    case 4: pcm_fecha(m, &y, &mo, &d, &h, &mi, &s, &ds); CH = pcm_bcd(y / 100); CL = pcm_bcd(y % 100); DH = pcm_bcd(mo); DL = pcm_bcd(d); bandera(c, PF_C, 0); break;
    case 6: if (m->perfil->nivel < PCN_286 || (m->cmos[0x0B] & 0x20)) { bandera(c, PF_C, 1); break; }     /* SOMA_1213_PC_PENTIUM: la alarma */
        cmos_pon(m, 1, 0xFF, DH); cmos_pon(m, 3, 0xFF, CL); cmos_pon(m, 5, 0xFF, CH); c->sal(m, 0xA1, c->ent(m, 0xA1, 1) & 0xFE, 1); cmos_pon(m, 0x0B, 0x20, 0x20); bandera(c, PF_C, 0); break;
    case 7: cmos_pon(m, 0x0B, 0x20, 0); bandera(c, PF_C, 0); break;
    case 3: case 5: bandera(c, PF_C, 0); break;       /* la hora la lleva SOMA: DOS la cambia para el, no aqui */
    default: bandera(c, PF_C, 1); break;
    }
}

/* ---------------------------------------------------------------- el arranque */
static void vectores(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    static const uint8_t CON[] = { 0x33, 0x08, 0x09, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A };
    /* SOMA_1259_WINDOWS_95: vacios, solo los que son para los programas (60h a 66h) y el 79h. Antes lo estaban tambien del 67h al 6Fh y del 78h en adelante: Windows 95 llama al
     * arrancar a un vector que en los PC de verdad contesta (el 68h, donde estaria un depurador), y se iba al principio de la memoria */
    for (uint32_t i = 0; i < 0x100; i++) { int nada = (i >= 0x60 && i < 0x67) || i == 0x79; pcc_e16(c, i * 4, nada ? 0 : ENT + 16 * S_IRET); pcc_e16(c, i * 4 + 2, nada ? 0 : 0xF000); }
    c->perd.hay = 0; c->cr0 &= 0x9FFFFFFFu;                            /* y la cache, en marcha, como la deja cualquier BIOS */
    for (uint32_t i = 0; i < sizeof CON; i++) pcc_e16(c, CON[i] * 4u, (uint16_t)(ENT + 16u * CON[i]));
    for (uint32_t i = 0x0A; i <= 0x0F; i++) pcc_e16(c, i * 4, ENT + 0xF20);
    for (uint32_t i = 0x70; i < 0x78; i++) pcc_e16(c, i * 4, ENT + 0xF30);
    c->raton = 0xF0000000u | (ENT + 16u * 0x33); c->raton_ex = 0;
    pcc_e16(c, 0x0C * 4, RAT); pcc_e16(c, 0x74 * 4, RAT);   /* el raton: IRQ 4 en el XT, 12 en el AT */
    if (c->x87) pcc_e16(c, 0x75 * 4, X87);
    pcc_e16(c, 0x0E * 4, I_FD); pcc_e16(c, 0x76 * 4, I_HD);
    if (m->perfil->nivel >= PCN_286) pcc_e16(c, 0x70 * 4, ENT + 16 * S_RTC);
    pcc_e16(c, 8 * 4, RELOJ); pcc_e16(c, 9 * 4, TECL); pcc_e16(c, 0x1D * 4, CRTC); pcc_e16(c, 0x1E * 4, DISQ);
    for (int u = 0; u < 2; u++) {
        const struct pc_disco *d = &m->d[2 + u]; uint8_t *r = m->rom + HD(u);
        for (int i = 0; i < 16; i++) r[i] = 0;
        r[0] = (uint8_t)d->cil; r[1] = (uint8_t)(d->cil >> 8); r[2] = (uint8_t)d->cab; r[5] = r[6] = 0xFF; r[8] = d->cab > 8 ? 8 : 0; r[14] = (uint8_t)d->sec;
        pcc_e16(c, (u ? 0x46u : 0x41u) * 4, (uint16_t)(d->total ? HD(u) : ENT + 16 * S_IRET));
    }
}
static int post(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    int at = m->perfil->nivel >= PCN_286;
    if (m->post & 0x40) { m->cmos[0x0F] = 0; c->muerto = 1; return 0; }      /* SOMA_1273_REINICIO: ya habia arrancado: un programa ha saltado a FFFF:0000, que es como se reinicia un PC desde DOS */
    if (!(m->post & 0x7F)) {
        int caliente = b16(c, 0x72) == 0x1234;
        for (uint32_t i = 0; i < 256; i++) p8(c, i, 0);
        vectores(m);
        uint32_t discos = (m->d[2].total != 0) + (uint32_t)(m->d[3].total != 0);
        p16(c, 0x10, (c->x87 ? 0x0063u : 0x0061u) | (at ? 4u : 0)); p16(c, 0x13, 640); p8(c, 0x75, discos);      /* dos disquetes, texto de 80 columnas, 640 KB */
        p16(c, 0x1A, 0x1E); p16(c, 0x1C, 0x1E); p16(c, 0x80, 0x1E); p16(c, 0x82, 0x3E); p8(c, 0x96, at ? 0x10 : 0);
        m->cmos[0x10] = 0x44; m->cmos[0x14] = c->x87 ? 0x67 : 0x65; m->cmos[0x12] = (uint8_t)((m->d[2].total ? 0xF0 : 0) | (m->d[3].total ? 0x0F : 0)); m->cmos[0x19] = m->d[2].total ? 47 : 0; m->cmos[0x1A] = m->d[3].total ? 47 : 0; m->cmos[0x15] = 0x80; m->cmos[0x16] = 2; m->cmos[0x0A] = 0x26; m->cmos[0x0B] = 2; m->cmos[0x0D] = 0x80;
        { uint32_t e = m->ram_n > 0x100000 ? (m->ram_n - 0x100000) / 1024 : 0; if (e > 0xFFFF) e = 0xFFFF; m->cmos[0x17] = m->cmos[0x30] = (uint8_t)e; m->cmos[0x18] = m->cmos[0x31] = (uint8_t)(e >> 8); }
        static const uint8_t P[][2] = { { 0x20, 0x11 }, { 0x21, 0x08 }, { 0x21, 0x04 }, { 0x21, 0x01 }, { 0xA0, 0x11 }, { 0xA1, 0x70 }, { 0xA1, 0x02 }, { 0xA1, 0x01 },
            { 0x21, 0xA8 }, { 0xA1, 0xAF }, { 0x43, 0x36 }, { 0x40, 0 }, { 0x40, 0 }, { 0x43, 0x54 }, { 0x41, 18 }, { 0x43, 0xB6 } };
        for (uint32_t i = 0; i < sizeof P / sizeof P[0]; i++) c->sal(m, P[i][0], P[i][1], 1);
        if (c->x87) c->sal(m, 0xA1, 0x8F, 1);          /* con coprocesador, su IRQ abierta */
        c->pide_salir = 0;
        { int y, mo, d, h, mi, s, ds; pcm_fecha(m, &y, &mo, &d, &h, &mi, &s, &ds); uint32_t t = (uint32_t)(((uint64_t)(h * 3600 + mi * 60 + s) * PC_HZ) >> 16); p16(c, 0x6C, t); p16(c, 0x6E, t >> 16); }
        modo_pon(m, 3);
        if (caliente) { m->post = 0x40; return 0; }
        pcm_pitido(m, 90);                            /* SOMA_1207_PC_SONIDO: todo bien, como los de entonces */
        dice(m, "SOMA PC BIOS 1.0\n", 0x0F); dice(m, "(C) 2026 mlalejandre. Licencia MIT.\n\n", 7);
        dice(m, m->perfil->nombre, 0x0F); dice(m, ", ", 7); dice(m, m->perfil->cpu, 7); if (c->x87 && m->perfil->nivel == PCN_386) dice(m, " y coprocesador", 7);
        dice(m, "\n\n", 7);
        m->post = 1;
    }
    if (m->post < 11) {                               /* contar la memoria, como entonces: diez pasos de unos 40 ms */
        uint32_t k = m->ram_n / 1024 * (uint32_t)(m->post) / 10;
        cursor_pon(m, 0, 5, 0); dice(m, "Memoria: ", 7); dice_n(m, k, 0x0F); dice(m, " KB", 7);
        m->post++; m->alarma = pcm_ahora(m) + PC_HZ / 25;
        return 1;
    }
    dice(m, " correcta\n", 7);
    for (int u = 0; u < 4; u++) {
        const struct pc_disco *d = &m->d[u];
        if (u >= 2 && !d->total) continue;
        dice(m, u == 0 ? "Unidad A: " : u == 1 ? "Unidad B: " : u == 2 ? "Disco duro 1: " : "Disco duro 2: ", 7);
        if (!d->total) dice(m, "vac\xA1" "a", 7);
        else { dice_n(m, u < 2 ? d->total / 2 : d->total / 2048, 0x0F); dice(m, u < 2 ? " KB" : " MB", 0x0F); }
        dice(m, "\n", 7);
    }
    dice(m, "\n", 7);
    m->post = 0x40;
    return 0;
}
/* SOMA_1275_OTRO_ARRANQUE: hay programas que reinician con la INT 19h, que no pasa por el arranque de la BIOS. El DOS nuevo se carga encima del viejo, y si llegaba el reloj o una
 * tecla (soltar el Intro con que se ha pedido), se iba a una rutina a medio pisar que nunca decia «ya esta»: DOS arrancaba, pero el teclado no volvia a avisar. Todo lo que
 * apunte a la memoria que el sistema nuevo va a usar vuelve a ser de la BIOS, y lo que estuviera a medias se da por acabado. Lo que alguien haya dejado por encima de esa
 * memoria (0040:0013) se respeta: es como se arranca un disquete guardado en la memoria */
static void otra_vez(struct pc_maq *m)
{
    struct pcc *c = &m->c; int at = m->perfil->nivel >= PCN_286; uint32_t v[256], tope = b16(c, 0x13) * 64u;
    for (uint32_t i = 0; i < 256; i++) v[i] = pcc_l16(c, i * 4) | (uint32_t)pcc_l16(c, i * 4 + 2) << 16;
    vectores(m);
    for (uint32_t i = 0; i < 0x78; i++) { uint32_t s = v[i] >> 16; if ((s >= tope && s < 0xA000) || (s >= 0xC000 && s < 0xC800)) { pcc_e16(c, i * 4, (uint16_t)v[i]); pcc_e16(c, i * 4 + 2, (uint16_t)s); } }
    static const uint8_t P[][2] = { { 0x20, 0x11 }, { 0x21, 0x08 }, { 0x21, 0x04 }, { 0x21, 0x01 }, { 0x21, 0xA8 }, { 0x43, 0x36 }, { 0x40, 0 }, { 0x40, 0 }, { 0xA0, 0x11 }, { 0xA1, 0x70 }, { 0xA1, 0x02 }, { 0xA1, 0x01 }, { 0xA1, 0xAF } };
    for (uint32_t i = 0; i < (at ? sizeof P / sizeof P[0] : 8); i++) c->sal(m, P[i][0], P[i][1], 1);
    if (c->x87) c->sal(m, 0xA1, 0x8F, 1);
    (void)c->ent(m, 0x60, 1); m->k_cfg = 0x45; m->k_espera = m->k_param = 0; p16(c, 0x17, 0); p16(c, 0x1C, b16(c, 0x1A)); pcr_reinicia(m); m->hecho = 0;
    if (m->red) (void)m->red(m->ctx, m, 0xFF);                   /* D: y S:, otra vez cuando DOS este en marcha */
}
/* INT 19h: el primer disco del que se pueda arrancar */
static int arranca(struct pc_maq *m)
{
    struct pcc *c = &m->c;
    static const uint8_t ORDEN[2][4] = { { 0, 2, 1, 3 }, { 2, 0, 1, 3 } };
    uint32_t i = m->post & 0x3F; if (m->hecho) otra_vez(m);
    if (i >= 4) {                                     /* no hay ninguno: a la tecla, otra vez */
        if (b16(c, 0x1A) == b16(c, 0x1C)) return 1;
        p16(c, 0x1A, b16(c, 0x1C)); dice(m, "\n", 7); i = 0; m->post = 0x40;
    }
    if (!i && m->tor.paso == 9) m->tor.paso = 0;
    m->tor.tipo = m->tor.en = 0;
    for (; i < 4; i++, m->post = (uint8_t)(0x40 | i)) {
        if (ORDEN[m->arranque & 1][i] == 2 && !(m->arranque & 1) && m->tor.paso != 9) { int r = tor_toca(m); if (r == 3) { m->post = 0x40; return 0; } if (r) return r; }
        int u = ORDEN[m->arranque & 1][i];
        if (!m->d[u].total) continue;
        int r = pasa_sectores(m, u, 0, 1, 0x7C00, 0);
        if (r == 1) return 2;
        if (r) continue;
        const uint8_t *s = m->sec_buf;
        if (s[510] != 0x55 || s[511] != 0xAA) { int k = 1; while (k < 10 && s[2 * k] == s[0] && s[2 * k + 1] == s[1]) k++; if (u >= 2 || s[0] < 6 || k == 10) continue; }   /* los disquetes de los primeros anos (DOS 1, CP/M-86) no llevan la firma: vale lo que no este vacio, como en el AT */
        m->d[u].cambiado = 0;
        c->r[PC_DX].d = (uint32_t)(u < 2 ? u : 0x80 + u - 2);
        c->r[PC_AX].d = 0; c->r[PC_SP].d = 0x7C00;
        for (int k = 0; k < 6; k++) if (k != PC_CS) { c->s[k].sel = 0; c->s[k].base = 0; }
        c->fl |= PF_I;
        pcc_salta_a(c, 0, 0x7C00);
        m->post = 0x40; m->hecho = 1;
        return 0;
    }
    dice(m, "No hay ning\xA3n disco de arranque.\nPon un disquete de sistema en A:, o un CD de arranque, y pulsa una tecla.\n", 0x0F);
    c->fl |= PF_I;
    return 1;
}

int pcb_servicio(void *x, uint8_t n)
{
    struct pc_maq *m = (struct pc_maq *)x; struct pcc *c = &m->c;
    switch (n) {
    case 0x08: {
        uint32_t t = b16(c, 0x6C) | (uint32_t)b16(c, 0x6E) << 16;
        if (++t >= 0x1800B0) { t = 0; p8(c, 0x70, 1); }
        p16(c, 0x6C, t); p16(c, 0x6E, t >> 16);
        if (!(t & 7)) pcr_vigila(m);
        if (m->red) (void)m->red(m->ctx, m, 0xFE);      /* SOMA_1261_UNIDADES */
        return 0; }
    case 0x33: pcr_int33(m); return 0;
    case S_RTC: pcc_flags_pon(c, (pcc_flags(c) & ~1u) | (uint32_t)int70(m)); return 0;
    case 0x74: { int ps2 = AH ? pcp_irq(m, AL) : 0; uint32_t f = pcc_flags(c) & ~(uint32_t)(PF_C | PF_Z); if (ps2) { c->s[PC_DS].sel = 0x40; c->s[PC_DS].base = 0x400; f |= PF_C | PF_Z; } else if (pcr_irq(m)) f |= PF_C; pcc_flags_pon(c, f); return 0; }
    case 0x09: { uint8_t s = AL; int suya = !(pcc_flags(c) & 1); if (m->perfil->nivel < PCN_286) { uint32_t v = m->p61; c->sal(m, 0x61, v | 0x80, 1); c->sal(m, 0x61, v & 0x7F, 1); }
        uint32_t f = pcc_flags(c) & ~1u; if (!suya && tecla(m, s)) f |= 1; pcc_flags_pon(c, f); return 0; }
    case 0x10: { int vig = pcc_vedado(c, 0x3D4); toca_texto(m); if (vig) { int hay = int10_ventana(m); pcc_flags_pon(c, (pcc_flags(c) & ~(uint32_t)PF_C) | (hay ? PF_C : 0)); return 0; }      /* SOMA_1290_VENTANA_DOS */
        pcc_flags_pon(c, pcc_flags(c) & ~(uint32_t)PF_C); if (AH == 0x4F) return pcg_vbe(m);      /* SOMA_1214_PC_SVGA */
        int10(m); return 0; }
    case 0x8D: BX = m->vig_k; return 0;
    case 0x8E: ventana_sigue(m); return 0;
    case 0x84: pcg_ventana(m); return 0;
    case 0x11: AX = b16(c, 0x10); return 0;
    case 0x12: AX = b16(c, 0x13); return 0;
    case 0x13: pcm_caja_bios(m, 0); return int13(m);
    case 0x8A: pcm_caja_bios(m, 0); return hd_puertos(m, n);
    case 0x8B: case 0x8C: return hd_puertos(m, n);
    case 0x14: AH = 0x80; return 0;                   /* sin puerto serie */
    case 0x15: return int15(m);
    case 0x16: return int16(m);
    case 0x17: AH = 0x01; return 0;                   /* sin impresora: tiempo agotado */
    case 0x18: case 0x19: return arranca(m);
    case 0x1A: int1a(m); return 0;
    case S_POST: return post(m);
    case 0xA0: { int e = apm_n(m, 0); if (e) AH = (uint8_t)e; pcc_flags_pon(c, (pcc_flags(c) & ~(uint32_t)PF_C) | (e ? PF_C : 0)); return 0; }      /* SOMA_1270_APAGAR: por las puertas, sin INT: el acarreo, tal cual */
    case 0x80: case 0x81: case 0x82: case 0x83: case 0x86: case 0x87: if (n == 0x80) pcm_caja_bios(m, 1); if (m->red) return m->red(m->ctx, m, n); pcc_flags_pon(c, (pcc_flags(c) & ~(uint32_t)PF_Z) | PF_C); return 0;
    default: return 0;
    }
}
