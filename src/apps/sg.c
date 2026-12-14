/* SOMA_703_SG1000: ver sg.h */
#include "sg.h"
#include <stddef.h>

#define CICLOS_LINEA 228
#define EST_MAGIA 0x31304753u              /* "SG01" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }

/* ---------------------------------------------------------------- memoria */
static uint8_t banco(const struct sg *s, uint32_t b, uint16_t a)
{
    uint32_t p = ((b & (s->bancos - 1)) << 14) | (a & 0x3FFF);
    return p < s->rom_tam ? s->rom[p] : 0xFF;
}
uint8_t sg_lee(struct sg *s, uint16_t a)
{
    if (a >= 0xC000) return s->ram[a & 0x7FF];
    if (s->mapeador) {                                       /* el de Sega, como en la Master System (el primer KB, fijo) */
        if (a < 0x400) return s->rom[a];
        return banco(s, s->marco[1 + (a >> 14)], a);
    }
    if (a >= 0x8000 && s->rom_tam <= 0x8000) return s->ram_cart[a & 0x1FFF];
    return a < s->rom_tam ? s->rom[a] : 0xFF;
}
void sg_esc(struct sg *s, uint16_t a, uint8_t v)
{
    if (a >= 0xC000) { s->ram[a & 0x7FF] = v; if (s->mapeador && a >= 0xFFFD) s->marco[a - 0xFFFC] = v; return; }
    if (!s->mapeador && a >= 0x8000 && s->rom_tam <= 0x8000) s->ram_cart[a & 0x1FFF] = v;
}
/* ---------------------------------------------------------------- puertos (solo cuentan A7 y A6, y A0) */
uint8_t sg_ent(struct sg *s, uint8_t p)
{
    switch (p & 0xC1) {
    case 0x80: return tms_lee(&s->vdp);
    case 0x81: { uint8_t r = tms_estado(&s->vdp); s->z.irq = s->vdp.irq; return r; }
    case 0xC0: return (uint8_t)~((s->botones[0] & 0x3F) | (s->botones[1] & 3) << 6);
    case 0xC1: return (uint8_t)~(((s->botones[1] >> 2) & 15) | 0x00) | 0xF0;   /* las lineas de arriba del puerto B, sin nada */
    default: return 0xFF;
    }
}
void sg_sal(struct sg *s, uint8_t p, uint8_t v)
{
    switch (p & 0xC0) {
    case 0x40: if (s->deco_oye) s->deco_oye(s->deco_ctx, 0, v, s->ciclos); sn_escribe(&s->psg, v); return;   /* SOMA_783 */
    case 0x80: if (p & 1) tms_ctrl(&s->vdp, v); else tms_dato(&s->vdp, v); s->z.irq = s->vdp.irq; return;
    default: return;
    }
}
static uint8_t z_lee(void *c, uint16_t a) { return sg_lee((struct sg *)c, a); }
static void z_esc(void *c, uint16_t a, uint8_t v) { sg_esc((struct sg *)c, a, v); }
static uint8_t z_ent(void *c, uint16_t p) { return sg_ent((struct sg *)c, (uint8_t)p); }
static void z_sal(void *c, uint16_t p, uint8_t v) { sg_sal((struct sg *)c, (uint8_t)p, v); }
static void engancha(struct sg *s) { s->z.ctx = s; s->z.lee = z_lee; s->z.esc = z_esc; s->z.ent = z_ent; s->z.sal = z_sal; }

/* ---------------------------------------------------------------- la consola */
void sg_reinicia(struct sg *s)
{
    tms_reinicia(&s->vdp);
    sn_reinicia(&s->psg, s->pal ? 3546893u : 3579545u);
    for (uint32_t i = 0; i < sizeof s->ram; i++) s->ram[i] = 0;
    for (uint32_t i = 0; i < sizeof s->ram_cart; i++) s->ram_cart[i] = 0;
    s->marco[0] = 0; s->marco[1] = 0; s->marco[2] = 1; s->marco[3] = 2;
    z80_reinicia(&s->z); engancha(s);
    s->z.im = 1; s->z.bus_irq = 0xFF;                                   /* SOMA_705: el bus queda a FF al atender */
    s->ciclo_linea = 0; s->cuadros = 0; s->pausa_ant = 0;
    for (int i = 0; i < TMS_ANCHO * TMS_ALTO; i++) s->pantalla[i] = 0;
}
int sg_carga(struct sg *s, uint8_t *rom, uint32_t tam, int region, const char *ruta)
{
    if (tam % 1024 == 512 && tam > 512) { for (uint32_t i = 0; i + 512 < tam; i++) rom[i] = rom[i + 512]; tam -= 512; }   /* copiadora */
    if (tam < 0x1000 || tam > SG_ROM_MAX) return -1;
    int fs = s->psg.frec_salida;
    uint8_t *z = (uint8_t *)s; for (uint32_t i = 0; i < sizeof *s; i++) z[i] = 0;
    s->rom = rom; s->rom_tam = tam;
    s->mapeador = tam > 0xC000;
    uint32_t b = 1; while (b * 16384 < tam) b <<= 1;
    s->bancos = b;
    s->pal = region == 2;
    s->lineas = s->pal ? 313 : 262;
    s->psg.frec_salida = fs;
    /* el titulo: el nombre del archivo, sin la carpeta ni la extension */
    const char *n = ruta ? ruta : ""; for (const char *q = n; *q; q++) if (*q == '/') n = q + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { s->titulo[k] = n[k]; k++; }
    s->titulo[k] = 0;
    sg_reinicia(s);
    return 0;
}
void sg_cuadro(struct sg *s)
{
    int pausa = (s->botones[0] & SG_PAUSA) != 0;
    if (pausa && !s->pausa_ant) s->ciclo_linea += z80_nmi(&s->z);           /* el boton de pausa va a la NMI */
    s->pausa_ant = pausa;
    for (int y = 0; y < s->lineas; y++) {
        if (y == TMS_ALTO) { tms_fin_cuadro(&s->vdp); }
        s->z.irq = s->vdp.irq;
        while (s->ciclo_linea < CICLOS_LINEA) {
            if (s->deco_traza) s->deco_traza(s->deco_ctx, s->z.pc);   /* SOMA_783 */
            int c = z80_paso(&s->z);
            if (c <= 0) c = 4;
            s->ciclo_linea += c; s->ciclos += c;
            sn_avanza(&s->psg, c);
        }
        s->ciclo_linea -= CICLOS_LINEA;
        if (y < TMS_ALTO) tms_linea(&s->vdp, y, s->destino ? s->destino + y * TMS_ANCHO : 0);
    }
    s->cuadros++;
}
uint32_t sg_rom_dir(const struct sg *s, uint16_t a)
{
    if (a >= 0xC000) return 0xFFFFFFFFu;
    if (s->mapeador) {
        if (a < 0x400) return a;
        uint32_t p = ((s->marco[1 + (a >> 14)] & (s->bancos - 1)) << 14) | (a & 0x3FFF);
        return p < s->rom_tam ? p : 0xFFFFFFFFu;
    }
    if (a >= 0x8000 && s->rom_tam <= 0x8000) return 0xFFFFFFFFu;     /* la RAM del cartucho */
    return a < s->rom_tam ? a : 0xFFFFFFFFu;
}
void sg_pon_salida(struct sg *s, int frec) { sn_salida(&s->psg, frec); }
int sg_saca(struct sg *s, int16_t *o, int max) { return sn_saca(&s->psg, o, max); }

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct sg, rom))
uint32_t sg_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t sg_estado_guarda(const struct sg *s, uint8_t *b, uint32_t cap)
{
    uint32_t t = sg_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, s, EST_HASTA);
    return t;
}
int sg_estado_carga(struct sg *s, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != sg_estado_tam() || n < t) return -1;
    static struct sg tmp;
    cp(&tmp, b + 8, EST_HASTA);
    if (tmp.bancos != s->bancos || tmp.mapeador != s->mapeador) return -1;
    int fs = s->psg.frec_salida; uint8_t bot[2] = { s->botones[0], s->botones[1] };
    cp(s, &tmp, EST_HASTA);
    engancha(s);
    s->botones[0] = bot[0]; s->botones[1] = bot[1];
    sn_sanea(&s->psg); sn_salida(&s->psg, fs);
    s->vdp.dir &= 0x3FFF; s->vdp.latch &= 1; s->vdp.irq = s->vdp.irq != 0;
    if (s->ciclo_linea < 0 || s->ciclo_linea > CICLOS_LINEA) s->ciclo_linea = 0;
    if (s->lineas != 262 && s->lineas != 313) s->lineas = 262;
    return 0;
}
