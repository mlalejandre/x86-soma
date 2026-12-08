/* SOMA_378_MASTER_SYSTEM: ver emu_sis.h. Aqui estan las consolas que sabe jugar la aplicacion Consolas. */
#include "emu_sis.h"
#include "md_core.h"
#include "sms.h"
#include "nes.h"
#include "snes.h"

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
static int md_reconoce(const char *r, const uint8_t *c, uint32_t n, uint32_t tam)
{
    int ext = acaba(r, ".md") || acaba(r, ".bin") || acaba(r, ".gen") || acaba(r, ".smd") || acaba(r, ".68k") || acaba(r, ".sgd");
    if (!ext) return 0;
    if (c && n >= 0x105 && md_cabecera_ok(c, n, tam)) return 2;
    if (acaba(r, ".md") || acaba(r, ".bin")) return 0;      /* .md tambien es Markdown y .bin es cualquier cosa: manda la cabecera */
    return 1;
}
#ifndef EMU_FICHA
static int md_e_carga(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta) { (void)ruta; return md_carga((struct md *)e, rom, tam, region); }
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
    F(md_e_titulo), F(md_e_region), F(md_e_est_tam), F(md_e_est_guarda), F(md_e_est_carga), F(md_e_sram), F(md_e_sram_limpia), MD_CTRL, 0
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
    F(sms_e_titulo), F(sms_e_region), F(sms_e_est_tam), F(sms_e_est_guarda), F(sms_e_est_carga), F(sms_e_sram), F(sms_e_sram_limpia), SMS_CTRL, 0
};
const struct emu_sis EMU_GG = {
    "Game Gear", "/gg", sizeof(struct sms), SMS_ROM_MAX + 512, 0, 1,
    gg_reconoce, F(gg_e_carga), F(sms_e_reinicia), F(sms_e_cuadro), F(sms_e_imagen), F(sms_e_ancho_tv), 0, 0, F(sms_e_mandos), F(sms_e_salida), F(sms_e_saca), F(sms_e_pal),
    F(sms_e_titulo), F(sms_e_region), F(sms_e_est_tam), F(sms_e_est_guarda), F(sms_e_est_carga), F(sms_e_sram), F(sms_e_sram_limpia), GG_CTRL, 0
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
    F(nes_e_titulo), F(nes_e_region), F(nes_e_est_tam), F(nes_e_est_guarda), F(nes_e_est_carga), F(nes_e_sram), F(nes_e_sram_limpia), NES_CTRL, 0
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
    F(snes_e_titulo), F(snes_e_region), F(snes_e_est_tam), F(snes_e_est_guarda), F(snes_e_est_carga), F(snes_e_sram), F(snes_e_sram_limpia), SNES_CTRL, F(snes_no_juega)
};

/* ================================================================ la lista */
const struct emu_sis *const EMU_SISTEMAS[] = { &EMU_MD, &EMU_SMS, &EMU_GG, &EMU_NES, &EMU_SNES, 0 };
const struct emu_sis *emu_detecta(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam)
{
    const struct emu_sis *mejor = 0; int pm = 0;
    for (int i = 0; EMU_SISTEMAS[i]; i++) { int p = EMU_SISTEMAS[i]->reconoce(ruta, cab, n, tam); if (p > pm) { pm = p; mejor = EMU_SISTEMAS[i]; } }
    return mejor;
}
int emu_es_rom(const char *n)
{
    static const char *const E[] = { ".md", ".bin", ".gen", ".smd", ".68k", ".sgd", ".sms", ".gg", ".nes", ".sfc", ".smc", ".swc", ".fig", 0 };
    for (int i = 0; E[i]; i++) if (acaba(n, E[i])) return 1;
    return 0;
}
const char *emu_extensiones(void) { return ".md, .bin, .gen, .smd, .sms, .gg, .nes, .sfc o .smc"; }
