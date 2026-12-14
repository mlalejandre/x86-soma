/* SOMA_705_MSX: ver msx.h */
#include "msx.h"
#include <stddef.h>

#define CICLOS_LINEA 228
#define EST_MAGIA 0x3158534Du              /* "MSX1" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }

const char *msx_mapeador_nombre(int t)
{
    static const char *const N[] = { "sin mapeador", "Konami", "Konami con SCC", "ASCII 8 KB", "ASCII 16 KB" };
    return t >= 0 && t <= MSX_ASCII16 ? N[t] : "?";
}
int msx_cabecera(const uint8_t *rom, uint32_t tam)
{
    for (uint32_t p = 0; p + 2 <= tam && p < 0x10000; p += 0x4000) if (rom[p] == 'A' && rom[p + 1] == 'B') return 1;
    return 0;
}
/* el tipo de MegaROM, por las escrituras del codigo (LD (nnnn),A) en las direcciones de cada mapeador, como hacen los emuladores */
int msx_adivina(const uint8_t *rom, uint32_t tam)
{
    if (tam <= 0x10000) return MSX_PLANO;
    int v[5] = { 0, 0, 0, 0, 0 };
    for (uint32_t i = 0; i + 2 < tam; i++) {
        if (rom[i] != 0x32) continue;
        uint16_t a = (uint16_t)(rom[i + 1] | rom[i + 2] << 8);
        switch (a) {
        case 0x5000: case 0x9000: case 0xB000: v[MSX_KONAMI_SCC]++; break;
        case 0x4000: case 0x8000: case 0xA000: v[MSX_KONAMI]++; break;
        case 0x6800: case 0x7800: v[MSX_ASCII8]++; break;
        case 0x6000: v[MSX_KONAMI]++; v[MSX_ASCII8]++; v[MSX_ASCII16]++; break;
        case 0x7000: v[MSX_KONAMI_SCC]++; v[MSX_ASCII8]++; v[MSX_ASCII16]++; break;
        case 0x77FF: v[MSX_ASCII16]++; break;
        default: break;
        }
    }
    int mejor = MSX_KONAMI_SCC;                                          /* a igualdad: SCC, Konami, ASCII 8, ASCII 16 */
    static const int ORDEN[4] = { MSX_KONAMI_SCC, MSX_KONAMI, MSX_ASCII8, MSX_ASCII16 };
    for (int k = 1; k < 4; k++) if (v[ORDEN[k]] > v[mejor]) mejor = ORDEN[k];
    if (!v[mejor]) return MSX_ASCII16;
    return mejor;
}

/* ---------------------------------------------------------------- el SCC de Konami */
static int scc_visible(const struct msx *m) { return m->mapeador == MSX_KONAMI_SCC && (m->banco[2] & 0x3F) == 0x3F; }
static void scc_esc(struct msx_scc *s, uint8_t r, uint8_t v)
{
    if (r < 0x80) { s->onda[r >> 5][r & 31] = (int8_t)v; if (r >= 0x60) s->onda[4][r & 31] = (int8_t)v; return; }   /* el 4 y el 5 comparten onda */
    if (r >= 0xA0) return;
    r &= 0x0F;
    if (r < 10) { int c = r >> 1; s->per[c] = (uint16_t)((r & 1) ? ((s->per[c] & 0xFF) | (v & 15) << 8) : ((s->per[c] & 0xF00) | v)); }
    else if (r < 15) s->vol[r - 10] = v & 15;
    else s->activo = v & 31;
}
static int32_t scc_avanza(struct msx_scc *s, int ciclos)
{
    int32_t suma = 0;
    for (int c = 0; c < 5; c++) {
        uint32_t p = (uint32_t)s->per[c] + 1;
        s->cnt[c] += (uint32_t)ciclos;
        if (s->cnt[c] >= p) { uint32_t k = s->cnt[c] / p; s->cnt[c] -= k * p; s->pos[c] = (uint8_t)((s->pos[c] + k) & 31); }
        if ((s->activo >> c) & 1) suma += s->onda[c][s->pos[c]] * s->vol[c];
    }
    return suma;
}

/* ---------------------------------------------------------------- el cartucho */
static uint8_t cart_lee(struct msx *m, uint16_t a)
{
    if (m->mapeador == MSX_PLANO) { uint32_t p = (uint32_t)a - m->base; return a >= m->base && p < m->rom_tam ? m->rom[p] : 0xFF; }
    if (a < 0x4000 || a >= 0xC000) return 0xFF;
    if (scc_visible(m) && a >= 0x9800 && a < 0x9880) return (uint8_t)m->scc.onda[(a & 0x7F) >> 5][a & 31];
    uint32_t p;
    if (m->mapeador == MSX_ASCII16) { uint32_t b = m->banco[a < 0x8000 ? 0 : 2]; p = (b * 0x4000u + (a & 0x3FFF)) % (m->bancos8 * 0x2000u); }
    else { uint32_t b = m->banco[(a - 0x4000) >> 13] & (m->bancos8 - 1); p = b * 0x2000u + (a & 0x1FFF); }
    return p < m->rom_tam ? m->rom[p] : 0xFF;
}
static void cart_esc(struct msx *m, uint16_t a, uint8_t v)
{
    switch (m->mapeador) {
    case MSX_KONAMI:
        if (a >= 0x6000 && a < 0xC000) m->banco[(a - 0x4000) >> 13] = v;
        return;
    case MSX_KONAMI_SCC:
        if (scc_visible(m) && a >= 0x9800 && a < 0xA000) { scc_esc(&m->scc, (uint8_t)(a & 0xFF), v); return; }
        if ((a & 0x1800) == 0x1000 && a >= 0x5000 && a < 0xC000) m->banco[(a - 0x4000) >> 13] = v;   /* 5000, 7000, 9000, B000 */
        return;
    case MSX_ASCII8:
        if (a >= 0x6000 && a < 0x8000) m->banco[(a >> 11) & 3] = v;
        return;
    case MSX_ASCII16:
        if (a >= 0x6000 && a < 0x6800) m->banco[0] = v;
        else if (a >= 0x7000 && a < 0x7800) m->banco[2] = v;
        return;
    default: return;
    }
}
/* ---------------------------------------------------------------- memoria: el slot de cada pagina */
uint8_t msx_lee(struct msx *m, uint16_t a)
{
    switch ((m->ppi_a >> ((a >> 14) * 2)) & 3) {
    case 0: return a < 0x8000 ? m->bios[a] : a < 0xC000 && m->bios_logo ? m->bios_logo[a & 0x3FFF] : 0xFF;
    case 1: return cart_lee(m, a);
    case 2: return 0xFF;
    default: return m->ram[a];
    }
}
void msx_esc(struct msx *m, uint16_t a, uint8_t v)
{
    switch ((m->ppi_a >> ((a >> 14) * 2)) & 3) {
    case 1: cart_esc(m, a, v); return;
    case 3: m->ram[a] = v; return;
    default: return;
    }
}
/* ---------------------------------------------------------------- puertos */
uint8_t msx_ent(struct msx *m, uint8_t p)
{
    switch (p) {
    case 0x98: return tms_lee(&m->vdp);
    case 0x99: { uint8_t r = tms_estado(&m->vdp); m->z.irq = m->vdp.irq; return r; }
    case 0xA2:
        if (m->psg.dir == 14) return (uint8_t)(0x7F & ~(m->joy[(m->psg.reg[15] >> 6) & 1] & 0x3F));   /* el joystick elegido, a nivel bajo */
        return ay_lee_reg(&m->psg);
    case 0xA8: return m->ppi_a;
    case 0xA9: { int f = m->ppi_c & 15; return f < 11 ? (uint8_t)~m->teclado[f] : 0xFF; }
    case 0xAA: return m->ppi_c;
    default: return 0xFF;
    }
}
void msx_sal(struct msx *m, uint8_t p, uint8_t v)
{
    switch (p) {
    case 0x98: tms_dato(&m->vdp, v); return;
    case 0x99: tms_ctrl(&m->vdp, v); m->z.irq = m->vdp.irq; return;
    case 0xA0: if (m->deco_oye) m->deco_oye(m->deco_ctx, 0, v, m->ciclos); ay_dir(&m->psg, v); return;   /* SOMA_784 */
    case 0xA1: if (m->deco_oye) m->deco_oye(m->deco_ctx, 1, v, m->ciclos); ay_escribe(&m->psg, v); return;
    case 0xA8: m->ppi_a = v; return;
    case 0xAA: m->ppi_c = v; return;
    case 0xAB: if (!(v & 0x80)) { int b = (v >> 1) & 7; if (v & 1) m->ppi_c |= (uint8_t)(1 << b); else m->ppi_c &= (uint8_t)~(1 << b); } return;
    default: return;
    }
}
static uint8_t z_lee(void *c, uint16_t a) { return msx_lee((struct msx *)c, a); }
static void z_esc(void *c, uint16_t a, uint8_t v) { msx_esc((struct msx *)c, a, v); }
static uint8_t z_ent(void *c, uint16_t p) { return msx_ent((struct msx *)c, (uint8_t)p); }
static void z_sal(void *c, uint16_t p, uint8_t v) { msx_sal((struct msx *)c, (uint8_t)p, v); }
static void engancha(struct msx *m) { m->z.ctx = m; m->z.lee = z_lee; m->z.esc = z_esc; m->z.ent = z_ent; m->z.sal = z_sal; }

/* ---------------------------------------------------------------- el teclado: las teclas del PC en la matriz del MSX */
/* fila * 8 + bit; 0xFF = no esta. Algunas teclas del MSX van a otras del PC porque Esc, Tab, F5-F8 son de la ventana */
static uint8_t TECLA[256];
static void prepara_teclas(void)
{
    static int hecho;
    if (hecho) return;
    for (int i = 0; i < 256; i++) TECLA[i] = 0xFF;
    static const uint8_t PARES[][2] = {
        { 0x0B, 0 }, { 0x02, 1 }, { 0x03, 2 }, { 0x04, 3 }, { 0x05, 4 }, { 0x06, 5 }, { 0x07, 6 }, { 0x08, 7 },
        { 0x09, 8 }, { 0x0A, 9 }, { 0x0C, 10 }, { 0x0D, 11 }, { 0x2B, 12 }, { 0x1A, 13 }, { 0x1B, 14 }, { 0x27, 15 },
        { 0x28, 16 }, { 0x29, 17 }, { 0x33, 18 }, { 0x34, 19 }, { 0x35, 20 }, { 0x1E, 22 }, { 0x30, 23 },
        { 0x2E, 24 }, { 0x20, 25 }, { 0x12, 26 }, { 0x21, 27 }, { 0x22, 28 }, { 0x23, 29 }, { 0x17, 30 }, { 0x24, 31 },
        { 0x25, 32 }, { 0x26, 33 }, { 0x32, 34 }, { 0x31, 35 }, { 0x18, 36 }, { 0x19, 37 }, { 0x10, 38 }, { 0x13, 39 },
        { 0x1F, 40 }, { 0x14, 41 }, { 0x16, 42 }, { 0x2F, 43 }, { 0x11, 44 }, { 0x2D, 45 }, { 0x15, 46 }, { 0x2C, 47 },
        { 0x2A, 48 }, { 0x36, 48 }, { 0x1D, 49 }, { 0x9D, 49 }, { 0x38, 50 }, { 0x3A, 51 }, { 0xB8, 52 }, { 0x3B, 53 }, { 0x3C, 54 }, { 0x3D, 55 },
        { 0x3E, 56 }, { 0x43, 57 }, { 0x57, 58 }, { 0x58, 59 }, { 0x44, 60 }, { 0x0E, 61 }, { 0x1C, 63 }, { 0x9C, 63 },
        { 0x39, 64 }, { 0xD2, 66 }, { 0xD3, 67 }, { 0xCB, 68 }, { 0xC8, 69 }, { 0xD0, 70 }, { 0xCD, 71 } };
    for (unsigned i = 0; i < sizeof PARES / sizeof PARES[0]; i++) TECLA[PARES[i][0]] = PARES[i][1];
    TECLA[0xC7] = 65;                                                    /* Inicio: HOME */
    TECLA[0xC9] = 62;                                                    /* Re Pag: SELECT */
    hecho = 1;
}
void msx_teclas_pc(struct msx *m, const uint8_t *pul)
{
    prepara_teclas();
    for (int f = 0; f < 11; f++) m->teclado[f] = 0;
    for (int k = 0; k < 256; k++)
        if ((pul[k >> 3] >> (k & 7)) & 1) { uint8_t t = TECLA[k]; if (t != 0xFF && (t >> 3) < 11) m->teclado[t >> 3] |= (uint8_t)(1 << (t & 7)); }
}

/* ---------------------------------------------------------------- la consola */
void msx_reinicia(struct msx *m)
{
    tms_reinicia(&m->vdp);
    ay_reinicia(&m->psg, m->pal ? 1773447u : 1789772u);
    for (uint32_t i = 0; i < sizeof m->ram; i++) m->ram[i] = 0;
    for (uint32_t i = 0; i < sizeof m->scc; i++) ((uint8_t *)&m->scc)[i] = 0;
    m->ppi_a = 0; m->ppi_c = 0;
    for (int i = 0; i < 4; i++) m->banco[i] = (uint8_t)(m->mapeador == MSX_KONAMI || m->mapeador == MSX_KONAMI_SCC ? i : 0);
    z80_reinicia(&m->z); engancha(m);
    m->z.bus_irq = 0xFF;                                                 /* en el MSX el bus queda a FF al atender: RST 38 aun en IM 0 */
    m->ciclo_linea = 0; m->cuadros = 0;
    for (int i = 0; i < TMS_ANCHO * TMS_ALTO; i++) m->pantalla[i] = 0;
}
int msx_carga(struct msx *m, uint8_t *rom, uint32_t tam, const uint8_t *bios, uint32_t bios_tam, const uint8_t *logo, uint32_t logo_tam, int region, const char *ruta)
{
    if (tam < 0x2000 || tam > MSX_ROM_MAX) return -1;
    if (!bios || bios_tam < MSX_BIOS) return -2;
    int fs = m->psg.frec_salida;
    uint8_t *z = (uint8_t *)m; for (uint32_t i = 0; i < sizeof *m; i++) z[i] = 0;
    m->rom = rom; m->rom_tam = tam; m->bios = bios; m->bios_logo = logo && logo_tam >= 0x4000 ? logo : 0;
    m->mapeador = msx_adivina(rom, tam);
    if (m->mapeador == MSX_PLANO) {
        /* donde va: hasta 16 KB en 4000 (o en 8000 si su arranque esta alli, como los de BASIC); 32 KB en 4000; 48 KB y 64 KB desde
         * 0000 si su cabecera esta en el segundo trozo */
        int ab0 = rom[0] == 'A' && rom[1] == 'B', ab1 = tam > 0x4000 && rom[0x4000] == 'A' && rom[0x4001] == 'B';
        uint16_t ini = (uint16_t)(rom[2] | rom[3] << 8);
        if (tam <= 0x4000) m->base = ab0 && ini >= 0x8000 && ini < 0xC000 ? 0x8000 : 0x4000;
        else if (tam <= 0x8000) m->base = !ab0 && ab1 ? 0x0000 : 0x4000;
        else m->base = ab0 && tam <= 0xC000 ? 0x4000 : 0x0000;
    } else {
        uint32_t b = 1; while (b * 0x2000u < tam) b <<= 1;
        m->bancos8 = b;
    }
    m->pal = region == 2;
    m->lineas = m->pal ? 313 : 262;
    m->psg.frec_salida = fs;
    const char *n = ruta ? ruta : ""; for (const char *q = n; *q; q++) if (*q == '/') n = q + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { m->titulo[k] = n[k]; k++; }
    m->titulo[k] = 0;
    msx_reinicia(m);
    return 0;
}
void msx_cuadro(struct msx *m)
{
    for (int y = 0; y < m->lineas; y++) {
        if (y == TMS_ALTO) tms_fin_cuadro(&m->vdp);
        m->z.irq = m->vdp.irq;
        while (m->ciclo_linea < CICLOS_LINEA) {
            if (m->deco_traza) m->deco_traza(m->deco_ctx, m->z.pc);     /* SOMA_784 */
            int c = z80_paso(&m->z);
            if (c <= 0) c = 4;
            c++;                                                         /* el ciclo de espera del M1 del MSX */
            m->ciclo_linea += c; m->ciclos += c;
            if (m->mapeador == MSX_KONAMI_SCC) m->psg.extra = scc_avanza(&m->scc, c) / 3;
            m->medio += c; ay_avanza(&m->psg, m->medio >> 1); m->medio &= 1;
        }
        m->ciclo_linea -= CICLOS_LINEA;
        if (y < TMS_ALTO) tms_linea(&m->vdp, y, m->destino ? m->destino + y * TMS_ANCHO : 0);
    }
    m->cuadros++;
}
uint32_t msx_rom_dir(const struct msx *m, uint16_t a)
{
    if (((m->ppi_a >> ((a >> 14) * 2)) & 3) != 1) return 0xFFFFFFFFu;  /* esa pagina no es la del cartucho */
    uint32_t p;
    if (m->mapeador == MSX_PLANO) { p = (uint32_t)a - m->base; return a >= m->base && p < m->rom_tam ? p : 0xFFFFFFFFu; }
    if (a < 0x4000 || a >= 0xC000) return 0xFFFFFFFFu;
    if (scc_visible(m) && a >= 0x9800 && a < 0xA000) return 0xFFFFFFFFu;
    if (m->mapeador == MSX_ASCII16) { uint32_t b = m->banco[a < 0x8000 ? 0 : 2]; p = (b * 0x4000u + (a & 0x3FFF)) % (m->bancos8 * 0x2000u); }
    else { uint32_t b = m->banco[(a - 0x4000) >> 13] & (m->bancos8 - 1); p = b * 0x2000u + (a & 0x1FFF); }
    return p < m->rom_tam ? p : 0xFFFFFFFFu;
}
void msx_pon_salida(struct msx *m, int frec) { ay_salida(&m->psg, frec); }
int msx_saca(struct msx *m, int16_t *o, int max) { return ay_saca(&m->psg, o, max); }

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct msx, rom))
uint32_t msx_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t msx_estado_guarda(const struct msx *m, uint8_t *b, uint32_t cap)
{
    uint32_t t = msx_estado_tam();
    if (cap < t) return 0;
    uint32_t mg = EST_MAGIA; cp(b, &mg, 4); cp(b + 4, &t, 4);
    cp(b + 8, m, EST_HASTA);
    return t;
}
int msx_estado_carga(struct msx *m, const uint8_t *b, uint32_t n)
{
    uint32_t mg, t;
    if (n < 8) return -1;
    cp(&mg, b, 4); cp(&t, b + 4, 4);
    if (mg != EST_MAGIA || t != msx_estado_tam() || n < t) return -1;
    static struct msx tmp;
    cp(&tmp, b + 8, EST_HASTA);
    if (tmp.mapeador != m->mapeador) return -1;
    int fs = m->psg.frec_salida; uint8_t joy[2] = { m->joy[0], m->joy[1] }, tec[11];
    for (int i = 0; i < 11; i++) tec[i] = m->teclado[i];
    cp(m, &tmp, EST_HASTA);
    engancha(m);
    m->joy[0] = joy[0]; m->joy[1] = joy[1]; for (int i = 0; i < 11; i++) m->teclado[i] = tec[i];
    ay_sanea(&m->psg); ay_salida(&m->psg, fs);
    m->vdp.dir &= 0x3FFF; m->vdp.latch &= 1; m->vdp.irq = m->vdp.irq != 0;
    for (int c = 0; c < 5; c++) { m->scc.pos[c] &= 31; m->scc.per[c] &= 0xFFF; m->scc.vol[c] &= 15; }
    m->scc.activo &= 31;
    if (m->ciclo_linea < 0 || m->ciclo_linea > CICLOS_LINEA + 32) m->ciclo_linea = 0;
    m->medio &= 1;
    if (m->lineas != 262 && m->lineas != 313) m->lineas = 262;
    return 0;
}
