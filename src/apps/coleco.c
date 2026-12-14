/* SOMA_704_COLECOVISION: ver coleco.h */
#include "coleco.h"
#include <stddef.h>

#define CICLOS_LINEA 228
#define EST_MAGIA 0x31305643u              /* "CV01" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }

int cv_cabecera(const uint8_t *rom, uint32_t tam)
{
    if (tam < 2) return 0;
    if ((rom[0] == 0xAA && rom[1] == 0x55) || (rom[0] == 0x55 && rom[1] == 0xAA)) return 1;
    if (tam > 0x8000 && tam % 0x4000 == 0) { const uint8_t *u = rom + tam - 0x4000; return (u[0] == 0xAA && u[1] == 0x55) || (u[0] == 0x55 && u[1] == 0xAA); }
    return 0;
}
/* ---------------------------------------------------------------- memoria */
uint8_t cv_lee(struct coleco *c, uint16_t a)
{
    if (a < 0x2000) return c->bios[a];
    if (a < 0x6000) return 0xFF;
    if (a < 0x8000) return c->ram[a & 0x3FF];
    if (!c->megacart) { uint32_t p = a - 0x8000u; return p < c->rom_tam ? c->rom[p] : 0xFF; }
    /* MegaCart: 8000-BFFF, el ultimo banco (el de la cabecera); C000-FFFF, el elegido. Leer de FFC0-FFFF elige */
    if (a < 0xC000) return c->rom[(c->bancos - 1) * 0x4000u + (a & 0x3FFF)];
    if (a >= 0xFFC0) c->banco = (uint32_t)(a & 0x3F) & (c->bancos - 1);
    return c->rom[c->banco * 0x4000u + (a & 0x3FFF)];
}
void cv_esc(struct coleco *c, uint16_t a, uint8_t v)
{
    if (a >= 0x6000 && a < 0x8000) { c->ram[a & 0x3FF] = v; return; }
    if (c->megacart && a >= 0xFFC0) c->banco = (uint32_t)(a & 0x3F) & (c->bancos - 1);   /* algunos juegos eligen escribiendo */
}
/* ---------------------------------------------------------------- puertos (A7-A5) */
/* lo que da un mando (a nivel bajo lo pulsado): en modo palanca la cruceta y el boton izquierdo; en modo teclado, la tecla y el
 * derecho */
static uint8_t mando(const struct coleco *c, int j)
{
    static const uint8_t TECLA[16] = { 0x0A, 0x0D, 0x07, 0x0C, 0x02, 0x03, 0x0E, 0x05, 0x01, 0x0B, 0x09, 0x06, 0x0F, 0x0F, 0x0F, 0x0F };
    uint8_t b = c->botones[j];
    if (c->modo_teclado) return (uint8_t)(0x30 | TECLA[c->tecla[j] & 15] | ((b & CV_FUEGO_D) ? 0 : 0x40));
    uint8_t v = 0x7F;
    if (b & CV_ARRIBA) v &= (uint8_t)~0x01;
    if (b & CV_DCHA) v &= (uint8_t)~0x02;
    if (b & CV_ABAJO) v &= (uint8_t)~0x04;
    if (b & CV_IZQ) v &= (uint8_t)~0x08;
    if (b & CV_FUEGO_I) v &= (uint8_t)~0x40;
    return v;
}
uint8_t cv_ent(struct coleco *c, uint8_t p)
{
    switch (p & 0xE0) {
    case 0xA0: if (p & 1) { uint8_t r = tms_estado(&c->vdp); c->irq_ant = c->vdp.irq; return r; } return tms_lee(&c->vdp);
    case 0xE0: return mando(c, (p >> 1) & 1);
    default: return 0xFF;
    }
}
void cv_sal(struct coleco *c, uint8_t p, uint8_t v)
{
    switch (p & 0xE0) {
    case 0x80: c->modo_teclado = 1; return;
    case 0xC0: c->modo_teclado = 0; return;
    case 0xA0: if (p & 1) tms_ctrl(&c->vdp, v); else tms_dato(&c->vdp, v); return;
    case 0xE0: if (c->deco_oye) c->deco_oye(c->deco_ctx, 0, v, c->ciclos); sn_escribe(&c->psg, v); return;   /* SOMA_785 */
    default: return;
    }
}
static uint8_t z_lee(void *x, uint16_t a) { return cv_lee((struct coleco *)x, a); }
static void z_esc(void *x, uint16_t a, uint8_t v) { cv_esc((struct coleco *)x, a, v); }
static uint8_t z_ent(void *x, uint16_t p) { return cv_ent((struct coleco *)x, (uint8_t)p); }
static void z_sal(void *x, uint16_t p, uint8_t v) { cv_sal((struct coleco *)x, (uint8_t)p, v); }
static void engancha(struct coleco *c) { c->z.ctx = c; c->z.lee = z_lee; c->z.esc = z_esc; c->z.ent = z_ent; c->z.sal = z_sal; }

/* ---------------------------------------------------------------- la consola */
void cv_reinicia(struct coleco *c)
{
    tms_reinicia(&c->vdp);
    sn_reinicia(&c->psg, c->pal ? 3546893u : 3579545u);
    for (uint32_t i = 0; i < sizeof c->ram; i++) c->ram[i] = 0;
    c->modo_teclado = 0; c->banco = 0; c->irq_ant = 0;
    c->tecla[0] = c->tecla[1] = CV_SIN_TECLA;
    z80_reinicia(&c->z); engancha(c);
    c->ciclo_linea = 0; c->cuadros = 0;
    for (int i = 0; i < TMS_ANCHO * TMS_ALTO; i++) c->pantalla[i] = 0;
}
int cv_carga(struct coleco *c, uint8_t *rom, uint32_t tam, const uint8_t *bios, uint32_t bios_tam, int region, const char *ruta)
{
    if (tam % 1024 == 512 && tam > 512) { for (uint32_t i = 0; i + 512 < tam; i++) rom[i] = rom[i + 512]; tam -= 512; }
    if (tam < 0x400 || tam > CV_ROM_MAX) return -1;
    if (!bios || bios_tam != CV_BIOS) return -2;
    int fs = c->psg.frec_salida;
    uint8_t *z = (uint8_t *)c; for (uint32_t i = 0; i < sizeof *c; i++) z[i] = 0;
    c->rom = rom; c->rom_tam = tam; c->bios = bios;
    c->megacart = tam > 0x8000;
    if (c->megacart) {
        if (tam % 0x4000) return -1;
        uint32_t b = tam / 0x4000, p = 1; while (p < b) p <<= 1;
        if (p != b) return -1;                                          /* los MegaCart son potencias de dos */
        c->bancos = b;
    }
    c->pal = region == 2;
    c->lineas = c->pal ? 313 : 262;
    c->psg.frec_salida = fs;
    const char *n = ruta ? ruta : ""; for (const char *q = n; *q; q++) if (*q == '/') n = q + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { c->titulo[k] = n[k]; k++; }
    c->titulo[k] = 0;
    cv_reinicia(c);
    return 0;
}
void cv_cuadro(struct coleco *c)
{
    for (int y = 0; y < c->lineas; y++) {
        if (y == TMS_ALTO) tms_fin_cuadro(&c->vdp);
        while (c->ciclo_linea < CICLOS_LINEA) {
            if (c->vdp.irq && !c->irq_ant) c->ciclo_linea += z80_nmi(&c->z);   /* la interrupcion del video, por flanco, a la NMI */
            c->irq_ant = c->vdp.irq;
            if (c->deco_traza) c->deco_traza(c->deco_ctx, c->z.pc);     /* SOMA_785 */
            int n = z80_paso(&c->z);
            if (n <= 0) n = 4;
            c->ciclo_linea += n; c->ciclos += n;
            sn_avanza(&c->psg, n);
        }
        c->ciclo_linea -= CICLOS_LINEA;
        if (y < TMS_ALTO) tms_linea(&c->vdp, y, c->destino ? c->destino + y * TMS_ANCHO : 0);
    }
    c->cuadros++;
}
uint32_t cv_rom_dir(const struct coleco *c, uint16_t a)
{
    if (a < 0x8000) return 0xFFFFFFFFu;
    if (!c->megacart) { uint32_t p = a - 0x8000u; return p < c->rom_tam ? p : 0xFFFFFFFFu; }
    return a < 0xC000 ? (c->bancos - 1) * 0x4000u + (a & 0x3FFF) : c->banco * 0x4000u + (a & 0x3FFF);
}
void cv_pon_salida(struct coleco *c, int frec) { sn_salida(&c->psg, frec); }
int cv_saca(struct coleco *c, int16_t *o, int max) { return sn_saca(&c->psg, o, max); }

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct coleco, rom))
uint32_t cv_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t cv_estado_guarda(const struct coleco *c, uint8_t *b, uint32_t cap)
{
    uint32_t t = cv_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, c, EST_HASTA);
    return t;
}
int cv_estado_carga(struct coleco *c, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != cv_estado_tam() || n < t) return -1;
    static struct coleco tmp;
    cp(&tmp, b + 8, EST_HASTA);
    if (tmp.megacart != c->megacart) return -1;
    int fs = c->psg.frec_salida; uint8_t bot[2] = { c->botones[0], c->botones[1] }, tec[2] = { c->tecla[0], c->tecla[1] };
    cp(c, &tmp, EST_HASTA);
    engancha(c);
    c->botones[0] = bot[0]; c->botones[1] = bot[1]; c->tecla[0] = tec[0]; c->tecla[1] = tec[1];
    sn_sanea(&c->psg); sn_salida(&c->psg, fs);
    c->vdp.dir &= 0x3FFF; c->vdp.latch &= 1; c->vdp.irq = c->vdp.irq != 0; c->irq_ant = c->irq_ant != 0;
    if (c->megacart) c->banco &= c->bancos - 1; else c->banco = 0;
    c->modo_teclado &= 1;
    if (c->ciclo_linea < 0 || c->ciclo_linea > CICLOS_LINEA) c->ciclo_linea = 0;
    if (c->lineas != 262 && c->lineas != 313) c->lineas = 262;
    return 0;
}
