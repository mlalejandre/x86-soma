/* SOMA_378_MASTER_SYSTEM: ver emu_sis.h. Aqui estan las consolas que sabe jugar la aplicacion Consolas. */
#include "emu_sis.h"
#include "md_core.h"
#include "sms.h"
#include "nes.h"
#include "snes.h"
#include "a26.h"          /* SOMA_690_ATARI2600 */
#include "ng.h"           /* SOMA_692_NEOGEO */
#include "ng_zip.h"       /* SOMA_694_NEOGEO_ZIP */
#include "sg.h"           /* SOMA_703_SG1000 */
#include "coleco.h"       /* SOMA_704_COLECOVISION */
#include "msx.h"          /* SOMA_705_MSX */
#include "pce.h"          /* SOMA_706_PCENGINE */
#include "gb.h"           /* SOMA_707_GAMEBOY */
#include "a78.h"          /* SOMA_708_ATARI7800 */
#include "ws.h"           /* SOMA_709_WONDERSWAN */
#include "gba.h"          /* SOMA_710_GBA */
#include "s32x.h"         /* SOMA_711_32X */
#include "lynx.h"         /* SOMA_712_LYNX */
#include "ngp.h"          /* SOMA_713_NGP */
#include "ngcd.h"         /* SOMA_715_NEOGEO_CD */
#include "mcd.h"          /* SOMA_716_MEGACD */
#include "cpc.h"                                                    /* SOMA_736_AMSTRAD_CPC */
#include "c64.h"                                                    /* SOMA_744_COMMODORE64 */
#include "mdpy.h"         /* SOMA_723_CREADOR_MD: los juegos en Python */

/* SOMA_577_EMULADORES_FUERA: con EMU_FICHA (el nucleo x86_64) solo quedan la ficha de cada consola y el reconocimiento de la ROM;
 * lo que emula (cargar, cuadros, sonido, estados, SRAM) va en el proceso de ring 3 (src/user/emusvc.c) y aqui queda a 0. */
#ifdef EMU_FICHA
#define F(f) 0
#else
#define F(f) f
#endif
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int acaba(const char *s, const char *suf) { uint32_t a = sl(s), b = sl(suf); if (a < b) return 0; for (uint32_t i = 0; i < b; i++) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }

/* ================================================================ Mega Drive (md_core.c) */
extern int md_cabecera_ok(const uint8_t *cab, uint32_t n, uint32_t tam);
/* SOMA_723_CREADOR_MD: un juego en Python para la Mega Drive (un .py que importa megadrive): se compila al cargarlo (mdpy.c) */
static int md_es_py(const char *r, const uint8_t *c, uint32_t n)
{
    if (!acaba(r, ".py") || !c) return 0;
    static const char M[] = "megadrive";
    for (uint32_t i = 0; i + 9 <= n; i++) { uint32_t j = 0; while (j < 9 && c[i + j] == (uint8_t)M[j]) j++; if (j == 9) return 1; }
    return 0;
}
static int md_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (md_es_py(r, c, n)) return tam <= MDPY_FUENTE_MAX ? 3 : 0;   /* SOMA_723 */
    int ext = acaba(r, ".md") || acaba(r, ".bin") || acaba(r, ".gen") || acaba(r, ".smd") || acaba(r, ".68k") || acaba(r, ".sgd");
    if (!ext) return 0;
    if (c && n >= 0x105 && md_cabecera_ok(c, n, tam)) return 2;
    if (acaba(r, ".md") || acaba(r, ".bin")) return 0;      /* .md tambien es Markdown y .bin es cualquier cosa: manda la cabecera */
    return 1;
}
#ifndef EMU_FICHA
static int md_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta)
{
    if (ruta && md_es_py(ruta, rom, tam < 0x200 ? tam : 0x200)) {   /* SOMA_723_CREADOR_MD: se compila aqui (en x86_64, en ring 3) */
        static uint8_t juego[MDPY_ROM_MAX]; struct mdpy_error er; uint32_t t = 0;
        if (mdpy_compila((const char *)rom, tam, ruta, juego, sizeof juego, &t, &er)) return -3;
        return md_carga((struct md *)e, juego, t, region);
    }
    return md_carga((struct md *)e, rom, tam, region);
}
static const char *md_no_juega(const uint8_t *rom, uint32_t tam)
{
    (void)rom; (void)tam;
    static char m[240];
    const char *e = mdpy_ultimo_error();
    if (!e || !e[0]) return 0;
    m[0] = 0; { uint32_t k = 0; const char *a = "Tu juego en Python tiene un fallo, en la "; while (*a && k + 1 < sizeof m) m[k++] = *a++; while (*e && k + 1 < sizeof m) m[k++] = *e++; m[k] = 0; }
    return m;
}
static void md_e_reinicia(void *e) { md_reinicia((struct md *)e); }
static void md_e_cuadro(void *e, int dibuja)
{
    struct md *m = (struct md *)e;
    m->vdp.pantalla = dibuja ? m->pantalla : 0;
    md_cuadro(m);
    m->vdp.pantalla = m->pantalla;
}
static const uint32_t *md_e_imagen(void *e, int *w, int *h, int *st) { struct md *m = (struct md *)e; *w = md_ancho(m); *h = md_alto(m); *st = VDP_ANCHO; return m->pantalla; }
static int md_e_ancho_tv(void *e, int w) { (void)e; (void)w; return 320; }
static void md_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    struct md *m = (struct md *)e;
    m->pad[0].botones = (uint16_t)(b0 & 0xFFF); m->pad[1].botones = (uint16_t)(b1 & 0xFFF);
    m->pad[0].seis = m->pad[1].seis = seis;
}
static void md_e_salida(void *e, int frec) { son_pon_salida(&((struct md *)e)->son, frec); }
static int md_e_saca(void *e, int16_t *o, int max) { return son_saca(&((struct md *)e)->son, o, max); }
static int md_e_pal(void *e) { return ((struct md *)e)->pal; }
static const char *md_e_titulo(void *e) { return ((struct md *)e)->titulo; }
static const char *md_e_region(void *e) { struct md *m = (struct md *)e; return m->pal ? "Europa, 50 Hz" : m->extranjera ? "Am\303\251rica, 60 Hz" : "Jap\303\263n, 60 Hz"; }
static uint32_t md_e_est_tam(void) { return md_estado_tam(); }
static uint32_t md_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return md_estado_guarda((const struct md *)e, b, cap); }
static int md_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct md *m = (struct md *)e; int frec = m->son.frec_salida;
    int r = md_estado_carga(m, b, n);
    if (!r) son_pon_salida(&m->son, frec);
    return r;
}
static uint8_t *md_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct md *m = (struct md *)e;
    if (!m->hay_sram) { *tam = 0; *sucia = 0; return 0; }
    uint32_t t = (m->sram_fin - (m->sram_ini & ~1u)) + 2; if (t > 65536) t = 65536;
    *tam = t; *sucia = m->sram_sucia;
    return m->sram;
}
static void md_e_sram_limpia(void *e) { ((struct md *)e)->sram_sucia = 0; }
#endif
static const char *const MD_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "Start", "Intro" }, { "A  B  C", "A  S  D" }, { "X  Y  Z (mando de 6)", "Q  W  E" }, { "Modo (mando de 6)", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_MD = {
    "Mega Drive", "/md", sizeof(struct md), MD_ROM_MAX, 1, 1,
    md_reconoce, F(md_e_carga), F(md_e_reinicia), F(md_e_cuadro), F(md_e_imagen), F(md_e_ancho_tv), 4, 3, F(md_e_mandos), F(md_e_salida), F(md_e_saca), F(md_e_pal),
    F(md_e_titulo), F(md_e_region), F(md_e_est_tam), F(md_e_est_guarda), F(md_e_est_carga), F(md_e_sram), F(md_e_sram_limpia), MD_CTRL, F(md_no_juega), 0, 0, 0, 0, 0, 0, 0
};

/* ================================================================ Master System y Game Gear (sms.c) */
static int sms_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (!acaba(r, ".sms")) return 0;
    return tam >= 0x2000 && tam <= SMS_ROM_MAX + 512 ? 2 : 0;
}
static int gg_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (!acaba(r, ".gg")) return 0;
    return tam >= 0x2000 && tam <= SMS_ROM_MAX + 512 ? 2 : 0;
}
#ifndef EMU_FICHA
static int sms_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return sms_carga((struct sms *)e, rom, tam, 0, region); }
static int gg_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return sms_carga((struct sms *)e, rom, tam, 1, region); }
static void sms_e_reinicia(void *e) { sms_reinicia((struct sms *)e); }
static void sms_e_cuadro(void *e, int dibuja) { struct sms *s = (struct sms *)e; s->destino = dibuja ? s->pantalla : 0; sms_cuadro(s); }
static const uint32_t *sms_e_imagen(void *e, int *w, int *h, int *st) { struct sms *s = (struct sms *)e; *w = sms_ancho(s); *h = sms_alto(s); return sms_imagen(s, st); }
static int sms_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void sms_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct sms *s = (struct sms *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);            /* la cruceta tiene los mismos bits */
        if (b & (EB_A | EB_B)) v |= SMS_B1;                                   /* 1: A o S */
        if (b & (EB_C | EB_X)) v |= SMS_B2;                                   /* 2: D (o Q) */
        if (b & EB_START) v |= SMS_PAUSA;                                     /* Pausa (Master System) o Start (Game Gear) */
        if (b & EB_MODO) v |= SMS_RESET;
        s->botones[j] = v;
    }
}
static void sms_e_salida(void *e, int frec) { sms_pon_salida((struct sms *)e, frec); }
static int sms_e_saca(void *e, int16_t *o, int max) { return sms_saca((struct sms *)e, o, max); }
static int sms_e_pal(void *e) { return ((struct sms *)e)->pal; }
static const char *sms_e_titulo(void *e) { return ((struct sms *)e)->titulo; }
static const char *sms_e_region(void *e) { struct sms *s = (struct sms *)e; return s->pal ? "Europa, 50 Hz" : s->japon ? "Jap\303\263n, 60 Hz" : "Am\303\251rica, 60 Hz"; }
static uint32_t sms_e_est_tam(void) { return sms_estado_tam(); }
static uint32_t sms_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return sms_estado_guarda((const struct sms *)e, b, cap); }
static int sms_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return sms_estado_carga((struct sms *)e, b, n); }
static uint8_t *sms_e_sram(void *e, uint32_t *tam, int *sucia) { struct sms *s = (struct sms *)e; *tam = sizeof s->sram; *sucia = s->sram_sucia; return s->sram; }
static void sms_e_sram_limpia(void *e) { ((struct sms *)e)->sram_sucia = 0; }
#endif
static const char *const SMS_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "Bot\303\263n 1", "S  (o A)" }, { "Bot\303\263n 2", "D" }, { "Pausa de la consola", "Intro" }, { "Reset de la consola", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const GG_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "Bot\303\263n 1", "S  (o A)" }, { "Bot\303\263n 2", "D" }, { "Start", "Intro" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_SMS = {
    "Master System", "/sms", sizeof(struct sms), SMS_ROM_MAX + 512, 0, 1,
    sms_reconoce, F(sms_e_carga), F(sms_e_reinicia), F(sms_e_cuadro), F(sms_e_imagen), F(sms_e_ancho_tv), 4, 3, F(sms_e_mandos), F(sms_e_salida), F(sms_e_saca), F(sms_e_pal),
    F(sms_e_titulo), F(sms_e_region), F(sms_e_est_tam), F(sms_e_est_guarda), F(sms_e_est_carga), F(sms_e_sram), F(sms_e_sram_limpia), SMS_CTRL, 0, 0, 0, 0, 0, 0, 0, 0
};
const struct emu_sis EMU_GG = {
    "Game Gear", "/gg", sizeof(struct sms), SMS_ROM_MAX + 512, 0, 1,
    gg_reconoce, F(gg_e_carga), F(sms_e_reinicia), F(sms_e_cuadro), F(sms_e_imagen), F(sms_e_ancho_tv), 0, 0, F(sms_e_mandos), F(sms_e_salida), F(sms_e_saca), F(sms_e_pal),
    F(sms_e_titulo), F(sms_e_region), F(sms_e_est_tam), F(sms_e_est_guarda), F(sms_e_est_carga), F(sms_e_sram), F(sms_e_sram_limpia), GG_CTRL, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ================================================================ NES / Famicom (nes.c, SOMA_379_NES) */
static int nes_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (c && n >= 16 && c[0] == 'N' && c[1] == 'E' && c[2] == 'S' && c[3] == 0x1A) return 2;   /* cabecera iNES: es suya, se llame como se llame */
    (void)tam;
    return acaba(r, ".nes") ? 1 : 0;
}
#ifndef EMU_FICHA
static int nes_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return nes_carga((struct nes *)e, rom, tam, region); }
static void nes_e_reinicia(void *e) { nes_reinicia((struct nes *)e); }
static void nes_e_cuadro(void *e, int dibuja) { struct nes *s = (struct nes *)e; s->destino = dibuja ? s->pantalla : 0; nes_cuadro(s); }
/* las 8 lineas de arriba y de abajo no se veian en los televisores (y muchos juegos dejan basura en ellas) */
static const uint32_t *nes_e_imagen(void *e, int *w, int *h, int *st) { struct nes *s = (struct nes *)e; *w = NES_ANCHO; *h = NES_ALTO - 16; *st = NES_ANCHO; return s->pantalla + 8 * NES_ANCHO; }
static void nes_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct nes *s = (struct nes *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = 0;
        if (b & EB_ARRIBA) v |= NES_ARRIBA;
        if (b & EB_ABAJO) v |= NES_ABAJO;
        if (b & EB_IZQ) v |= NES_IZQ;
        if (b & EB_DCHA) v |= NES_DCHA;
        if (b & (EB_A | EB_B)) v |= NES_B;                                    /* B: S (o A), a la izquierda como en el mando */
        if (b & (EB_C | EB_X)) v |= NES_A;                                    /* A: D */
        if (b & EB_START) v |= NES_START;
        if (b & (EB_MODO | EB_SELECT)) v |= NES_SELECT;
        if ((v & (NES_ARRIBA | NES_ABAJO)) == (NES_ARRIBA | NES_ABAJO)) v &= (uint8_t)~NES_ABAJO;   /* el mando de verdad no puede: algunos juegos se cuelgan */
        if ((v & (NES_IZQ | NES_DCHA)) == (NES_IZQ | NES_DCHA)) v &= (uint8_t)~NES_DCHA;
        s->botones[j] = v;
    }
}
static void nes_e_salida(void *e, int frec) { nes_pon_salida((struct nes *)e, frec); }
static int nes_e_saca(void *e, int16_t *o, int max) { return nes_saca((struct nes *)e, o, max); }
static int nes_e_pal(void *e) { return ((struct nes *)e)->pal; }
static const char *nes_e_titulo(void *e) { return ((struct nes *)e)->titulo; }
static const char *nes_e_region(void *e) { return ((struct nes *)e)->pal ? "PAL, 50 Hz" : "NTSC, 60 Hz"; }
static uint32_t nes_e_est_tam(void) { return nes_estado_tam(); }
static uint32_t nes_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return nes_estado_guarda((const struct nes *)e, b, cap); }
static int nes_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return nes_estado_carga((struct nes *)e, b, n); }
static uint8_t *nes_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct nes *s = (struct nes *)e;
    if (!s->bateria) { *tam = 0; *sucia = 0; return 0; }                    /* sin pila: la RAM del cartucho no se guarda */
    *tam = sizeof s->prg_ram; *sucia = s->prg_ram_sucia; return s->prg_ram;
}
static void nes_e_sram_limpia(void *e) { ((struct nes *)e)->prg_ram_sucia = 0; }
#endif
static const char *const NES_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "B", "S  (o A)" }, { "A", "D" }, { "Start", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_NES = {
    "NES", "/nes", sizeof(struct nes), NES_ROM_MAX + 16 + 512, 0, 1,
    nes_reconoce, F(nes_e_carga), F(nes_e_reinicia), F(nes_e_cuadro), F(nes_e_imagen), F(sms_e_ancho_tv), 4, 3, F(nes_e_mandos), F(nes_e_salida), F(nes_e_saca), F(nes_e_pal),
    F(nes_e_titulo), F(nes_e_region), F(nes_e_est_tam), F(nes_e_est_guarda), F(nes_e_est_carga), F(nes_e_sram), F(nes_e_sram_limpia), NES_CTRL, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ================================================================ Super Nintendo (snes*.c, SOMA_380_SNES) */
static int snes_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (!(acaba(r, ".sfc") || acaba(r, ".smc") || acaba(r, ".swc") || acaba(r, ".fig"))) return 0;
    return tam >= 0x8000 && tam <= SNES_ROM_MAX + 512 ? 2 : 0;
}
#ifndef EMU_FICHA
static int snes_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return snes_carga((struct snes *)e, rom, tam, region); }
static void snes_e_reinicia(void *e) { snes_reinicia((struct snes *)e); }
static void snes_e_cuadro(void *e, int dibuja) { struct snes *s = (struct snes *)e; s->destino = dibuja ? s->pantalla : 0; snes_cuadro(s); }
static const uint32_t *snes_e_imagen(void *e, int *w, int *h, int *st) { struct snes *s = (struct snes *)e; *w = snes_ancho(s); *h = snes_alto(s); *st = SNES_ANCHO; return s->pantalla; }
static void snes_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct snes *s = (struct snes *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint16_t v = 0;
        if (b & EB_ARRIBA) v |= SN_ARRIBA;
        if (b & EB_ABAJO) v |= SN_ABAJO;
        if (b & EB_IZQ) v |= SN_IZQ;
        if (b & EB_DCHA) v |= SN_DCHA;
        if (b & EB_B) v |= SN_B;                 /* S */
        if (b & EB_C) v |= SN_A;                 /* D */
        if (b & EB_A) v |= SN_Y;                 /* A */
        if (b & EB_Y) v |= SN_X;                 /* W */
        if (b & EB_X) v |= SN_L;                 /* Q */
        if (b & EB_Z) v |= SN_R;                 /* E */
        if (b & EB_START) v |= SN_START;
        if (b & (EB_MODO | EB_SELECT)) v |= SN_SELECT;
        if ((v & (SN_ARRIBA | SN_ABAJO)) == (SN_ARRIBA | SN_ABAJO)) v &= (uint16_t)~SN_ABAJO;
        if ((v & (SN_IZQ | SN_DCHA)) == (SN_IZQ | SN_DCHA)) v &= (uint16_t)~SN_DCHA;
        s->botones[j] = v;
    }
}
static void snes_e_salida(void *e, int frec) { snes_pon_salida((struct snes *)e, frec); }
static int snes_e_saca(void *e, int16_t *o, int max) { return snes_saca((struct snes *)e, o, max); }
static int snes_e_pal(void *e) { return ((struct snes *)e)->region_pal; }
static const char *snes_e_titulo(void *e) { return ((struct snes *)e)->titulo; }
static const char *snes_e_region(void *e) { return ((struct snes *)e)->region_pal ? "PAL, 50 Hz" : "NTSC, 60 Hz"; }
static uint32_t snes_e_est_tam(void) { return snes_estado_tam(); }
static uint32_t snes_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return snes_estado_guarda((const struct snes *)e, b, cap); }
static int snes_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return snes_estado_carga((struct snes *)e, b, n); }
static uint8_t *snes_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct snes *s = (struct snes *)e;
    if (!s->sram_tam) { *tam = 0; *sucia = 0; return 0; }
    *tam = s->sram_tam; *sucia = s->sram_sucia; return s->sram;
}
static void snes_e_sram_limpia(void *e) { ((struct snes *)e)->sram_sucia = 0; }
static const char *snes_no_juega(const uint8_t *rom, uint32_t tam)
{
    static char m[96]; const char *chip = 0;
    if (!snes_cabecera(rom, tam, 0, 0, &chip)) return "No parece una ROM de Super Nintendo (no tiene su cabecera).";
    if (!chip) return 0;
    uint32_t k = 0; const char *a = "Lleva un chip "; while (*a && k < sizeof m - 1) m[k++] = *a++;
    while (*chip && k < sizeof m - 1) m[k++] = *chip++;
    a = " que SOMA todav\303\255a no emula."; while (*a && k < sizeof m - 1) m[k++] = *a++;
    m[k] = 0; return m;
}
#endif
static const char *const SNES_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "B  A", "S  D" }, { "Y  X", "A  W" }, { "L  R", "Q  E" }, { "Start", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_SNES = {
    "Super Nintendo", "/snes", sizeof(struct snes), SNES_ROM_MAX, 0, 1,
    snes_reconoce, F(snes_e_carga), F(snes_e_reinicia), F(snes_e_cuadro), F(snes_e_imagen), F(sms_e_ancho_tv), 4, 3, F(snes_e_mandos), F(snes_e_salida), F(snes_e_saca), F(snes_e_pal),
    F(snes_e_titulo), F(snes_e_region), F(snes_e_est_tam), F(snes_e_est_guarda), F(snes_e_est_carga), F(snes_e_sram), F(snes_e_sram_limpia), SNES_CTRL, F(snes_no_juega), 0, 0, 0, 0, 0, 0, 0
};

/* ================================================================ Atari 2600 (a26.c, SOMA_690_ATARI2600) */
static int a26_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (acaba(r, ".a26")) return tam >= 1024 && tam <= A26_ROM_MAX ? 2 : 0;
    /* .bin sin la cabecera de la Mega Drive (esa la reconoce ella con 2): los tamanos de los cartuchos del 2600 */
    if (acaba(r, ".bin") && (tam == 1024 || tam == 2048 || tam == 4096 || tam == 8192 || tam == 12288 || tam == 16384 || tam == 32768)) return 1;
    return 0;
}
#ifndef EMU_FICHA
static int a26_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return a26_carga((struct a26 *)e, rom, tam, region, ruta); }   /* 3 = SECAM */
static void a26_e_reinicia(void *e) { a26_reinicia((struct a26 *)e); }
static void a26_e_cuadro(void *e, int dibuja) { struct a26 *a = (struct a26 *)e; (void)dibuja; a->destino = a->pantalla; a26_cuadro(a); }   /* SOMA_735_ATARI_FOSFORO: siempre (es barato): el fosforo necesita los dos cuadros */
static const uint32_t *a26_e_imagen(void *e, int *w, int *h, int *st) { *st = A26_ANCHO; return a26_imagen((struct a26 *)e, w, h); }
static int a26_e_ancho_tv(void *e, int w) { (void)e; return w * 2; }   /* los pixeles del 2600 son el doble de anchos que altos */
static void a26_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct a26 *a = (struct a26 *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);            /* la cruceta tiene los mismos bits */
        if (b & (EB_A | EB_B | EB_C)) v |= A26_FUEGO;
        if ((v & (A26_ARRIBA | A26_ABAJO)) == (A26_ARRIBA | A26_ABAJO)) v &= (uint8_t)~A26_ABAJO;
        if ((v & (A26_IZQ | A26_DCHA)) == (A26_IZQ | A26_DCHA)) v &= (uint8_t)~A26_DCHA;
        a->joy[j] = v;
    }
    a->consola = (uint8_t)(((b0 & EB_START) ? A26_RESET : 0) | ((b0 & (EB_MODO | EB_SELECT)) ? A26_SELECT : 0));
    uint16_t tog = (uint16_t)(((b0 & EB_X) ? 1 : 0) | ((b0 & EB_Y) ? 2 : 0) | ((b0 & EB_Z) ? 4 : 0)), sube = (uint16_t)(tog & ~a->tog_ant);
    if (sube & 1) a->dificultad[0] ^= 1;                                   /* Q: dificultad del jugador 1 */
    if (sube & 2) a->dificultad[1] ^= 1;                                   /* W: la del jugador 2 */
    if (sube & 4) a->color_bn ^= 1;                                        /* E: color / blanco y negro */
    a->tog_ant = tog;
}
static void a26_e_salida(void *e, int frec) { a26_pon_salida((struct a26 *)e, frec); }
static int a26_e_saca(void *e, int16_t *o, int max) { return a26_saca((struct a26 *)e, o, max); }
static int a26_e_pal(void *e) { return ((struct a26 *)e)->norma != A26_NTSC; }
static const char *a26_e_titulo(void *e) { return ((struct a26 *)e)->titulo; }
static const char *a26_e_region(void *e)
{
    struct a26 *a = (struct a26 *)e;
    static char t[48]; const char *n = a->norma == A26_PAL ? "PAL, 50 Hz" : a->norma == A26_SECAM ? "SECAM, 50 Hz" : "NTSC, 60 Hz";
    uint32_t k = 0; while (*n && k < 20) t[k++] = *n++;
    const char *c = "  \302\267  cartucho "; while (*c && k < 30) t[k++] = *c++;
    c = a26_tipo_nombre(a->tipo); while (*c && k < sizeof t - 1) t[k++] = *c++;
    t[k] = 0; return t;
}
static uint32_t a26_e_est_tam(void) { return a26_estado_tam(); }
static uint32_t a26_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return a26_estado_guarda((const struct a26 *)e, b, cap); }
static int a26_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return a26_estado_carga((struct a26 *)e, b, n); }
static uint8_t *a26_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }   /* sin pila */
static void a26_e_sram_limpia(void *e) { (void)e; }
/* SOMA_691_ATARI_MANDOS: los paddles van con el raton (0 izquierda .. 255 derecha); girar a la derecha baja la resistencia */
static void a26_e_extra(void *e, uint32_t x)
{
    struct a26 *a = (struct a26 *)e;
    a->hay_paddles = (x & EX_PADDLES) != 0;
    a->paddle[0] = (uint8_t)(255u - (x & 255u));
}
static uint32_t a26_e_interruptores(void *e)
{
    const struct a26 *a = (const struct a26 *)e;
    return EI_HAY | (a->dificultad[0] ? EI_DIF1 : 0) | (a->dificultad[1] ? EI_DIF2 : 0) | (a->color_bn ? EI_BN : 0) | (a->hay_paddles ? EI_PADDLES : 0);
}
static const char *a26_no_juega(const uint8_t *rom, uint32_t tam)
{
    (void)rom;
    if (tam < 1024) return "Es demasiado peque\303\261a para un cartucho de Atari 2600.";
    return "No reconozco el tipo de cartucho (SOMA lee 2K, 4K, F8, F6, F4, FA, E0, E7 y 3F).";
}
#endif
static const char *const A26_CTRL[][2] = {
    { "Palanca", "Flechas" }, { "Bot\303\263n", "S  (o A, D)" }, { "Reset de la consola", "Intro" }, { "Select de la consola", "May\303\272s derecha" },
    { "Dificultad del jugador 1 (A / B)", "Q" }, { "Dificultad del jugador 2 (A / B)", "W" }, { "Color / blanco y negro", "E" },
    { "Paddles (los activa el bot\303\263n de la barra)", "Rat\303\263n y su clic" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_A26 = {
    "Atari 2600", "/a26", sizeof(struct a26), A26_ROM_MAX, 0, 1,
    a26_reconoce, F(a26_e_carga), F(a26_e_reinicia), F(a26_e_cuadro), F(a26_e_imagen), F(a26_e_ancho_tv), 4, 3, F(a26_e_mandos), F(a26_e_salida), F(a26_e_saca), F(a26_e_pal),
    F(a26_e_titulo), F(a26_e_region), F(a26_e_est_tam), F(a26_e_est_guarda), F(a26_e_est_carga), F(a26_e_sram), F(a26_e_sram_limpia), A26_CTRL, F(a26_no_juega),
    F(a26_e_extra), F(a26_e_interruptores), 0, 0, 0, 0, 0
};

/* ================================================================ Neo Geo (ng.c, SOMA_692_NEOGEO) */
static int ng_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (c && n >= 4 && c[0] == 'N' && c[1] == 'E' && c[2] == 'O' && c[3] == 1) return tam > 4096 && tam <= NG_ROM_MAX ? 2 : 0;
    if (acaba(r, ".zip") && c && ngz_parece_juego(c, n)) return tam <= NG_ROM_MAX ? 2 : 0;   /* SOMA_694: un juego de MAME */
    return 0;
}
/* la BIOS (la del AES o la del MVS: la pone el usuario), la capa fija de la placa, el Z80 de la placa y la tabla de contraccion.
 * Las que llevan * son de recreativa (MVS: monedas y memoria de partidas); el nucleo lo dice con EMU_VARIANTE en la region. */
static const char *const NG_PIEZAS[] = {
    "uni-bios_4_0.rom|uni-bios_3_3.rom|uni-bios_3_2.rom|uni-bios_3_1.rom|uni-bios_3_0.rom|neo-epo.bin|neo-po.bin|neogeo.bin|bios.rom"
    "|*sp-s3.sp1|*sp-s2.sp1|*sp-s.sp1|*sp-u2.sp1|*sp1-u2|*sp-e.sp1|*sp1-u4.bin|*asia-s3.rom|*vs-bios.rom|*sp-j2.sp1|*japan-j3.bin|*sp-45.sp1|neogeo.zip",
    "sfix.sfix|sfix.bin|sm1.sfix",
    "sm1.sm1|sm1.bin",
    "000-lo.lo|lo.bin",
    0 };

#ifndef EMU_FICHA
static int ng_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)e; (void)rom; (void)tam; (void)region; (void)ruta; return -2; }
/* SOMA_694_NEOGEO_ZIP: lo que se monta a partir de los .zip (vive lo que dure el juego; se suelta al cargar otro) */
static uint8_t *g_ng_juego, *g_ng_bios[NGP_N];
static int g_ng_soma;                                                  /* SOMA_1402: se juega con la BIOS de SOMA */
static void ng_suelta(void)
{
    if (!emu_libera) return;
    if (g_ng_juego) { emu_libera(g_ng_juego); g_ng_juego = 0; }
    for (int i = 0; i < NGP_N; i++) if (g_ng_bios[i]) { emu_libera(g_ng_bios[i]); g_ng_bios[i] = 0; }
}
/* las piezas de la BIOS que hay dentro de neogeo.zip; *mvs si la BIOS es de recreativa */
/* SOMA_724_BARRAS_NEOGEO: pref EMU_NG_AES / EMU_NG_MVS: la BIOS de ese tipo (en el MVS, si no hay, la Universe BIOS, que vale
 * para las dos); vuelta 0 las preferidas, vuelta 1 cualquiera */
static int ng_bios_vale(const char *nom, int var, int pref, int vuelta)
{
    if (vuelta || !pref) return 1;
    if (pref == EMU_NG_AES) return !var;
    return var || (nom[0] == 'u' && nom[1] == 'n' && nom[2] == 'i' && nom[3] == '-');
}
static int ng_bios_zip(const uint8_t *zip, uint32_t n, const uint8_t **pz, uint32_t *pt, int *mvs, int pref)
{
    static struct ngz_ent e[NGZ_MAX];
    int ne = ngz_lista(zip, n, e, NGZ_MAX);
    if (ne <= 0) return -1;
    for (int id = 0; id < NGP_N && NG_PIEZAS[id]; id++) {
        if (id && pz[id]) continue;                                    /* la suelta que habia, si la habia, manda */
      for (int vuelta = 0; vuelta < 2 && !pz[id]; vuelta++) {
        const char *p = NG_PIEZAS[id];
        while (*p) {
            int var = *p == '*'; if (var) p++;
            char nom[48]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof nom) nom[k++] = *p++;
            nom[k] = 0; if (*p == '|') p++;
            if (!id && !ng_bios_vale(nom, var, pref, vuelta)) continue;
            const struct ngz_ent *x = ngz_busca(e, ne, nom);
            if (!x || x->tam > (16u << 20)) continue;
            uint8_t *b = (uint8_t *)emu_reserva(x->tam);
            if (!b) return -1;
            if (ngz_saca(zip, n, x, b, x->tam)) { emu_libera(b); continue; }
            g_ng_bios[id] = b; pz[id] = b; pt[id] = x->tam;
            if (!id) *mvs = var || (pref == EMU_NG_MVS && !vuelta);      /* la Universe BIOS hace de MVS si se pide */
            break;
        }
      }
    }
    return 0;
}
static int ng_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz0, const uint32_t *ptam0, int region, const char *ruta)
{
    const uint8_t *pz[NGP_N]; uint32_t pt[NGP_N];
    for (int i = 0; i < NGP_N; i++) { pz[i] = pz0 ? pz0[i] : 0; pt[i] = ptam0 ? ptam0[i] : 0; }
    int mvs = region >= 0 && (region & EMU_VARIANTE);
    int pref = region >= 0 ? region & (EMU_NG_AES | EMU_NG_MVS) : 0;      /* SOMA_724: lo que eligio el usuario */
    ng_suelta();
    if (pz[NGP_BIOS] && ngz_es_zip(pz[NGP_BIOS], pt[NGP_BIOS])) {          /* neogeo.zip */
        const uint8_t *z = pz[NGP_BIOS]; uint32_t nz = pt[NGP_BIOS];
        pz[NGP_BIOS] = 0; pt[NGP_BIOS] = 0;
        if (!emu_reserva || ng_bios_zip(z, nz, pz, pt, &mvs, pref)) return -2;
    }
    g_ng_soma = 0;
    if (emu_reserva && ((region >= 0 && (region & EMU_NG_SOMA)) || !ng_pieza_valida(NGP_BIOS, pz[NGP_BIOS], pt[NGP_BIOS]))) {   /* SOMA_1402_NEOGEO_BIOS */
        uint8_t *b = (uint8_t *)emu_reserva(NG_BIOS_TAM), *fx = (uint8_t *)emu_reserva(NG_SFIX_TAM);
        if (!b || !fx) { if (b) emu_libera(b); if (fx) emu_libera(fx); return -2; }
        ng_bios_soma(b, fx);
        for (int i = 0; i < 2; i++) if (g_ng_bios[i]) emu_libera(g_ng_bios[i]);
        g_ng_bios[NGP_BIOS] = b; g_ng_bios[NGP_SFIX] = fx;
        pz[NGP_BIOS] = b; pt[NGP_BIOS] = NG_BIOS_TAM; pz[NGP_SFIX] = fx; pt[NGP_SFIX] = NG_SFIX_TAM;
        mvs = pref == EMU_NG_MVS; g_ng_soma = 1;
    }
    if (ngz_es_zip(rom, tam)) {                                         /* el juego, como lo guarda MAME */
        static struct ngz_ent x[NGZ_MAX];
        int nx = ngz_lista(rom, tam, x, NGZ_MAX);
        uint32_t t = nx > 0 ? ngz_tam_neo(x, nx) : 0, ta = nx > 0 ? ngz_tam_aux(x, nx) : 0;
        if (!t || t > NG_ROM_MAX || ngz_cifrado(x, nx) || !emu_reserva) return -1;   /* SOMA_1405: cifrado: antes se abria con los graficos hechos ruido */
        g_ng_juego = (uint8_t *)emu_reserva(t);
        uint8_t *aux = (uint8_t *)emu_reserva(ta ? ta : 1);
        char nombre[33]; { const char *b = ruta ? ruta : ""; for (const char *q = b; *q; q++) if (*q == '/') b = q + 1;
          uint32_t k = 0; while (b[k] && b[k] != '.' && k < 32) { nombre[k] = b[k]; k++; } nombre[k] = 0; }
        int mal = !g_ng_juego || !aux || ngz_arma_neo(rom, tam, x, nx, g_ng_juego, t, aux, ta, nombre);
        if (aux) emu_libera(aux);
        if (mal) { ng_suelta(); return -1; }
        rom = g_ng_juego; tam = t;
    }
    int r = ng_carga((struct ng *)e, rom, tam, pz, pt, mvs);
    if (!r && region >= 0 && (region & EMU_NG_CART2)) ng_cartucho((struct ng *)e, 1);   /* SOMA_1406 */
    if (!r) ng_rtc_pon((struct ng *)e, emu_hora_s);                    /* SOMA_724: el reloj de la placa, en hora */
    return r;
}
static void ng_e_reinicia(void *e) { ng_reinicia((struct ng *)e); }
static void ng_e_cuadro(void *e, int dibuja) { struct ng *n = (struct ng *)e; n->destino = dibuja ? n->pantalla : 0; ng_cuadro(n); }
static const uint32_t *ng_e_imagen(void *e, int *w, int *h, int *st) { *w = NG_ANCHO; *h = NG_ALTO; *st = NG_ANCHO; return ((struct ng *)e)->pantalla; }
static int ng_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void ng_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct ng *n = (struct ng *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint16_t v = (uint16_t)(b & 15);            /* la cruceta tiene los mismos bits */
        if (b & EB_A) v |= NG_A;                                                /* A: tecla A */
        if (b & EB_B) v |= NG_B;                                                /* B: S */
        if (b & EB_C) v |= NG_C;                                                /* C: D */
        if (b & (EB_X | EB_Y | EB_Z)) v |= NG_D;                                /* D: W (o Q, E) */
        if (b & EB_START) v |= NG_START;
        if (b & (EB_MODO | EB_SELECT)) v |= NG_SELECT;                          /* en el MVS, moneda */
        if ((v & (NG_ARRIBA | NG_ABAJO)) == (NG_ARRIBA | NG_ABAJO)) v &= (uint16_t)~NG_ABAJO;
        if ((v & (NG_IZQ | NG_DCHA)) == (NG_IZQ | NG_DCHA)) v &= (uint16_t)~NG_DCHA;
        n->mandos[j] = v;
    }
}
static void ng_e_salida(void *e, int frec) { ng_son_pon_salida(&((struct ng *)e)->son, frec); }   /* SOMA_693_NEOGEO_SONIDO */
static int ng_e_saca(void *e, int16_t *o, int max) { return ng_son_saca(&((struct ng *)e)->son, o, max); }
static int ng_e_pal(void *e) { (void)e; return 0; }
static const char *ng_e_titulo(void *e) { return ((struct ng *)e)->titulo; }
static const char *ng_e_region(void *e)
{
    int m = ((struct ng *)e)->mvs;
    if (g_ng_soma) return m ? "MVS (recreativa), BIOS de SOMA, 59 Hz" : "AES (consola), BIOS de SOMA, 59 Hz";   /* SOMA_1402 */
    return m ? "MVS (recreativa), 59 Hz" : "AES (consola), 59 Hz";
}
static uint32_t ng_e_est_tam(void) { return ng_estado_tam(); }
static uint32_t ng_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return ng_estado_guarda((const struct ng *)e, b, cap); }
static int ng_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return ng_estado_carga((struct ng *)e, b, n); }
static uint8_t *ng_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct ng *n = (struct ng *)e;                                             /* MVS: la memoria de partidas; AES: la tarjeta */
    if (n->mvs) { *tam = sizeof n->sram; *sucia = n->sram_sucia; return n->sram; }
    *tam = sizeof n->tarjeta; *sucia = n->tarjeta_sucia; return n->tarjeta;
}
static void ng_e_sram_limpia(void *e) { struct ng *n = (struct ng *)e; n->sram_sucia = 0; n->tarjeta_sucia = 0; }
static const char *ng_no_juega(const uint8_t *rom, uint32_t tam)
{
    struct ng_neo h;
    if (ngz_es_zip(rom, tam)) {                                            /* SOMA_694 */
        static struct ngz_ent x[NGZ_MAX]; int nx = ngz_lista(rom, tam, x, NGZ_MAX);
        if (nx <= 0) return "El .zip est\303\241 da\303\261ado.";
        if (!ngz_tam_neo(x, nx)) return "En ese .zip no est\303\241n todos los chips de un juego de Neo Geo (o est\303\241n cifrados).";
        if (ngz_cifrado(x, nx)) return "Este juego trae los chips cifrados en el .zip y SOMA no los descifra. Conv\303\255rtelo a .neo y se podr\303\241 abrir.";   /* SOMA_1405 */
        return "Un chip del .zip no cuadra con su CRC, o no cabe.";   /* SOMA_1402: la BIOS ya no falta nunca */
    }
    if (ng_neo_cabecera(rom, tam, &h)) return "No es un archivo .neo completo.";
    return "La Neo Geo no ha podido arrancar este juego, ni con la BIOS de SOMA.";
}
#endif
static const char *const NG_CTRL[][2] = {
    { "Palanca", "Flechas" }, { "A  B  C", "A  S  D" }, { "D", "W  (o Q, E)" }, { "Start", "Intro" }, { "Select (moneda en el MVS)", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_NG = {
    "Neo Geo", "/neogeo", sizeof(struct ng), NG_ROM_MAX, 0, 0,
    ng_reconoce, F(ng_e_carga), F(ng_e_reinicia), F(ng_e_cuadro), F(ng_e_imagen), F(ng_e_ancho_tv), 4, 3, F(ng_e_mandos), F(ng_e_salida), F(ng_e_saca), F(ng_e_pal),
    F(ng_e_titulo), F(ng_e_region), F(ng_e_est_tam), F(ng_e_est_guarda), F(ng_e_est_carga), F(ng_e_sram), F(ng_e_sram_limpia), NG_CTRL, F(ng_no_juega),
    0, 0, 1, NG_PIEZAS, F(ng_e_carga_piezas), 0, 0
};

/* SOMA_694_NEOGEO_ZIP: la memoria para montar los .zip (ver emu_sis.h) */
void *(*emu_reserva)(uint32_t n);
int64_t emu_hora_s;                                                    /* SOMA_724 */
void (*emu_libera)(void *p);


/* ================================================================ SG-1000 (sg.c, SOMA_703_SG1000) */
static int sg_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (acaba(r, ".sg") || acaba(r, ".sc")) return tam >= 0x1000 && tam <= SG_ROM_MAX + 512 ? 2 : 0;
    return 0;
}
#ifndef EMU_FICHA
static int sg_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return sg_carga((struct sg *)e, rom, tam, region, ruta); }
static void sg_e_reinicia(void *e) { sg_reinicia((struct sg *)e); }
static void sg_e_cuadro(void *e, int dibuja) { struct sg *s = (struct sg *)e; s->destino = dibuja ? s->pantalla : 0; sg_cuadro(s); }
static const uint32_t *sg_e_imagen(void *e, int *w, int *h, int *st) { *w = TMS_ANCHO; *h = TMS_ALTO; *st = TMS_ANCHO; return ((struct sg *)e)->pantalla; }
static int sg_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void sg_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct sg *s = (struct sg *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);
        if (b & (EB_A | EB_B)) v |= SG_B1;
        if (b & (EB_C | EB_X)) v |= SG_B2;
        if (b & EB_START) v |= SG_PAUSA;
        s->botones[j] = v;
    }
}
static void sg_e_salida(void *e, int frec) { sg_pon_salida((struct sg *)e, frec); }
static int sg_e_saca(void *e, int16_t *o, int max) { return sg_saca((struct sg *)e, o, max); }
static int sg_e_pal(void *e) { return ((struct sg *)e)->pal; }
static const char *sg_e_titulo(void *e) { return ((struct sg *)e)->titulo; }
static const char *sg_e_region(void *e)
{
    const struct sg *s = (const struct sg *)e;
    if (s->mapeador) return s->pal ? "PAL, 50 Hz  \302\267  mapeador de Sega" : "NTSC, 60 Hz  \302\267  mapeador de Sega";
    return s->pal ? "PAL, 50 Hz" : "NTSC, 60 Hz";
}
static uint32_t sg_e_est_tam(void) { return sg_estado_tam(); }
static uint32_t sg_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return sg_estado_guarda((const struct sg *)e, b, cap); }
static int sg_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return sg_estado_carga((struct sg *)e, b, n); }
static uint8_t *sg_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void sg_e_sram_limpia(void *e) { (void)e; }
#endif
static const char *const SG_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "Bot\303\263n 1", "S  (o A)" }, { "Bot\303\263n 2", "D" }, { "Pausa de la consola", "Intro" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const SG_MANDO[] = { 0, 0, 0, 0, "Bot\303\263n 1", "Bot\303\263n 2", "Bot\303\263n 1", 0, 0, 0, "Pausa", 0, 0 };
const struct emu_sis EMU_SG = {
    "SG-1000", "/sg1000", sizeof(struct sg), SG_ROM_MAX + 512, 0, 1,
    sg_reconoce, F(sg_e_carga), F(sg_e_reinicia), F(sg_e_cuadro), F(sg_e_imagen), F(sg_e_ancho_tv), 4, 3, F(sg_e_mandos), F(sg_e_salida), F(sg_e_saca), F(sg_e_pal),
    F(sg_e_titulo), F(sg_e_region), F(sg_e_est_tam), F(sg_e_est_guarda), F(sg_e_est_carga), F(sg_e_sram), F(sg_e_sram_limpia), SG_CTRL, 0,
    0, 0, 0, 0, 0, SG_MANDO, 0
};


/* ================================================================ ColecoVision (coleco.c, SOMA_704_COLECOVISION) */
static int cv_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!(acaba(r, ".col") || acaba(r, ".cv"))) return 0;
    if (tam < 0x400 || tam > CV_ROM_MAX + 512) return 0;
    (void)c; (void)n;
    return 2;
}
#ifndef EMU_FICHA
static int cv_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *pt, int region, const char *ruta)
{
    if (region >= 0 && (region & EMU_VARIANTE)) region &= 0xFF;
    return cv_carga((struct coleco *)e, rom, tam, pz[0], pt[0], region == 2 ? 2 : 0, ruta);
}
static int cv_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return cv_carga((struct coleco *)e, rom, tam, 0, 0, region, ruta); }
static void cv_e_reinicia(void *e) { cv_reinicia((struct coleco *)e); }
static void cv_e_cuadro(void *e, int dibuja) { struct coleco *c = (struct coleco *)e; c->destino = dibuja ? c->pantalla : 0; cv_cuadro(c); }
static const uint32_t *cv_e_imagen(void *e, int *w, int *h, int *st) { *w = TMS_ANCHO; *h = TMS_ALTO; *st = TMS_ANCHO; return ((struct coleco *)e)->pantalla; }
static int cv_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void cv_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct coleco *c = (struct coleco *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);
        if (b & (EB_B | EB_A)) v |= CV_FUEGO_I;                          /* el boton izquierdo: S (o A) */
        if (b & (EB_C | EB_X)) v |= CV_FUEGO_D;                          /* el derecho: D (o Q) */
        c->botones[j] = v;
    }
}
static void cv_e_extra(void *e, uint32_t x)
{
    struct coleco *c = (struct coleco *)e;
    c->tecla[0] = (uint8_t)((x & EX_TECLA) ? (x >> 16) & 15 : CV_SIN_TECLA);
}
static void cv_e_salida(void *e, int frec) { cv_pon_salida((struct coleco *)e, frec); }
static int cv_e_saca(void *e, int16_t *o, int max) { return cv_saca((struct coleco *)e, o, max); }
static int cv_e_pal(void *e) { return ((struct coleco *)e)->pal; }
static const char *cv_e_titulo(void *e) { return ((struct coleco *)e)->titulo; }
static const char *cv_e_region(void *e)
{
    const struct coleco *c = (const struct coleco *)e;
    if (c->megacart) return c->pal ? "PAL, 50 Hz  \302\267  MegaCart" : "NTSC, 60 Hz  \302\267  MegaCart";
    return c->pal ? "PAL, 50 Hz" : "NTSC, 60 Hz";
}
static uint32_t cv_e_est_tam(void) { return cv_estado_tam(); }
static uint32_t cv_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return cv_estado_guarda((const struct coleco *)e, b, cap); }
static int cv_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return cv_estado_carga((struct coleco *)e, b, n); }
static uint8_t *cv_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void cv_e_sram_limpia(void *e) { (void)e; }
static const char *cv_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (!cv_cabecera(rom, tam)) return "No parece un cartucho de ColecoVision (no empieza por AA 55 ni 55 AA).";
    return "Falta la BIOS de la ColecoVision: copia la tuya (colecovision.rom, 8 KB) en la carpeta roms/bios.";
}
#endif
static const char *const CV_CTRL[][2] = {
    { "Palanca", "Flechas" }, { "Bot\303\263n izquierdo", "S  (o A)" }, { "Bot\303\263n derecho", "D" },
    { "Teclado num\303\251rico 0-9", "1 2 3 ... 0 (la fila de las cifras)" }, { "Teclas * y #", "Las dos de la derecha del 0" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const CV_MANDO[] = { 0, 0, 0, 0, "Bot\303\263n izquierdo", "Bot\303\263n derecho", "Bot\303\263n izquierdo", 0, 0, 0, 0, 0, 0 };
static const char *const CV_PIEZAS[] = { "colecovision.rom|coleco.rom|COLECO.ROM|ColecoVision.rom|colecovision.bin|coleco.bin|bios.col|bios.rom", 0 };
const struct emu_sis EMU_CV = {
    "ColecoVision", "/coleco", sizeof(struct coleco), CV_ROM_MAX + 512, 0, 1,
    cv_reconoce, F(cv_e_carga), F(cv_e_reinicia), F(cv_e_cuadro), F(cv_e_imagen), F(cv_e_ancho_tv), 4, 3, F(cv_e_mandos), F(cv_e_salida), F(cv_e_saca), F(cv_e_pal),
    F(cv_e_titulo), F(cv_e_region), F(cv_e_est_tam), F(cv_e_est_guarda), F(cv_e_est_carga), F(cv_e_sram), F(cv_e_sram_limpia), CV_CTRL, F(cv_no_juega),
    F(cv_e_extra), 0, 1, CV_PIEZAS, F(cv_e_carga_piezas), CV_MANDO, 0
};


/* ================================================================ MSX (msx.c, SOMA_705_MSX) */
static int msx_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam < 0x2000 || tam > MSX_ROM_MAX) return 0;
    if (acaba(r, ".mx1")) return 2;
    if (acaba(r, ".rom")) { int ab = c && n >= 2 && c[0] == 'A' && c[1] == 'B'; return ab ? 2 : 0; }   /* .rom es de cualquiera: con "AB" */
    return 0;
}
#ifndef EMU_FICHA
static int msx_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *pt, int region, const char *ruta)
{
    if (region >= 0 && (region & EMU_VARIANTE)) region &= 0xFF;
    return msx_carga((struct msx *)e, rom, tam, pz[0], pt[0], pz[1], pt[1], region == 2 ? 2 : 0, ruta);
}
static int msx_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return msx_carga((struct msx *)e, rom, tam, 0, 0, 0, 0, region, ruta); }
static void msx_e_reinicia(void *e) { msx_reinicia((struct msx *)e); }
static void msx_e_cuadro(void *e, int dibuja) { struct msx *m = (struct msx *)e; m->destino = dibuja ? m->pantalla : 0; msx_cuadro(m); }
static const uint32_t *msx_e_imagen(void *e, int *w, int *h, int *st) { *w = TMS_ANCHO; *h = TMS_ALTO; *st = TMS_ANCHO; return ((struct msx *)e)->pantalla; }
static int msx_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void msx_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct msx *m = (struct msx *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);
        if (b & (EB_B | EB_A)) v |= MSX_A;
        if (b & (EB_C | EB_X)) v |= MSX_B;
        m->joy[j] = v;
    }
}
static void msx_e_teclado(void *e, const uint8_t *p) { msx_teclas_pc((struct msx *)e, p); }
static void msx_e_salida(void *e, int frec) { msx_pon_salida((struct msx *)e, frec); }
static int msx_e_saca(void *e, int16_t *o, int max) { return msx_saca((struct msx *)e, o, max); }
static int msx_e_pal(void *e) { return ((struct msx *)e)->pal; }
static const char *msx_e_titulo(void *e) { return ((struct msx *)e)->titulo; }
static const char *msx_e_region(void *e)
{
    const struct msx *m = (const struct msx *)e;
    static char t[64]; const char *a = m->pal ? "PAL, 50 Hz  \302\267  " : "NTSC, 60 Hz  \302\267  ", *b = msx_mapeador_nombre(m->mapeador);
    uint32_t k = 0; while (*a && k < 30) t[k++] = *a++;
    while (*b && k + 1 < sizeof t) t[k++] = *b++;
    t[k] = 0; return t;
}
static uint32_t msx_e_est_tam(void) { return msx_estado_tam(); }
static uint32_t msx_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return msx_estado_guarda((const struct msx *)e, b, cap); }
static int msx_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return msx_estado_carga((struct msx *)e, b, n); }
static uint8_t *msx_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void msx_e_sram_limpia(void *e) { (void)e; }
static const char *msx_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (!msx_cabecera(rom, tam)) return "No parece un cartucho de MSX (no tiene la cabecera AB).";
    return "Falta la BIOS del MSX: copia la de tu MSX (MSX.ROM, 32 KB) o la libre C-BIOS (cbios_main_msx1.rom y cbios_logo_msx1.rom, de "
           "cbios.github.io) en la carpeta roms/bios.";
}
#endif
static const char *const MSX_CTRL[][2] = {
    { "Joystick", "Flechas" }, { "Disparo A", "S  (o A)" }, { "Disparo B", "D" }, { "El teclado del MSX", "El del PC (letras, cifras, espacio, Intro, May\303\272s, Ctrl, F1-F4)" },
    { "F5 / STOP / ESC / TAB / SELECT del MSX", "F9 / F10 / F11 / F12 / Re P\303\241g" }, { "GRAPH / CODE", "Alt / Alt Gr" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const MSX_MANDO[] = { 0, 0, 0, 0, "Disparo A", "Disparo B", "Disparo A", 0, 0, 0, 0, 0, 0 };
static const char *const MSX_PIEZAS[] = { "MSX.ROM|msx.rom|cbios_main_msx1.rom|cbios_main_msx1_eu.rom|cbios_main_msx1_jp.rom|cbios_main_msx1_br.rom|msx1.rom|bios.rom",
                                          "cbios_logo_msx1.rom", 0 };
const struct emu_sis EMU_MSX = {
    "MSX", "/msx", sizeof(struct msx), MSX_ROM_MAX, 0, 1,
    msx_reconoce, F(msx_e_carga), F(msx_e_reinicia), F(msx_e_cuadro), F(msx_e_imagen), F(msx_e_ancho_tv), 4, 3, F(msx_e_mandos), F(msx_e_salida), F(msx_e_saca), F(msx_e_pal),
    F(msx_e_titulo), F(msx_e_region), F(msx_e_est_tam), F(msx_e_est_guarda), F(msx_e_est_carga), F(msx_e_sram), F(msx_e_sram_limpia), MSX_CTRL, F(msx_no_juega),
    0, 0, 1, MSX_PIEZAS, F(msx_e_carga_piezas), MSX_MANDO, F(msx_e_teclado)
};

/* ================================================================ la lista */
/* ================================================================ PC Engine / TurboGrafx-16 (pce.c, SOMA_706_PCENGINE) */
static int pce_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    (void)c; (void)n;
    if (!acaba(r, ".pce")) return 0;
    return tam >= 0x2000 && tam <= PCE_ROM_MAX ? 2 : 0;
}
#ifndef EMU_FICHA
static int pce_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return pce_carga((struct pce *)e, rom, tam, region >= 1 ? 1 : region == 0 ? 0 : -1, ruta); }   /* Europa: la TurboGrafx tambien */
static void pce_e_reinicia(void *e) { pce_reinicia((struct pce *)e); }
static void pce_e_cuadro(void *e, int dibuja) { struct pce *p = (struct pce *)e; p->destino = dibuja ? p->pantalla : 0; pce_cuadro(p); }
static const uint32_t *pce_e_imagen(void *e, int *w, int *h, int *st) { struct pce *p = (struct pce *)e; *w = p->ancho; *h = PCE_ALTO; *st = PCE_ANCHO; return p->pantalla; }
/* el reloj de los puntos: a 5,37 MHz (256) tal cual; a 7,16 (336) y 10,7 (512) caben en el mismo ancho de la tele */
static int pce_e_ancho_tv(void *e, int w)
{
    switch (((struct pce *)e)->vce_ctrl & 3) { case 0: return w; case 1: return w * 3 / 4; default: return w / 2; }
}
static void pce_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct pce *p = (struct pce *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);            /* la cruceta tiene los mismos bits */
        if (b & (EB_A | EB_B)) v |= PCE_II;                                   /* II: el de la izquierda, S (o A) */
        if (b & (EB_C | EB_X)) v |= PCE_I;                                    /* I: D */
        if (b & EB_START) v |= PCE_RUN;
        if (b & (EB_MODO | EB_SELECT)) v |= PCE_SELECT;
        if ((v & (PCE_ARRIBA | PCE_ABAJO)) == (PCE_ARRIBA | PCE_ABAJO)) v &= (uint8_t)~PCE_ABAJO;
        if ((v & (PCE_IZQ | PCE_DCHA)) == (PCE_IZQ | PCE_DCHA)) v &= (uint8_t)~PCE_DCHA;
        p->botones[j] = v;
    }
}
static void pce_e_salida(void *e, int frec) { pce_pon_salida((struct pce *)e, frec); }
static int pce_e_saca(void *e, int16_t *o, int max) { return pce_saca((struct pce *)e, o, max); }
static int pce_e_pal(void *e) { (void)e; return 0; }
static const char *pce_e_titulo(void *e) { return ((struct pce *)e)->titulo; }
static const char *pce_e_region(void *e) { return ((struct pce *)e)->region_us ? "Am\303\251rica (TurboGrafx-16), 60 Hz" : "Jap\303\263n (PC Engine), 60 Hz"; }
static uint32_t pce_e_est_tam(void) { return pce_estado_tam(); }
static uint32_t pce_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return pce_estado_guarda((const struct pce *)e, b, cap); }
static int pce_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct pce *p = (struct pce *)e; int fs = p->frec_salida;
    int r = pce_estado_carga(p, b, n);
    if (!r) pce_pon_salida(p, fs);
    return r;
}
static uint8_t *pce_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void pce_e_sram_limpia(void *e) { (void)e; }
static const char *pce_no_juega(const uint8_t *rom, uint32_t tam)
{
    (void)rom;
    if (tam > PCE_ROM_MAX) return "Es demasiado grande para una HuCard.";
    return "No parece una HuCard: no tiene el vector de arranque al final del primer banco (los juegos en CD-ROM no van aqu\303\255).";
}
#endif
static const char *const PCE_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "Bot\303\263n II", "S  (o A)" }, { "Bot\303\263n I", "D" }, { "Run", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const PCE_MANDO[] = { 0, 0, 0, 0, "Bot\303\263n II", "Bot\303\263n I", "Bot\303\263n II", 0, 0, 0, "Run", "Select", 0 };
const struct emu_sis EMU_PCE = {
    "PC Engine", "/pce", sizeof(struct pce), PCE_ROM_MAX, 0, 1,
    pce_reconoce, F(pce_e_carga), F(pce_e_reinicia), F(pce_e_cuadro), F(pce_e_imagen), F(pce_e_ancho_tv), 4, 3, F(pce_e_mandos), F(pce_e_salida), F(pce_e_saca), F(pce_e_pal),
    F(pce_e_titulo), F(pce_e_region), F(pce_e_est_tam), F(pce_e_est_guarda), F(pce_e_est_carga), F(pce_e_sram), F(pce_e_sram_limpia), PCE_CTRL, F(pce_no_juega),
    0, 0, 0, 0, 0, PCE_MANDO, 0
};

/* ================================================================ Game Boy y Game Boy Color (gb.c, SOMA_707_GAMEBOY) */
static int cab_color(const uint8_t *c, uint32_t n) { return n < 0x150 ? 0 : c[0x143] == 0xC0 ? 2 : c[0x143] == 0x80 ? 1 : 0; }   /* la ficha va sin gb.c */
static int gb_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!acaba(r, ".gb") || tam < 0x8000 || tam > GB_ROM_MAX) return 0;
    if (c && cab_color(c, n) == 2) return 1;            /* solo para la Color: que la juegue la Color */
    return 2;
}
static int gbc_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam < 0x8000 || tam > GB_ROM_MAX) return 0;
    if (acaba(r, ".gbc") || acaba(r, ".cgb")) return 2;
    if (acaba(r, ".gb") && c && cab_color(c, n) == 2) return 2;
    return 0;
}
#ifndef EMU_FICHA
static int gb_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return gb_carga((struct gb *)e, rom, tam, 0, ruta); }
static int gbc_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return gb_carga((struct gb *)e, rom, tam, 1, ruta); }
static void gb_e_reinicia(void *e) { gb_reinicia((struct gb *)e); }
static void gb_e_cuadro(void *e, int dibuja) { struct gb *g = (struct gb *)e; g->destino = dibuja ? g->pantalla : 0; gb_cuadro(g); }
static const uint32_t *gb_e_imagen(void *e, int *w, int *h, int *st) { *w = GB_ANCHO; *h = GB_ALTO; *st = GB_ANCHO; return ((struct gb *)e)->pantalla; }
static int gb_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void gb_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis; (void)b1;
    struct gb *g = (struct gb *)e; uint8_t v = 0, ant = g->botones;
    if (b0 & EB_DCHA) v |= GB_DCHA;
    if (b0 & EB_IZQ) v |= GB_IZQ;
    if (b0 & EB_ARRIBA) v |= GB_ARRIBA;
    if (b0 & EB_ABAJO) v |= GB_ABAJO;
    if ((v & (GB_IZQ | GB_DCHA)) == (GB_IZQ | GB_DCHA)) v &= (uint8_t)~GB_DCHA;
    if ((v & (GB_ARRIBA | GB_ABAJO)) == (GB_ARRIBA | GB_ABAJO)) v &= (uint8_t)~GB_ABAJO;
    if (b0 & (EB_A | EB_B)) v |= GB_B;                                    /* B: S (o A), a la izquierda como en la consola */
    if (b0 & (EB_C | EB_X)) v |= GB_A;                                    /* A: D */
    if (b0 & EB_START) v |= GB_START;
    if (b0 & (EB_MODO | EB_SELECT)) v |= GB_SELECT;
    g->botones = v;
    if (v & ~ant) g->ifl |= 0x10;                                         /* la interrupcion del mando al pulsar */
}
static void gb_e_salida(void *e, int frec) { gb_pon_salida((struct gb *)e, frec); }
static int gb_e_saca(void *e, int16_t *o, int max) { return gb_saca((struct gb *)e, o, max); }
static int gb_e_pal(void *e) { (void)e; return 0; }
static const char *gb_e_titulo(void *e) { return ((struct gb *)e)->titulo; }
static const char *gb_e_region(void *e)
{
    const struct gb *g = (const struct gb *)e;
    static char t[64]; const char *a = g->cgb ? (g->doble ? "Color, doble velocidad  \302\267  " : "Color  \302\267  ") : "Game Boy  \302\267  ", *b = gb_mbc_nombre(g->mbc);
    uint32_t k = 0; while (*a && k < 40) t[k++] = *a++;
    while (*b && k + 12 < sizeof t) t[k++] = *b++;
    if (g->pilas && g->ram_tam) { const char *c = ", con pilas"; while (*c && k + 1 < sizeof t) t[k++] = *c++; }
    t[k] = 0; return t;
}
static uint32_t gb_e_est_tam(void) { return gb_estado_tam(); }
static uint32_t gb_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return gb_estado_guarda((const struct gb *)e, b, cap); }
static int gb_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct gb *g = (struct gb *)e; int fs = g->frec_salida;
    int r = gb_estado_carga(g, b, n);
    if (!r) gb_pon_salida(g, fs);
    return r;
}
static uint8_t *gb_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct gb *g = (struct gb *)e;
    if (!g->pilas || !g->ram_tam) { *tam = 0; *sucia = 0; return 0; }
    *tam = g->ram_tam; *sucia = g->sram_sucia; return g->sram;
}
static void gb_e_sram_limpia(void *e) { ((struct gb *)e)->sram_sucia = 0; }
static const char *gb_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (tam < 0x8000) return "Es demasiado peque\303\261a para un cartucho de Game Boy (m\303\255nimo 32 KB).";
    if (!gb_cabecera_ok(rom, tam)) return "No parece un cartucho de Game Boy: no tiene el logotipo de Nintendo en su cabecera.";
    return "Es demasiado grande para un cartucho de Game Boy.";
}
#endif
static const char *const GB_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "B", "S  (o A)" }, { "A", "D" }, { "Start", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const GB_MANDO[] = { 0, 0, 0, 0, "B", "A", "B", 0, 0, 0, "Start", "Select", 0 };
const struct emu_sis EMU_GB = {
    "Game Boy", "/gb", sizeof(struct gb), GB_ROM_MAX, 0, 0,
    gb_reconoce, F(gb_e_carga), F(gb_e_reinicia), F(gb_e_cuadro), F(gb_e_imagen), F(gb_e_ancho_tv), 10, 9, F(gb_e_mandos), F(gb_e_salida), F(gb_e_saca), F(gb_e_pal),
    F(gb_e_titulo), F(gb_e_region), F(gb_e_est_tam), F(gb_e_est_guarda), F(gb_e_est_carga), F(gb_e_sram), F(gb_e_sram_limpia), GB_CTRL, F(gb_no_juega),
    0, 0, 0, 0, 0, GB_MANDO, 0
};
const struct emu_sis EMU_GBC = {
    "Game Boy Color", "/gbc", sizeof(struct gb), GB_ROM_MAX, 0, 0,
    gbc_reconoce, F(gbc_e_carga), F(gb_e_reinicia), F(gb_e_cuadro), F(gb_e_imagen), F(gb_e_ancho_tv), 10, 9, F(gb_e_mandos), F(gb_e_salida), F(gb_e_saca), F(gb_e_pal),
    F(gb_e_titulo), F(gb_e_region), F(gb_e_est_tam), F(gb_e_est_guarda), F(gb_e_est_carga), F(gb_e_sram), F(gb_e_sram_limpia), GB_CTRL, F(gb_no_juega),
    0, 0, 0, 0, 0, GB_MANDO, 0
};

/* ================================================================ Atari 7800 (a78.c, SOMA_708_ATARI7800) */
static int a78_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!acaba(r, ".a78") || tam < 2048 || tam > A78_ROM_MAX) return 0;
    (void)c; (void)n;
    return 2;
}
#ifndef EMU_FICHA
static int a78_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { return a78_carga((struct a78 *)e, rom, tam, region, ruta); }
static void a78_e_reinicia(void *e) { a78_reinicia((struct a78 *)e); }
static void a78_e_cuadro(void *e, int dibuja) { struct a78 *m = (struct a78 *)e; m->destino = dibuja ? m->pantalla : 0; a78_cuadro(m); }
static const uint32_t *a78_e_imagen(void *e, int *w, int *h, int *st) { *w = A78_ANCHO; *h = A78_ALTO; *st = A78_ANCHO; return ((struct a78 *)e)->pantalla; }
static int a78_e_ancho_tv(void *e, int w) { (void)e; (void)w; return 320; }
static void a78_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct a78 *m = (struct a78 *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);           /* la cruceta tiene los mismos bits */
        if (b & (EB_A | EB_B)) v |= A78_B1;
        if (b & (EB_C | EB_X)) v |= A78_B2;
        m->botones[j] = v;
    }
    m->consola = (uint8_t)(((b0 & EB_START) ? A78_RESET : 0) | ((b0 & (EB_SELECT | EB_MODO)) ? A78_SELECT : 0) | ((b0 & EB_Y) ? A78_PAUSA : 0));
}
static void a78_e_salida(void *e, int frec) { a78_pon_salida((struct a78 *)e, frec); }
static int a78_e_saca(void *e, int16_t *o, int max) { return a78_saca((struct a78 *)e, o, max); }
static int a78_e_pal(void *e) { return ((struct a78 *)e)->pal; }
static const char *a78_e_titulo(void *e) { return ((struct a78 *)e)->titulo; }
static const char *a78_e_region(void *e)
{
    const struct a78 *m = (const struct a78 *)e;
    if (m->supergame) return m->pal ? "PAL, 50 Hz  \302\267  SuperGame" : "NTSC, 60 Hz  \302\267  SuperGame";
    return m->pal ? "PAL, 50 Hz" : "NTSC, 60 Hz";
}
static uint32_t a78_e_est_tam(void) { return a78_estado_tam(); }
static uint32_t a78_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return a78_estado_guarda((const struct a78 *)e, b, cap); }
static int a78_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct a78 *m = (struct a78 *)e; int fs = m->frec_salida;
    int r = a78_estado_carga(m, b, n);
    if (!r) a78_pon_salida(m, fs);
    return r;
}
static uint8_t *a78_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void a78_e_sram_limpia(void *e) { (void)e; }
#endif
static const char *const A78_CTRL[][2] = {
    { "Joystick", "Flechas" }, { "Bot\303\263n izquierdo", "S  (o A)" }, { "Bot\303\263n derecho", "D" }, { "Reset de la consola", "Intro" },
    { "Select de la consola", "May\303\272s derecha" }, { "Pausa de la consola", "W" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const A78_MANDO[] = { 0, 0, 0, 0, "Bot\303\263n izquierdo", "Bot\303\263n derecho", "Bot\303\263n izquierdo", "Pausa de la consola", 0, 0, "Reset", "Select", 0 };
const struct emu_sis EMU_A78 = {
    "Atari 7800", "/a7800", sizeof(struct a78), A78_ROM_MAX, 0, 1,
    a78_reconoce, F(a78_e_carga), F(a78_e_reinicia), F(a78_e_cuadro), F(a78_e_imagen), F(a78_e_ancho_tv), 4, 3, F(a78_e_mandos), F(a78_e_salida), F(a78_e_saca), F(a78_e_pal),
    F(a78_e_titulo), F(a78_e_region), F(a78_e_est_tam), F(a78_e_est_guarda), F(a78_e_est_carga), F(a78_e_sram), F(a78_e_sram_limpia), A78_CTRL, 0,
    0, 0, 0, 0, 0, A78_MANDO, 0
};

/* ================================================================ WonderSwan y WonderSwan Color (ws.c, SOMA_709_WONDERSWAN) */
static int cab_ws(const uint8_t *c, uint32_t n, uint32_t tam) { (void)c; (void)n; return tam >= 0x10000 && tam <= WS_ROM_MAX && !(tam & 0xFFFF); }
static int ws_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam) { return acaba(r, ".ws") && cab_ws(c, n, tam) ? 2 : 0; }
static int wsc_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam) { return (acaba(r, ".wsc") || acaba(r, ".pc2")) && cab_ws(c, n, tam) ? 2 : 0; }
#ifndef EMU_FICHA
static int ws_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return ws_carga((struct ws *)e, rom, tam, 0, ruta); }
static int wsc_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return ws_carga((struct ws *)e, rom, tam, 1, ruta); }
static void ws_e_reinicia(void *e) { ws_reinicia((struct ws *)e); }
static void ws_e_cuadro(void *e, int dibuja) { (void)dibuja; ws_cuadro((struct ws *)e); }
static const uint32_t *ws_e_imagen(void *e, int *w, int *h, int *st) { const uint32_t *p = ws_imagen((struct ws *)e, w, h); *st = *w; return p; }
static int ws_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void ws_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis; (void)b1;
    struct ws *w = (struct ws *)e; uint16_t v = 0, ant = w->botones;
    uint16_t cruz = 0, otra = 0;                                         /* la que lleva las flechas y la que lleva Q W E */
    if (b0 & EB_ARRIBA) cruz |= 1;
    if (b0 & EB_DCHA) cruz |= 2;
    if (b0 & EB_ABAJO) cruz |= 4;
    if (b0 & EB_IZQ) cruz |= 8;
    if (b0 & EB_X) otra |= 1;
    if (b0 & EB_Y) otra |= 2;
    if (b0 & EB_Z) otra |= 4;
    if (b0 & EB_MODO) otra |= 8;
    if (w->vertical) {                                                   /* en vertical, la cruz Y es la que mira hacia arriba */
        uint16_t r = (uint16_t)(((cruz & 1) ? 2 : 0) | ((cruz & 2) ? 4 : 0) | ((cruz & 4) ? 8 : 0) | ((cruz & 8) ? 1 : 0));
        v = (uint16_t)(r << 4 | otra);
    } else v = (uint16_t)(cruz | otra << 4);
    if (b0 & (EB_A | EB_B)) v |= WS_B;
    if (b0 & EB_C) v |= WS_A;
    if (b0 & EB_START) v |= WS_START;
    w->botones = v;
    if (v & ~ant) ws_tecla(w);
}
static void ws_e_salida(void *e, int frec) { ws_pon_salida((struct ws *)e, frec); }
static int ws_e_saca(void *e, int16_t *o, int max) { return ws_saca((struct ws *)e, o, max); }
static int ws_e_pal(void *e) { (void)e; return 0; }
static const char *ws_e_titulo(void *e) { return ((struct ws *)e)->titulo; }
static const char *ws_e_region(void *e)
{
    const struct ws *w = (const struct ws *)e;
    if (w->color) return w->vertical ? "Color  \302\267  en vertical" : "Color";
    return w->vertical ? "WonderSwan  \302\267  en vertical" : "WonderSwan";
}
static uint32_t ws_e_est_tam(void) { return ws_estado_tam(); }
static uint32_t ws_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return ws_estado_guarda((const struct ws *)e, b, cap); }
static int ws_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct ws *w = (struct ws *)e; int fs = w->frec_salida;
    int r = ws_estado_carga(w, b, n);
    if (!r) ws_pon_salida(w, fs);
    return r;
}
static uint8_t *ws_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct ws *w = (struct ws *)e;
    *sucia = w->sram_sucia;
    if (w->sram_tam) { *tam = (uint32_t)w->sram_tam; return w->sram; }
    if (w->eeprom_palabras) { *tam = (uint32_t)w->eeprom_palabras * 2u; return (uint8_t *)w->eeprom; }
    *tam = 0; *sucia = 0; return 0;
}
static void ws_e_sram_limpia(void *e) { ((struct ws *)e)->sram_sucia = 0; }
static const char *ws_no_juega(const uint8_t *rom, uint32_t tam)
{
    (void)rom;
    if (tam < 0x10000 || (tam & 0xFFFF)) return "No parece un cartucho de WonderSwan: su tama\303\261o no es un n\303\272mero entero de bancos de 64 KB.";
    return "No parece un cartucho de WonderSwan: no termina con el salto de arranque.";
}
#endif
static const char *const WS_CTRL[][2] = {
    { "Cruz X", "Flechas" }, { "Cruz Y (Y1 a Y4)", "Q  W  E  May\303\272s derecha" }, { "B", "S  (o A)" }, { "A", "D" }, { "Start", "Intro" },
    { "En vertical", "las flechas mueven la cruz Y y Q W E, la X" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const WS_MANDO[] = { 0, 0, 0, 0, "B", "A", "B", "Y2", "Y1", "Y3", "Start", "Y4", 0 };
const struct emu_sis EMU_WS = {
    "WonderSwan", "/ws", sizeof(struct ws), WS_ROM_MAX, 0, 0,
    ws_reconoce, F(ws_e_carga), F(ws_e_reinicia), F(ws_e_cuadro), F(ws_e_imagen), F(ws_e_ancho_tv), 0, 0, F(ws_e_mandos), F(ws_e_salida), F(ws_e_saca), F(ws_e_pal),
    F(ws_e_titulo), F(ws_e_region), F(ws_e_est_tam), F(ws_e_est_guarda), F(ws_e_est_carga), F(ws_e_sram), F(ws_e_sram_limpia), WS_CTRL, F(ws_no_juega),
    0, 0, 0, 0, 0, WS_MANDO, 0
};
const struct emu_sis EMU_WSC = {
    "WonderSwan Color", "/wsc", sizeof(struct ws), WS_ROM_MAX, 0, 0,
    wsc_reconoce, F(wsc_e_carga), F(ws_e_reinicia), F(ws_e_cuadro), F(ws_e_imagen), F(ws_e_ancho_tv), 0, 0, F(ws_e_mandos), F(ws_e_salida), F(ws_e_saca), F(ws_e_pal),
    F(ws_e_titulo), F(ws_e_region), F(ws_e_est_tam), F(ws_e_est_guarda), F(ws_e_est_carga), F(ws_e_sram), F(ws_e_sram_limpia), WS_CTRL, F(ws_no_juega),
    0, 0, 0, 0, 0, WS_MANDO, 0
};

/* ================================================================ Game Boy Advance (gba*.c, SOMA_710_GBA) */
static int gba_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!(acaba(r, ".gba") || acaba(r, ".agb")) || tam < 0xC0 || tam > GBA_ROM_MAX) return 0;
    if (c && n > 0xB2 && c[0xB2] != 0x96) return 0;
    return 2;
}
#ifndef EMU_FICHA
static int gba_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *pt, int region, const char *ruta)
{
    (void)region;
    return gba_carga((struct gba *)e, rom, tam, pz[0], pt[0], ruta);
}
static int gba_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return gba_carga((struct gba *)e, rom, tam, 0, 0, ruta); }
static void gba_e_reinicia(void *e) { gba_reinicia((struct gba *)e); }
static void gba_e_cuadro(void *e, int dibuja) { struct gba *g = (struct gba *)e; g->destino = dibuja ? g->pantalla : 0; gba_cuadro(g); }
static const uint32_t *gba_e_imagen(void *e, int *w, int *h, int *st) { *w = GBA_ANCHO; *h = GBA_ALTO; *st = GBA_ANCHO; return ((struct gba *)e)->pantalla; }
static int gba_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void gba_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis; (void)b1;
    struct gba *g = (struct gba *)e; uint16_t v = 0;
    if (b0 & EB_DCHA) v |= GBA_DCHA;
    if (b0 & EB_IZQ) v |= GBA_IZQ;
    if (b0 & EB_ARRIBA) v |= GBA_ARRIBA;
    if (b0 & EB_ABAJO) v |= GBA_ABAJO;
    if ((v & (GBA_IZQ | GBA_DCHA)) == (GBA_IZQ | GBA_DCHA)) v &= (uint16_t)~GBA_DCHA;
    if ((v & (GBA_ARRIBA | GBA_ABAJO)) == (GBA_ARRIBA | GBA_ABAJO)) v &= (uint16_t)~GBA_ABAJO;
    if (b0 & (EB_A | EB_B)) v |= GBA_B;                                   /* B: S (o A), a la izquierda */
    if (b0 & EB_C) v |= GBA_A;                                            /* A: D */
    if (b0 & (EB_X | EB_L)) v |= GBA_L;
    if (b0 & (EB_Z | EB_R)) v |= GBA_R;
    if (b0 & EB_START) v |= GBA_START;
    if (b0 & (EB_MODO | EB_SELECT)) v |= GBA_SELECT;
    g->teclas = v;
}
static void gba_e_salida(void *e, int frec) { gba_pon_salida((struct gba *)e, frec); }
static int gba_e_saca(void *e, int16_t *o, int max) { return gba_saca((struct gba *)e, o, max); }
static int gba_e_pal(void *e) { (void)e; return 0; }
static const char *gba_e_titulo(void *e) { return ((struct gba *)e)->titulo; }
static const char *gba_e_region(void *e)
{
    const struct gba *g = (const struct gba *)e;
    static char t[80]; const char *a = g->bios_usuario ? "Con tu BIOS  \302\267  " : "BIOS de SOMA  \302\267  ", *b = gba_guarda_nombre(g->tipo_guarda);
    uint32_t k = 0; while (*a && k < 40) t[k++] = *a++;
    while (*b && k + 1 < sizeof t) t[k++] = *b++;
    t[k] = 0; return t;
}
static uint32_t gba_e_est_tam(void) { return gba_estado_tam(); }
static uint32_t gba_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return gba_estado_guarda((const struct gba *)e, b, cap); }
static int gba_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct gba *g = (struct gba *)e; int fs = g->frec_salida;
    int r = gba_estado_carga(g, b, n);
    if (!r) gba_pon_salida(g, fs);
    return r;
}
static uint8_t *gba_e_sram(void *e, uint32_t *tam, int *sucia)
{
    struct gba *g = (struct gba *)e;
    uint32_t t = gba_guarda_tam(g);
    if (!t) { *tam = 0; *sucia = 0; return 0; }
    if (g->tipo_guarda == GG_EEPROM) t = 8192;                           /* la EEPROM: se guarda entera (aun no se sabe si es de 512) */
    *tam = t; *sucia = g->guarda_sucia; return g->guarda;
}
static void gba_e_sram_limpia(void *e) { ((struct gba *)e)->guarda_sucia = 0; }
static const char *gba_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (tam > GBA_ROM_MAX) return "Es demasiado grande para un cartucho de Game Boy Advance (32 MB como mucho).";
    (void)rom;
    return "No parece un cartucho de Game Boy Advance: su cabecera no tiene el 0x96 que lleva siempre.";
}
#endif
static const char *const GBA_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "B", "S  (o A)" }, { "A", "D" }, { "L  R", "Q  E" }, { "Start", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const GBA_MANDO[] = { 0, 0, 0, 0, "B", "A", "B", 0, "L", "R", "Start", "Select", 0 };
static const char *const GBA_PIEZAS[] = { "gba_bios.bin|GBA_BIOS.BIN|gba.bin|bios.gba", 0 };
const struct emu_sis EMU_GBA = {
    "Game Boy Advance", "/gba", sizeof(struct gba), GBA_ROM_MAX, 0, 0,
    gba_reconoce, F(gba_e_carga), F(gba_e_reinicia), F(gba_e_cuadro), F(gba_e_imagen), F(gba_e_ancho_tv), 3, 2, F(gba_e_mandos), F(gba_e_salida), F(gba_e_saca), F(gba_e_pal),
    F(gba_e_titulo), F(gba_e_region), F(gba_e_est_tam), F(gba_e_est_guarda), F(gba_e_est_carga), F(gba_e_sram), F(gba_e_sram_limpia), GBA_CTRL, F(gba_no_juega),
    0, 0, 1, GBA_PIEZAS, F(gba_e_carga_piezas), GBA_MANDO, 0
};

/* ================================================================ 32X (s32x.c) SOMA_711_32X: la Mega Drive con el 32X; la struct md va
 * al principio de la struct s32x, asi que lo que es de la Mega Drive (imagen, mandos, titulo, region, SRAM) es lo mismo */
static int s32x_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam < 0x400 || tam > S32X_ROM_MAX + 512) return 0;
    if (acaba(r, ".32x")) return 3;
    if (!(acaba(r, ".bin") || acaba(r, ".md") || acaba(r, ".gen")) || !c || n < 0x108) return 0;
    /* SOMA_906_32X_JUEGOS: como s32x_es_rom (aqui va aparte: el nucleo enlaza este archivo sin s32x.c): "SEGA 32X", o "SEGA" y el
     * arranque estandar del 32X en 0x3F0 (los del kit de Chilly Willy dicen "SEGA GENESIS") */
    static const char M[] = "SEGA 32X";
    int si = 1;
    for (int i = 0; i < 8; i++) if (c[0x100 + i] != (uint8_t)M[i]) si = 0;
    if (!si) si = c[0x100] == 'S' && c[0x101] == 'E' && c[0x102] == 'G' && c[0x103] == 'A' && c[4] == 0 && c[5] == 0 && c[6] == 0x03 && c[7] == 0xF0;
    return si ? 3 : 0;
}
#ifndef EMU_FICHA
static int s32x_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return s32x_carga((struct s32x *)e, rom, tam, region); }
static void s32x_e_reinicia(void *e) { s32x_reinicia((struct s32x *)e); }
static void s32x_e_cuadro(void *e, int dibuja)
{
    struct s32x *s = (struct s32x *)e;
    s->md.vdp.pantalla = dibuja ? s->md.pantalla : 0;
    s32x_cuadro(s);
    s->md.vdp.pantalla = s->md.pantalla;
}
static void s32x_e_salida(void *e, int frec) { s32x_pon_salida((struct s32x *)e, frec); }
static int s32x_e_saca(void *e, int16_t *o, int max) { return s32x_saca((struct s32x *)e, o, max); }
static uint32_t s32x_e_est_tam(void) { return s32x_estado_tam(); }
static uint32_t s32x_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return s32x_estado_guarda((const struct s32x *)e, b, cap); }
static int s32x_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct s32x *s = (struct s32x *)e; int frec = s->md.son.frec_salida;
    int r = s32x_estado_carga(s, b, n);
    if (!r) s32x_pon_salida(s, frec);
    return r;
}
#endif
const struct emu_sis EMU_32X = {
    "32X", "/32x", sizeof(struct s32x), MD_ROM_MAX, 1, 1,
    s32x_reconoce, F(s32x_e_carga), F(s32x_e_reinicia), F(s32x_e_cuadro), F(md_e_imagen), F(md_e_ancho_tv), 4, 3, F(md_e_mandos), F(s32x_e_salida), F(s32x_e_saca), F(md_e_pal),
    F(md_e_titulo), F(md_e_region), F(s32x_e_est_tam), F(s32x_e_est_guarda), F(s32x_e_est_carga), F(md_e_sram), F(md_e_sram_limpia), MD_CTRL, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ================================================================ Atari Lynx (lynx.c) SOMA_712_LYNX */
static int lynx_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam < 64 + 256 || tam > LYNX_ROM_MAX) return 0;
    if (acaba(r, ".lnx")) return (!c || n < 4 || (c[0] == 'L' && c[1] == 'Y' && c[2] == 'N' && c[3] == 'X')) ? 2 : 0;
    if (acaba(r, ".lyx")) return (tam & 0xFF) || tam < 1024 ? 0 : 2;
    return 0;
}
#ifndef EMU_FICHA
static int lynx_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return lynx_carga((struct lynx *)e, rom, tam, ruta); }
static void lynx_e_reinicia(void *e) { lynx_reinicia((struct lynx *)e); }
static void lynx_e_cuadro(void *e, int dibuja) { struct lynx *l = (struct lynx *)e; l->destino = dibuja ? l->pantalla : 0; lynx_cuadro(l); l->destino = l->pantalla; }
static const uint32_t *lynx_e_imagen(void *e, int *w, int *h, int *st) { const uint32_t *p = lynx_imagen((struct lynx *)e, w, h); *st = *w; return p; }
static int lynx_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void lynx_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis; (void)b1;
    struct lynx *l = (struct lynx *)e; uint16_t v = 0;
    int ar = (b0 & EB_ARRIBA) != 0, ab = (b0 & EB_ABAJO) != 0, iz = (b0 & EB_IZQ) != 0, de = (b0 & EB_DCHA) != 0;
    if (l->giro == 1) { int t = ar; ar = iz; iz = ab; ab = de; de = t; }          /* girada a la izquierda: arriba es la derecha del Lynx */
    else if (l->giro == 2) { int t = ar; ar = de; de = ab; ab = iz; iz = t; }
    if (ar && !ab) v |= LX_ARRIBA;
    if (ab && !ar) v |= LX_ABAJO;
    if (iz && !de) v |= LX_IZQ;
    if (de && !iz) v |= LX_DCHA;
    if (b0 & (EB_A | EB_B)) v |= LX_B;                                    /* B (el de dentro): S (o A) */
    if (b0 & EB_C) v |= LX_A;                                             /* A (el de fuera): D */
    if (b0 & (EB_X | EB_L)) v |= LX_OP1;
    if (b0 & (EB_Z | EB_R)) v |= LX_OP2;
    if (b0 & EB_START) v |= LX_PAUSA;
    l->botones = v;
}
static void lynx_e_salida(void *e, int frec) { lynx_pon_salida((struct lynx *)e, frec); }
static int lynx_e_saca(void *e, int16_t *o, int max) { return lynx_saca((struct lynx *)e, o, max); }
static int lynx_e_pal(void *e) { (void)e; return 0; }
static const char *lynx_e_titulo(void *e) { return ((struct lynx *)e)->titulo; }
static const char *lynx_e_region(void *e) { (void)e; return "60 Hz"; }
static uint32_t lynx_e_est_tam(void) { return lynx_estado_tam(); }
static uint32_t lynx_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return lynx_estado_guarda((const struct lynx *)e, b, cap); }
static int lynx_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct lynx *l = (struct lynx *)e; int frec = l->frec;
    int r = lynx_estado_carga(l, b, n);
    if (!r) lynx_pon_salida(l, frec);
    return r;
}
static uint8_t *lynx_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void lynx_e_sram_limpia(void *e) { (void)e; }
#endif
static const char *const LYNX_CTRL[][2] = {
    { "Cruceta", "Flechas" }, { "B (el de dentro)", "S  (o A)" }, { "A (el de fuera)", "D" }, { "Option 1  Option 2", "Q  E" }, { "Pause", "Intro" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const LYNX_MANDO[] = { 0, 0, 0, 0, "B", "A", "B", 0, "Option 1", "Option 2", "Pause", 0, 0 };
const struct emu_sis EMU_LYNX = {
    "Atari Lynx", "/lynx", sizeof(struct lynx), LYNX_ROM_MAX, 0, 0,
    lynx_reconoce, F(lynx_e_carga), F(lynx_e_reinicia), F(lynx_e_cuadro), F(lynx_e_imagen), F(lynx_e_ancho_tv), 0, 0, F(lynx_e_mandos), F(lynx_e_salida), F(lynx_e_saca), F(lynx_e_pal),
    F(lynx_e_titulo), F(lynx_e_region), F(lynx_e_est_tam), F(lynx_e_est_guarda), F(lynx_e_est_carga), F(lynx_e_sram), F(lynx_e_sram_limpia), LYNX_CTRL, 0,
    0, 0, 0, 0, 0, LYNX_MANDO, 0
};

/* ================================================================ Neo Geo Pocket y Pocket Color (ngp.c) SOMA_713_NGP */
static int ngp_cab_ok(const uint8_t *c, uint32_t n)
{
    static const char S[] = "SNK CORPORATION";
    if (!c || n < 0x24) return 1;
    for (int i = 0; i < 15; i++) if (c[13 + i] != (uint8_t)S[i]) return 0;
    return 1;
}
static int ngp_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!acaba(r, ".ngp") || tam < 0x40 || tam > NGP_ROM_MAX) return 0;
    return ngp_cab_ok(c, n) ? 2 : 0;
}
static int ngpc_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!(acaba(r, ".ngc") || acaba(r, ".npc")) || tam < 0x40 || tam > NGP_ROM_MAX) return 0;
    return ngp_cab_ok(c, n) ? 2 : 0;
}
#ifndef EMU_FICHA
static int ngp_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return ngp_carga((struct ngp *)e, rom, tam, ruta); }
static void ngp_e_reinicia(void *e) { ngp_reinicia((struct ngp *)e); }
static void ngp_e_cuadro(void *e, int dibuja) { struct ngp *g = (struct ngp *)e; g->destino = dibuja ? g->pantalla : 0; ngp_cuadro(g); g->destino = g->pantalla; }
static const uint32_t *ngp_e_imagen(void *e, int *w, int *h, int *st) { *w = NGP_ANCHO; *h = NGP_ALTO; *st = NGP_ANCHO; return ((struct ngp *)e)->pantalla; }
static int ngp_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void ngp_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis; (void)b1;
    uint8_t v = 0;
    if ((b0 & EB_ARRIBA) && !(b0 & EB_ABAJO)) v |= NP_ARRIBA;
    if ((b0 & EB_ABAJO) && !(b0 & EB_ARRIBA)) v |= NP_ABAJO;
    if ((b0 & EB_IZQ) && !(b0 & EB_DCHA)) v |= NP_IZQ;
    if ((b0 & EB_DCHA) && !(b0 & EB_IZQ)) v |= NP_DCHA;
    if (b0 & (EB_A | EB_B)) v |= NP_A;                                    /* A: S (o A) */
    if (b0 & EB_C) v |= NP_B;                                             /* B: D */
    if (b0 & (EB_START | EB_MODO)) v |= NP_OPCION;
    ((struct ngp *)e)->mandos = v;
}
static void ngp_e_salida(void *e, int frec) { ngp_pon_salida((struct ngp *)e, frec); }
static int ngp_e_saca(void *e, int16_t *o, int max) { return ngp_saca((struct ngp *)e, o, max); }
static int ngp_e_pal(void *e) { (void)e; return 0; }
static const char *ngp_e_titulo(void *e) { return ((struct ngp *)e)->titulo; }
static const char *ngp_e_region(void *e) { return ((struct ngp *)e)->color ? "Color, 60 Hz" : "Monocromo, 60 Hz"; }
static uint32_t ngp_e_est_tam(void) { return ngp_estado_tam(); }
static uint32_t ngp_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return ngp_estado_guarda((const struct ngp *)e, b, cap); }
static int ngp_e_est_carga(void *e, const uint8_t *b, uint32_t n)
{
    struct ngp *g = (struct ngp *)e; int frec = g->frec;
    int r = ngp_estado_carga(g, b, n);
    if (!r) ngp_pon_salida(g, frec);
    return r;
}
static uint8_t *ngp_e_sram(void *e, uint32_t *tam, int *sucia) { struct ngp *g = (struct ngp *)e; *sucia = g->sram_sucia; return ngp_sram(g, tam); }
static void ngp_e_sram_limpia(void *e) { ((struct ngp *)e)->sram_sucia = 0; }
#endif
static const char *const NGP_CTRL[][2] = {
    { "Palanca", "Flechas" }, { "A", "S  (o A)" }, { "B", "D" }, { "Option", "Intro" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const NGP_MANDO[] = { 0, 0, 0, 0, "A", "B", "A", 0, 0, 0, "Option", 0, 0 };
const struct emu_sis EMU_NGP = {
    "Neo Geo Pocket", "/ngp", sizeof(struct ngp), NGP_ROM_MAX, 0, 0,
    ngp_reconoce, F(ngp_e_carga), F(ngp_e_reinicia), F(ngp_e_cuadro), F(ngp_e_imagen), F(ngp_e_ancho_tv), 0, 0, F(ngp_e_mandos), F(ngp_e_salida), F(ngp_e_saca), F(ngp_e_pal),
    F(ngp_e_titulo), F(ngp_e_region), F(ngp_e_est_tam), F(ngp_e_est_guarda), F(ngp_e_est_carga), F(ngp_e_sram), F(ngp_e_sram_limpia), NGP_CTRL, 0,
    0, 0, 0, 0, 0, NGP_MANDO, 0
};
const struct emu_sis EMU_NGPC = {
    "Neo Geo Pocket Color", "/ngpc", sizeof(struct ngp), NGP_ROM_MAX, 0, 0,
    ngpc_reconoce, F(ngp_e_carga), F(ngp_e_reinicia), F(ngp_e_cuadro), F(ngp_e_imagen), F(ngp_e_ancho_tv), 0, 0, F(ngp_e_mandos), F(ngp_e_salida), F(ngp_e_saca), F(ngp_e_pal),
    F(ngp_e_titulo), F(ngp_e_region), F(ngp_e_est_tam), F(ngp_e_est_guarda), F(ngp_e_est_carga), F(ngp_e_sram), F(ngp_e_sram_limpia), NGP_CTRL, 0,
    0, 0, 0, 0, 0, NGP_MANDO, 0
};

/* ================================================================ Neo Geo CD (ngcd.c) SOMA_715_NEOGEO_CD */
/* llega como contenedor de disco (disco.h): lo arma la aplicacion con el .cue o el .iso; es suyo si en la raiz esta IPL.TXT */
static int ngcd_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!disco_es_ext(r) || tam > NGCD_ROM_MAX || !disco_es_cab(c, n)) return 0;
    return (disco_marcas(c) & DM_IPL) ? 2 : 0;
}
#ifndef EMU_FICHA
static int ngcd_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return ngcd_carga((struct ngcd *)e, rom, tam, region); }
static void ngcd_e_reinicia(void *e) { ngcd_reinicia((struct ngcd *)e); }
static void ngcd_e_cuadro(void *e, int dibuja) { struct ngcd *c = (struct ngcd *)e; c->ng.destino = dibuja ? c->ng.pantalla : 0; ngcd_cuadro(c); }
static const uint32_t *ngcd_e_imagen(void *e, int *w, int *h, int *st) { *w = NG_ANCHO; *h = NG_ALTO; *st = NG_ANCHO; return ((struct ngcd *)e)->ng.pantalla; }
static void ngcd_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis) { ng_e_mandos(&((struct ngcd *)e)->ng, b0, b1, seis); ((struct ngcd *)e)->ng.mvs = 0; }
static void ngcd_e_salida(void *e, int frec) { ngcd_salida((struct ngcd *)e, frec); }
static int ngcd_e_saca(void *e, int16_t *o, int max) { return ngcd_saca((struct ngcd *)e, o, max); }
static const char *ngcd_e_titulo(void *e) { return ((struct ngcd *)e)->titulo; }
static const char *ngcd_e_region(void *e)
{
    static const char *const R[3] = { "Jap\303\263n, 59 Hz", "EE. UU., 59 Hz", "Europa, 59 Hz" };
    return R[((struct ngcd *)e)->pais % 3];
}
static uint32_t ngcd_e_est_tam(void) { return ngcd_estado_tam(); }
static uint32_t ngcd_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return ngcd_estado_guarda((const struct ngcd *)e, b, cap); }
static int ngcd_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return ngcd_estado_carga((struct ngcd *)e, b, n); }
static uint8_t *ngcd_e_sram(void *e, uint32_t *tam, int *sucia) { struct ngcd *c = (struct ngcd *)e; *tam = sizeof c->copia; *sucia = c->copia_sucia; return c->copia; }
static void ngcd_e_sram_limpia(void *e) { ((struct ngcd *)e)->copia_sucia = 0; }
static const char *ngcd_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (!disco_es_cab(rom, tam)) return "No es un disco completo (abre el .cue, con sus .bin al lado, o el .iso).";
    return "No es un disco de Neo Geo CD (falta IPL.TXT) o est\303\241 da\303\261ado.";
}
#endif
static const char *const NGCD_CTRL[][2] = {
    { "Palanca", "Flechas" }, { "A  B  C", "A  S  D" }, { "D", "W  (o Q, E)" }, { "Start", "Intro" }, { "Select", "May\303\272s derecha" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
const struct emu_sis EMU_NGCD = {
    "Neo Geo CD", "/neogeocd", sizeof(struct ngcd), NGCD_ROM_MAX, 0, 1,
    ngcd_reconoce, F(ngcd_e_carga), F(ngcd_e_reinicia), F(ngcd_e_cuadro), F(ngcd_e_imagen), F(ng_e_ancho_tv), 4, 3, F(ngcd_e_mandos), F(ngcd_e_salida), F(ngcd_e_saca), F(ng_e_pal),
    F(ngcd_e_titulo), F(ngcd_e_region), F(ngcd_e_est_tam), F(ngcd_e_est_guarda), F(ngcd_e_est_carga), F(ngcd_e_sram), F(ngcd_e_sram_limpia), NGCD_CTRL, F(ngcd_no_juega),
    0, 0, 1, 0, 0, 0, 0
};

/* ================================================================ Mega-CD (mcd.c) SOMA_716_MEGACD: la Mega Drive con el Mega-CD; la struct md
 * va la primera, asi que la imagen, los mandos, el titulo y la region son los de la Mega Drive */
static int mcd_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (!disco_es_ext(r) || tam > MCD_ROM_MAX || !disco_es_cab(c, n)) return 0;
    const uint8_t *s0 = disco_sector0(c);
    static const char A[] = "SEGADISCSYSTEM", B[] = "SEGABOOTDISC";
    int a = 1, b = 1; for (int i = 0; A[i]; i++) if (s0[i] != (uint8_t)A[i]) a = 0;
    for (int i = 0; B[i]; i++) if (s0[i] != (uint8_t)B[i]) b = 0;
    return a || b ? 2 : 0;
}
#ifndef EMU_FICHA
static int mcd_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return mcd_carga((struct mcd *)e, rom, tam, region); }
static void mcd_e_reinicia(void *e) { mcd_reinicia((struct mcd *)e); }
static void mcd_e_cuadro(void *e, int dibuja)
{
    struct mcd *c = (struct mcd *)e;
    c->md.vdp.pantalla = dibuja ? c->md.pantalla : 0;
    mcd_cuadro(c);
    c->md.vdp.pantalla = c->md.pantalla;
}
static void mcd_e_salida(void *e, int frec) { mcd_salida((struct mcd *)e, frec); }
static int mcd_e_saca(void *e, int16_t *o, int max) { return mcd_saca((struct mcd *)e, o, max); }
static uint32_t mcd_e_est_tam(void) { return mcd_estado_tam(); }
static uint32_t mcd_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return mcd_estado_guarda((const struct mcd *)e, b, cap); }
static int mcd_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return mcd_estado_carga((struct mcd *)e, b, n); }
static uint8_t *mcd_e_sram(void *e, uint32_t *tam, int *sucia) { struct mcd *c = (struct mcd *)e; *tam = sizeof c->bram; *sucia = c->bram_sucia; return c->bram; }
static void mcd_e_sram_limpia(void *e) { ((struct mcd *)e)->bram_sucia = 0; }
static const char *mcd_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (!disco_es_cab(rom, tam)) return "No es un disco completo (abre el .cue, con sus .bin al lado, o el .iso).";
    return "No es un disco de Mega-CD (su sector 0 no empieza por SEGADISCSYSTEM) o est\303\241 da\303\261ado.";
}
#endif
const struct emu_sis EMU_MCD = {
    "Mega-CD", "/megacd", sizeof(struct mcd), MCD_ROM_MAX, 1, 1,
    mcd_reconoce, F(mcd_e_carga), F(mcd_e_reinicia), F(mcd_e_cuadro), F(md_e_imagen), F(md_e_ancho_tv), 4, 3, F(md_e_mandos), F(mcd_e_salida), F(mcd_e_saca), F(md_e_pal),
    F(md_e_titulo), F(md_e_region), F(mcd_e_est_tam), F(mcd_e_est_guarda), F(mcd_e_est_carga), F(mcd_e_sram), F(mcd_e_sram_limpia), MD_CTRL, F(mcd_no_juega),
    0, 0, 1, 0, 0, 0, 0
};

/* ================================================================ SOMA_738_ZIP: las ROM dentro de un .zip (las de cualquier consola) */
const struct emu_sis *emu_por_ext(const char *n)
{
    static const struct { const char *e; const struct emu_sis *s; } T[] = {
        { ".md", &EMU_MD }, { ".gen", &EMU_MD }, { ".bin", &EMU_MD }, { ".smd", &EMU_MD }, { ".68k", &EMU_MD }, { ".sms", &EMU_SMS }, { ".gg", &EMU_GG },
        { ".nes", &EMU_NES }, { ".sfc", &EMU_SNES }, { ".smc", &EMU_SNES }, { ".swc", &EMU_SNES }, { ".fig", &EMU_SNES }, { ".a26", &EMU_A26 },
        { ".sg", &EMU_SG }, { ".sc", &EMU_SG }, { ".col", &EMU_CV }, { ".cv", &EMU_CV }, { ".mx1", &EMU_MSX }, { ".rom", &EMU_MSX }, { ".pce", &EMU_PCE },
        { ".gb", &EMU_GB }, { ".gbc", &EMU_GBC }, { ".cgb", &EMU_GBC }, { ".a78", &EMU_A78 }, { ".ws", &EMU_WS }, { ".wsc", &EMU_WSC }, { ".pc2", &EMU_WSC },
        { ".gba", &EMU_GBA }, { ".agb", &EMU_GBA }, { ".32x", &EMU_32X }, { ".lnx", &EMU_LYNX }, { ".lyx", &EMU_LYNX }, { ".ngp", &EMU_NGP }, { ".ngc", &EMU_NGPC },
        { ".npc", &EMU_NGPC }, { ".dsk", &EMU_CPC }, { ".sna", &EMU_CPC }, { ".prg", &EMU_C64 }, { ".t64", &EMU_C64 }, { ".d64", &EMU_C64 }, { ".crt", &EMU_C64 } };   /* SOMA_736: el CPC; SOMA_744: el C64 */
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (acaba(n, T[i].e)) return T[i].s;
    return 0;
}
static uint32_t zle16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t zle32(const uint8_t *p) { return zle16(p) | zle16(p + 2) << 16; }
int emu_zip_rom(const uint8_t *cola, uint32_t cn, uint64_t total, char *nombre, uint32_t cap, uint32_t *tam, const struct emu_sis **sis, struct ngz_ent *ent)
{
    if (!cola || cn < 22 || total < cn || total > 0xFFFFFFFFull || !cap) return -1;
    uint64_t base = total - cn;                                          /* donde empieza la cola dentro del archivo */
    uint32_t fin = 0; int hay = 0;
    for (uint32_t i = cn - 22; ; i--) {
        if (zle32(cola + i) == 0x06054B50u) { fin = i; hay = 1; break; }
        if (!i || cn - i > 65557u) break;
    }
    if (!hay) return -1;
    uint32_t cuantas = zle16(cola + fin + 10), cd = zle32(cola + fin + 16);
    if (cd < base || cd - base > fin) return -1;                         /* el directorio central no esta en la cola */
    uint32_t p = (uint32_t)(cd - base);
    {   /* SOMA_884_NEOGEO_ZIP: antes de mirar extensiones, un juego de Neo Geo (MAME, FBNeo...) por los nombres de TODOS sus archivos:
         * con programa (p1, ep1, pg1...) y graficos (c1, c2...) es de Neo Geo. Antes solo se miraba el primer archivo del .zip
         * (ngz_parece_juego, con la cabecera): si era otra cosa (un texto, una PAL, "kof98_p1.rom"), la consola salia de la extension
         * de alguno de dentro: .rom -> MSX, .bin -> Mega Drive. */
        int hay_p = 0, hay_c = 0; char primero[200]; primero[0] = 0;
        uint32_t q = p;
        for (uint32_t i = 0; i < cuantas && i < 4096; i++) {
            if (q + 46 > fin || zle32(cola + q) != 0x02014B50u) break;
            uint32_t nl = zle16(cola + q + 28), xl = zle16(cola + q + 30), cl = zle16(cola + q + 32);
            if (q + 46 + nl + xl + cl > fin) break;
            const char *nom = (const char *)cola + q + 46; uint32_t ini = 0;
            for (uint32_t j = 0; j < nl; j++) if (nom[j] == '/' || nom[j] == '\\') ini = j + 1;
            char n2[48]; uint32_t m = 0;
            for (uint32_t j = ini; j < nl && m + 1 < sizeof n2; j++) n2[m++] = (uint8_t)nom[j] < 32 ? '_' : nom[j];
            n2[m] = 0;
            int t = m ? ngz_chip_de(n2, 0) : 0;
            if (t == 'p') { hay_p = 1; if (!primero[0]) { uint32_t k = 0; for (; n2[k] && k + 1 < sizeof primero; k++) primero[k] = n2[k]; primero[k] = 0; } }
            if (t == 'c') hay_c = 1;
            q += 46 + nl + xl + cl;
        }
        if (hay_p && hay_c) {
            uint32_t k = 0; for (; primero[k] && k + 1 < cap; k++) nombre[k] = primero[k];
            nombre[k] = 0;
            if (tam) *tam = (uint32_t)total;                             /* el .zip entero va a la Neo Geo (a trozos) */
            if (sis) *sis = &EMU_NG;
            if (ent) ent->nombre[0] = 0;
            return 0;
        }
    }
    for (uint32_t i = 0; i < cuantas && i < 4096; i++) {
        if (p + 46 > fin || zle32(cola + p) != 0x02014B50u) return -1;
        uint32_t nl = zle16(cola + p + 28), xl = zle16(cola + p + 30), cl = zle16(cola + p + 32);
        if (p + 46 + nl + xl + cl > fin) return -1;
        uint32_t metodo = zle16(cola + p + 10), t = zle32(cola + p + 24), fl = zle16(cola + p + 8);
        const char *nom = (const char *)cola + p + 46; uint32_t ini = 0;
        for (uint32_t j = 0; j < nl; j++) if (nom[j] == '/' || nom[j] == '\\') ini = j + 1;
        char n2[200]; uint32_t m = 0;
        for (uint32_t j = ini; j < nl && m + 1 < sizeof n2; j++) { char c = nom[j]; n2[m++] = (uint8_t)c < 32 ? '_' : c; }
        n2[m] = 0;
        const struct emu_sis *s = m && (metodo == 0 || metodo == 8) && !(fl & 1) && t ? emu_por_ext(n2) : 0;   /* sin cifrar */
        if (s && t <= s->rom_max && !(s == &EMU_MD && t > MD_ROM_MAX)) {
            uint32_t k = 0; for (; n2[k] && k + 1 < cap; k++) nombre[k] = n2[k];
            nombre[k] = 0;
            if (tam) *tam = t;
            if (sis) *sis = s;
            if (ent) { ent->metodo = metodo; ent->crc = zle32(cola + p + 16); ent->comp = zle32(cola + p + 20); ent->tam = t; ent->off = zle32(cola + p + 42); ent->nombre[0] = 0; }
            return 0;
        }
        p += 46 + nl + xl + cl;
    }
    return -1;
}
#ifndef EMU_FICHA
uint8_t *emu_zip_saca(const uint8_t *zip, uint32_t n, uint32_t *tam)
{
    char nom[200]; uint32_t t = 0; const struct emu_sis *s = 0; struct ngz_ent e;
    if (!emu_reserva || emu_zip_rom(zip, n, n, nom, sizeof nom, &t, &s, &e)) return 0;
    uint8_t *o = (uint8_t *)emu_reserva(t ? t : 1);
    if (!o) return 0;
    if (ngz_saca(zip, n, &e, o, t)) { if (emu_libera) emu_libera(o); return 0; }
    *tam = t; return o;
}
#endif
/* ================================================================ Amstrad CPC (cpc.c) SOMA_736_AMSTRAD_CPC: discos .dsk e instantaneas .sna */
static int cpc_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam > CPC_ROM_MAX || !c) return 0;
    {   /* el disco (lo mismo que cpc_es_dsk, aqui: con EMU_FICHA el nucleo no tiene cpc_fdc.c) */
        static const char A[] = "MV - CPC", B[] = "EXTENDED CPC DSK"; int a = n >= 0x100, b = n >= 0x100;
        for (int i = 0; A[i] && a; i++) if (c[i] != (uint8_t)A[i]) a = 0;
        for (int i = 0; B[i] && b; i++) if (c[i] != (uint8_t)B[i]) b = 0;
        if (a || b) return 2; }
    if (n >= 8 && c[0] == 'M' && c[1] == 'V' && c[2] == ' ' && c[3] == '-' && c[4] == ' ' && c[5] == 'S' && c[6] == 'N' && c[7] == 'A') return 2;
    return acaba(r, ".dsk") || acaba(r, ".sna") ? 1 : 0;
}
#ifndef EMU_FICHA
static int cpc_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *pt, int region, const char *ruta)
{
    (void)region;
    struct cpc *c = (struct cpc *)e;
    const uint8_t *sis = pz[0]; uint32_t st = pt[0];
    if (sis && st >= 16384 && st < 32768 && pz[2] && pt[2] >= 16384) {   /* el sistema y el BASIC por separado */
        static uint8_t junto[32768];
        for (uint32_t i = 0; i < 16384; i++) { junto[i] = sis[i]; junto[16384 + i] = pz[2][i]; }
        sis = junto; st = 32768;
    }
    return cpc_carga(c, rom, tam, sis, st, pz[1], pt[1], ruta);
}
static int cpc_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return cpc_carga((struct cpc *)e, rom, tam, 0, 0, 0, 0, ruta); }
static void cpc_e_reinicia(void *e) { cpc_reinicia((struct cpc *)e); }
static void cpc_e_cuadro(void *e, int dibuja) { struct cpc *c = (struct cpc *)e; c->destino = dibuja ? c->pantalla : 0; cpc_cuadro(c); }
static const uint32_t *cpc_e_imagen(void *e, int *w, int *h, int *st) { *w = CPC_ANCHO; *h = CPC_ALTO; *st = CPC_ANCHO; return ((struct cpc *)e)->pantalla; }
static int cpc_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void cpc_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct cpc *c = (struct cpc *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);            /* arriba, abajo, izquierda y derecha: los mismos bits */
        if (b & (EB_B | EB_A)) v |= CPC_F1;
        if (b & (EB_C | EB_X)) v |= CPC_F2;
        c->joy[j] = v;
    }
}
static void cpc_e_teclado(void *e, const uint8_t *p) { cpc_teclas_pc((struct cpc *)e, p); }
static void cpc_e_salida(void *e, int frec) { cpc_pon_salida((struct cpc *)e, frec); }
static int cpc_e_saca(void *e, int16_t *o, int max) { return cpc_saca((struct cpc *)e, o, max); }
static int cpc_e_pal(void *e) { (void)e; return 1; }
static const char *cpc_e_titulo(void *e) { return ((struct cpc *)e)->titulo; }
static const char *cpc_e_region(void *e) { return ((struct cpc *)e)->tipo == CPC_SNA ? "CPC 6128, 50 Hz  \302\267  instant\303\241nea" : "CPC 6128, 50 Hz  \302\267  disco"; }
static uint32_t cpc_e_est_tam(void) { return cpc_estado_tam(); }
static uint32_t cpc_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return cpc_estado_guarda((const struct cpc *)e, b, cap); }
static int cpc_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return cpc_estado_carga((struct cpc *)e, b, n); }
static uint8_t *cpc_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void cpc_e_sram_limpia(void *e) { (void)e; }
static const char *cpc_no_juega(const uint8_t *rom, uint32_t tam)
{
    if (!cpc_es_dsk(rom, tam) && !cpc_es_sna(rom, tam)) return "No parece un disco (.dsk) ni una instant\303\241nea (.sna) del Amstrad CPC.";
    return "Falta la ROM del Amstrad CPC: copia cpc6128.rom (32 KB) y, para los discos, amsdos.rom (16 KB) en la carpeta roms/bios. "
           "Amstrad permite repartirlas con los emuladores: las traen, por ejemplo, CPCemu o Caprice32.";
}
#endif
static const char *const CPC_CTRL[][2] = {
    { "Joystick", "Flechas (o el mando)" }, { "Disparo 1 / 2", "S (o A) / D" }, { "El teclado del CPC", "El del PC (letras, cifras, espacio, Intro, May\303\272s, Ctrl, Bloq May\303\272s)" },
    { "ESC / TAB / COPY / CLR del CPC", "F9 / F10 / F11 (o Alt) / Supr" }, { "f0-f9 del CPC", "El teclado num\303\251rico" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const CPC_MANDO[] = { 0, 0, 0, 0, "Disparo 1", "Disparo 2", "Disparo 1", 0, 0, 0, 0, 0, 0 };
static const char *const CPC_PIEZAS[] = { "cpc6128.rom|CPC6128.ROM|6128.rom|cpc664.rom|cpc464.rom|CPC464.ROM|464.rom|os6128.rom|OS6128.ROM|bios.rom",
                                          "amsdos.rom|AMSDOS.ROM|amsdos_0.5.rom", "basic1-1.rom|basic11.rom|BASIC11.ROM|basic6128.rom", 0 };
const struct emu_sis EMU_CPC = {
    "Amstrad CPC", "/cpc", sizeof(struct cpc), CPC_ROM_MAX, 0, 0,
    cpc_reconoce, F(cpc_e_carga), F(cpc_e_reinicia), F(cpc_e_cuadro), F(cpc_e_imagen), F(cpc_e_ancho_tv), 4, 3, F(cpc_e_mandos), F(cpc_e_salida), F(cpc_e_saca), F(cpc_e_pal),
    F(cpc_e_titulo), F(cpc_e_region), F(cpc_e_est_tam), F(cpc_e_est_guarda), F(cpc_e_est_carga), F(cpc_e_sram), F(cpc_e_sram_limpia), CPC_CTRL, F(cpc_no_juega),
    0, 0, 1, CPC_PIEZAS, F(cpc_e_carga_piezas), CPC_MANDO, F(cpc_e_teclado)
};

/* ================================================================ Commodore 64 (c64.c) SOMA_744_COMMODORE64: .prg, .t64, .d64 y .crt */
static int c64_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (tam > C64_ROM_MAX || !c) return 0;
    {   static const char A[] = "C64 CARTRIDGE"; int a = n >= 16;       /* (aqui, sin c64.c: con EMU_FICHA el nucleo no lo tiene) */
        for (int i = 0; A[i] && a; i++) if (c[i] != (uint8_t)A[i]) a = 0;
        if (a) return 2; }
    if (n >= 4 && c[0] == 'C' && c[1] == '6' && c[2] == '4' && (c[3] == ' ' || c[3] == 'S') && acaba(r, ".t64")) return 2;
    if (acaba(r, ".d64") && (tam == 174848 || tam == 175531 || tam == 196608 || tam == 197376)) return 2;
    if (acaba(r, ".prg") && tam >= 3 && tam <= 65538) return 1;
    return 0;
}
#ifndef EMU_FICHA
static int c64_e_carga_piezas(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *pt, int region, const char *ruta)
{
    (void)region;
    const uint8_t *k = pz[0] && pt[0] >= 8192 ? pz[0] + (pt[0] - 8192) : 0;   /* (un kernal de 16 KB trae el BASIC delante) */
    const uint8_t *b = pz[1] && pt[1] >= 8192 ? pz[1] : (pz[0] && pt[0] >= 16384 ? pz[0] : 0);
    const uint8_t *c = pz[2] && pt[2] >= 4096 ? pz[2] : 0;
    return c64_carga((struct c64 *)e, rom, tam, k, b, c, ruta);
}
static int c64_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)region; return c64_carga((struct c64 *)e, rom, tam, 0, 0, 0, ruta); }
static void c64_e_reinicia(void *e) { struct c64 *m = (struct c64 *)e; c64_reinicia(m); m->run_tras_load = 0; }
static void c64_e_cuadro(void *e, int dibuja) { struct c64 *m = (struct c64 *)e; m->destino = dibuja ? m->pantalla : 0; c64_cuadro(m); }
static const uint32_t *c64_e_imagen(void *e, int *w, int *h, int *st) { *w = C64_ANCHO; *h = C64_ALTO; *st = C64_ANCHO; return ((struct c64 *)e)->pantalla; }
static int c64_e_ancho_tv(void *e, int w) { (void)e; return w; }
static void c64_e_mandos(void *e, uint32_t b0, uint32_t b1, int seis)
{
    (void)seis;
    struct c64 *m = (struct c64 *)e;
    for (int j = 0; j < 2; j++) {
        uint32_t b = j ? b1 : b0; uint8_t v = (uint8_t)(b & 15);          /* arriba, abajo, izquierda y derecha: los mismos bits */
        if (b & (EB_A | EB_B | EB_C | EB_X)) v |= C64_FUEGO;
        m->pad[j] = v;
    }
}
static void c64_e_teclado(void *e, const uint8_t *p) { c64_teclas_pc((struct c64 *)e, p); }
static void c64_e_salida(void *e, int frec) { c64_pon_salida((struct c64 *)e, frec); }
static int c64_e_saca(void *e, int16_t *o, int max) { return c64_saca((struct c64 *)e, o, max); }
static int c64_e_pal(void *e) { (void)e; return 1; }
static const char *c64_e_titulo(void *e) { return ((struct c64 *)e)->titulo; }
static const char *c64_e_region(void *e)
{
    static const char *const T[] = { "Commodore 64, PAL", "Commodore 64, PAL  \302\267  programa", "Commodore 64, PAL  \302\267  cinta (.t64)", "Commodore 64, PAL  \302\267  disco", "Commodore 64, PAL  \302\267  cartucho" };
    int t = ((struct c64 *)e)->tipo; return T[t >= 0 && t <= 4 ? t : 0];
}
static uint32_t c64_e_est_tam(void) { return c64_estado_tam(); }
static uint32_t c64_e_est_guarda(void *e, uint8_t *b, uint32_t cap) { return c64_estado_guarda((const struct c64 *)e, b, cap); }
static int c64_e_est_carga(void *e, const uint8_t *b, uint32_t n) { return c64_estado_carga((struct c64 *)e, b, n); }
static uint8_t *c64_e_sram(void *e, uint32_t *tam, int *sucia) { (void)e; *tam = 0; *sucia = 0; return 0; }
static void c64_e_sram_limpia(void *e) { (void)e; }
static const char *c64_no_juega(const uint8_t *rom, uint32_t tam)
{
    (void)rom; (void)tam;
    return "Falta la ROM del Commodore 64: copia kernal, basic y chargen (los de VICE: kernal-901227-03.bin, basic-901226-01.bin y "
           "chargen-901225-01.bin) en la carpeta roms/bios.";
}
#endif
static const char *const C64_CTRL[][2] = {
    { "Joystick (puerto 2, o el 1 si el juego solo mira ese)", "Flechas (o el mando)" }, { "Disparo", "S, D, A o W" },
    { "El teclado del C64", "El del PC (letras, cifras, espacio, Intro, May\303\272s, Ctrl; Alt es la tecla C=)" },
    { "F1 / F3 / F5 / F7 del C64", "F1 / F2 / F3 / F4" }, { "RUN/STOP / RESTORE", "F9 / F10" }, { "CLR/HOME / INST/DEL", "Inicio / Retroceso" },
    { "Pausa", "Esc" }, { "Reiniciar", "Tab" }, { "Guardar partida", "F5" }, { "Cargar partida", "F8" }, { "Ranura anterior / siguiente", "F6 / F7" }, { 0, 0 } };
static const char *const C64_MANDO[] = { 0, 0, 0, 0, "Disparo", "Disparo", "Disparo", "Disparo", 0, 0, 0, 0, 0 };
static const char *const C64_PIEZAS[] = { "kernal-901227-03.bin|kernal.901227-03.bin|901227-03.bin|kernal|kernal.rom|KERNAL.ROM|kernal.bin|bios.rom",
                                          "basic-901226-01.bin|basic.901226-01.bin|901226-01.bin|basic|basic.rom|BASIC.ROM|basic.bin",
                                          "chargen-901225-01.bin|characters.901225-01.bin|901225-01.bin|chargen|chargen.rom|CHARGEN.ROM|chargen.bin", 0 };
const struct emu_sis EMU_C64 = {
    "Commodore 64", "/c64", sizeof(struct c64), C64_ROM_MAX, 0, 0,
    c64_reconoce, F(c64_e_carga), F(c64_e_reinicia), F(c64_e_cuadro), F(c64_e_imagen), F(c64_e_ancho_tv), 4, 3, F(c64_e_mandos), F(c64_e_salida), F(c64_e_saca), F(c64_e_pal),
    F(c64_e_titulo), F(c64_e_region), F(c64_e_est_tam), F(c64_e_est_guarda), F(c64_e_est_carga), F(c64_e_sram), F(c64_e_sram_limpia), C64_CTRL, F(c64_no_juega),
    0, 0, 1, C64_PIEZAS, F(c64_e_carga_piezas), C64_MANDO, F(c64_e_teclado)
};

const struct emu_sis *const EMU_SISTEMAS[] = { &EMU_MD, &EMU_SMS, &EMU_GG, &EMU_NES, &EMU_SNES, &EMU_A26, &EMU_NG, &EMU_SG, &EMU_CV, &EMU_MSX, &EMU_PCE, &EMU_GB, &EMU_GBC, &EMU_A78, &EMU_WS, &EMU_WSC, &EMU_GBA, &EMU_32X, &EMU_LYNX, &EMU_NGP, &EMU_NGPC, &EMU_NGCD, &EMU_MCD, &EMU_CPC, &EMU_C64, 0 };   /* SOMA_690_ATARI2600, SOMA_692_NEOGEO */
const struct emu_sis *emu_detecta(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam)
{
    const struct emu_sis *mejor = 0; int pm = 0;
    for (int i = 0; EMU_SISTEMAS[i]; i++) { int p = EMU_SISTEMAS[i]->reconoce(ruta, cab, n, tam); if (p > pm) { pm = p; mejor = EMU_SISTEMAS[i]; } }
    return mejor;
}
int emu_es_rom(const char *n)
{
    static const char *const E[] = { ".md", ".bin", ".gen", ".smd", ".68k", ".sgd", ".sms", ".gg", ".nes", ".sfc", ".smc", ".swc", ".fig", ".a26", ".neo", ".zip", ".sg", ".sc", ".col", ".cv", ".mx1", ".rom", ".pce", ".gb", ".gbc", ".cgb", ".a78", ".ws", ".wsc", ".pc2", ".gba", ".agb", ".32x", ".lnx", ".lyx", ".ngp", ".ngc", ".npc", ".cue", ".iso", ".py", ".dsk", ".sna", ".prg", ".t64", ".d64", ".crt", 0 };   /* SOMA_723: .py, los juegos en Python (si importan megadrive) */
    for (int i = 0; E[i]; i++) if (acaba(n, E[i])) return 1;
    return 0;
}
const char *emu_extensiones(void) { return ".md, .bin, .gen, .smd, .sms, .gg, .sg, .col, .rom (MSX), .pce, .gb, .gbc, .a78, .ws, .wsc, .gba, .32x, .lnx, .ngp, .ngc, .cue o .iso (Neo Geo CD y Mega-CD), .nes, .sfc, .smc, .a26, .neo o .zip de Neo Geo, .dsk y .sna (Amstrad CPC), .prg, .t64, .d64 y .crt (Commodore 64), y .py (tus juegos en Python para la Mega Drive)"; }
