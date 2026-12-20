/* SOMA_711_32X: el SH-2 (el programa de tests/s32x_cpu_711.py contra el mismo C en el anfitrion; instrucciones sueltas: MAC con
 * saturacion, DIV0S, ADDV/SUBV, NEGC, TAS, ranuras de retardo, TRAPA/RTE, interrupciones; lo de dentro del chip: DIVU, DMA de
 * memoria a memoria, FRT, el perro guardian, el puerto serie entre los dos SH-2) y el 32X entero con el cartucho de prueba de
 * tests/s32x_rom_711.py (arranque con la BIOS propia, el VDP mezclado con la Mega Drive, el relleno, la sobreescritura, el cambio de
 * banco, la cola DREQ, las interrupciones V, CMD, PWM y del perro guardian, el sonido PWM, los bancos de la 68000, el mando y las
 * partidas guardadas).
 *   test_32x_711 prueba.32x cpu.bin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>                                                 /* SOMA_917: offsetof */
#include "s32x.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }
uint32_t prueba(uint32_t *sal);                                        /* tests/gba_cpu_710_prog.c, en el anfitrion */

static int checks, fails;
static uint32_t g_hash, g_esperado[64];                                /* prueba() en el anfitrion (una vez: lleva su semilla) */
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

/* ---------------------------------------------------------------- un SH-2 suelto con 256 KB de RAM en 0x06000000 */
static uint8_t RAM[0x40000];
static int g_bus;
static uint8_t b8(void *x, uint32_t a) { (void)x; (void)a; g_bus++; return 0; }
static uint16_t b16(void *x, uint32_t a) { (void)x; (void)a; g_bus++; return 0; }
static uint32_t b32(void *x, uint32_t a) { (void)x; (void)a; g_bus++; return 0; }
static void w8(void *x, uint32_t a, uint8_t v) { (void)x; (void)a; (void)v; g_bus++; }
static void w16(void *x, uint32_t a, uint16_t v) { (void)x; (void)a; (void)v; g_bus++; }
static void w32(void *x, uint32_t a, uint32_t v) { (void)x; (void)a; (void)v; g_bus++; }
static void suelto(struct sh2 *c, uint8_t *ram)
{
    memset(c, 0, sizeof *c);
    c->lee8 = b8; c->lee16 = b16; c->lee32 = b32; c->esc8 = w8; c->esc16 = w16; c->esc32 = w32;
    c->zona[0].ini = 0x06000000; c->zona[0].mascara = 0x3FFFF; c->zona[0].p = ram; c->zona[0].escribible = 1;
    sh2_reinicia(c);
    c->pc = 0x06000000; c->r[15] = 0x06040000; c->sr = 0xF0;
}
static uint32_t rd32(const uint8_t *m, uint32_t o) { return (uint32_t)m[o] << 24 | (uint32_t)m[o + 1] << 16 | (uint32_t)m[o + 2] << 8 | m[o + 3]; }
static void wr32(uint8_t *m, uint32_t o, uint32_t v) { m[o] = (uint8_t)(v >> 24); m[o + 1] = (uint8_t)(v >> 16); m[o + 2] = (uint8_t)(v >> 8); m[o + 3] = (uint8_t)v; }
/* pone las instrucciones en 0x06000000 seguidas de SLEEP y corre hasta el SLEEP */
static void corre(struct sh2 *c, const uint16_t *op, int n)
{
    for (int i = 0; i < n; i++) { RAM[i * 2] = (uint8_t)(op[i] >> 8); RAM[i * 2 + 1] = (uint8_t)op[i]; }
    RAM[n * 2] = 0x00; RAM[n * 2 + 1] = 0x1B;
    for (int k = 0; k < 10000 && !c->dormido; k++) sh2_paso(c);
}

static void prueba_cpu(const char *bin)
{
    uint32_t h = g_hash; const uint32_t *esperado = g_esperado;
    FILE *f = fopen(bin, "rb"); if (!f) { CK(0, "abrir el programa del SH-2"); return; }
    memset(RAM, 0, sizeof RAM); size_t n = fread(RAM, 1, sizeof RAM, f); fclose(f);
    CK(n > 1000, "el programa del SH-2");
    static struct sh2 c; suelto(&c, RAM); g_bus = 0;
    for (long i = 0; i < 5000000 && !rd32(RAM, 0x31000); i++) sh2_paso(&c);
    CK(rd32(RAM, 0x31000) == h, "el SH-2 da lo mismo que el anfitrion (division con DIV1, desplazamientos por TRAPA, MUL, DMULS...)");
    int bien = 0; for (int i = 0; i < 49; i++) bien += rd32(RAM, 0x30000 + (uint32_t)i * 4) == esperado[i];
    CK(bien == 49, "los 49 valores intermedios");
    CK(g_bus == 0, "no pasa por el bus: todo en la zona de la RAM");
}

static void prueba_instrucciones(void)
{
    static struct sh2 c;
    /* MAC.L sin y con saturacion */
    memset(RAM, 0, sizeof RAM); wr32(RAM, 0x100, 0x7FFFFFFF); wr32(RAM, 0x104, 0x7FFFFFFF);
    suelto(&c, RAM); c.r[4] = 0x06000100; c.r[5] = 0x06000104;
    { static const uint16_t p[] = { 0x0028, 0x054F }; corre(&c, p, 2); }
    CK(c.mach == 0x3FFFFFFF && c.macl == 1 && c.r[4] == 0x06000104 && c.r[5] == 0x06000108, "MAC.L");
    suelto(&c, RAM); c.r[4] = 0x06000100; c.r[5] = 0x06000104; c.r[0] = 2;
    { static const uint16_t p[] = { 0x400E, 0x0028, 0x054F }; corre(&c, p, 3); }      /* LDC R0,SR (S); CLRMAC; MAC.L */
    CK(c.mach == 0x00007FFF && c.macl == 0xFFFFFFFF, "MAC.L con saturacion a 48 bits");
    /* MAC.W con saturacion: 32 bits y MACH a 1 */
    RAM[0x100] = 0x7F; RAM[0x101] = 0xFF; RAM[0x102] = 0x7F; RAM[0x103] = 0xFF;
    suelto(&c, RAM); c.r[4] = 0x06000100; c.r[5] = 0x06000102; c.r[0] = 2;
    { static const uint16_t p[] = { 0x400E, 0x0028, 0x454F }; corre(&c, p, 3); }
    CK(c.macl == 0x3FFF0001 && c.r[4] == 0x06000102 && c.r[5] == 0x06000104, "MAC.W");
    /* DIV0S: Q del dividendo, M del divisor, T = Q ^ M */
    suelto(&c, RAM); c.r[1] = 0xFFFFFFFB; c.r[0] = 3;
    { static const uint16_t p[] = { 0x2107 }; corre(&c, p, 1); }
    CK((c.sr & 0x301) == 0x101, "DIV0S");
    /* ADDV y SUBV */
    suelto(&c, RAM); c.r[1] = 0x7FFFFFFF; c.r[2] = 1;
    { static const uint16_t p[] = { 0x312F }; corre(&c, p, 1); }
    CK(c.r[1] == 0x80000000 && (c.sr & 1), "ADDV desborda");
    suelto(&c, RAM); c.r[1] = 0x80000000; c.r[2] = 1;
    { static const uint16_t p[] = { 0x312B }; corre(&c, p, 1); }
    CK(c.r[1] == 0x7FFFFFFF && (c.sr & 1), "SUBV desborda");
    /* NEGC con T: 0 - 0 - 1 */
    suelto(&c, RAM); c.r[2] = 0;
    { static const uint16_t p[] = { 0x0018, 0x612A }; corre(&c, p, 2); }
    CK(c.r[1] == 0xFFFFFFFF && (c.sr & 1), "NEGC");
    /* TAS.B */
    memset(RAM + 0x200, 0, 4); suelto(&c, RAM); c.r[3] = 0x06000200;
    { static const uint16_t p[] = { 0x431B }; corre(&c, p, 1); }
    CK(RAM[0x200] == 0x80 && (c.sr & 1), "TAS.B");
    /* XTRCT, SWAP.W, CMP/STR */
    suelto(&c, RAM); c.r[1] = 0x11223344; c.r[2] = 0xAABBCCDD; c.r[3] = 0x12345678; c.r[4] = 0x99999978;
    { static const uint16_t p[] = { 0x212D, 0x6529, 0x234C }; corre(&c, p, 3); }
    CK(c.r[1] == 0xCCDD1122 && c.r[5] == 0xCCDDAABB && (c.sr & 1), "XTRCT, SWAP.W y CMP/STR");
    /* ranura de retardo: BRA con ADD en la ranura; BT/S */
    suelto(&c, RAM); c.r[1] = 0;
    { static const uint16_t p[] = { 0xA001, 0x7101, 0x7110, 0x7120, 0x0018, 0x8D01, 0x7102, 0x7140 }; corre(&c, p, 8); }
    CK(c.r[1] == 0x23, "BRA y BT/S ejecutan su ranura (y saltan)");
    /* TRAPA y RTE: el vector 40 en la tabla del VBR */
    memset(RAM, 0, 0x400); suelto(&c, RAM); c.vbr = 0x06000300; wr32(RAM, 0x300 + 40 * 4, 0x06000080);
    { static const uint16_t h[] = { 0xE207, 0x002B, 0x0009 }; for (int i = 0; i < 3; i++) { RAM[0x80 + i * 2] = (uint8_t)(h[i] >> 8); RAM[0x81 + i * 2] = (uint8_t)h[i]; } }
    { static const uint16_t p[] = { 0xC328, 0x7301 }; corre(&c, p, 2); }
    CK(c.r[2] == 7 && c.r[3] == 1 && c.r[15] == 0x06040000, "TRAPA y RTE");
    /* interrupciones: el nivel tiene que pasar la mascara */
    memset(RAM, 0, 0x400); suelto(&c, RAM); c.vbr = 0x06000300; wr32(RAM, 0x300 + 70 * 4, 0x06000080);
    { static const uint16_t h[] = { 0xE409, 0x002B, 0x0009 }; for (int i = 0; i < 3; i++) { RAM[0x80 + i * 2] = (uint8_t)(h[i] >> 8); RAM[0x81 + i * 2] = (uint8_t)h[i]; } }
    c.sr = 0xC0; sh2_pon_irl(&c, 12);
    { static const uint16_t p[] = { 0x0009, 0x0009 }; corre(&c, p, 2); }
    CK(c.r[4] == 0, "con la mascara en 12 no entra el nivel 12");
    suelto(&c, RAM); c.vbr = 0x06000300; c.sr = 0xB0; sh2_pon_irl(&c, 12); c.r[4] = 0;
    sh2_paso(&c); sh2_pon_irl(&c, 0);
    CK(c.pc == 0x06000080 && (c.sr & 0xF0) == 0xC0, "con la mascara en 11 entra (vector 70) y sube la mascara");
    sh2_paso(&c); sh2_paso(&c);
    CK(c.r[4] == 9 && c.pc == 0x06000000 && (c.sr & 0xF0) == 0xB0, "y RTE vuelve");
}

static void prueba_chip(void)
{
    static struct sh2 c;
    /* DIVU: dividir por cero desborda */
    suelto(&c, RAM);
    sh2_esc32(&c, 0xFFFFFF00, 0); sh2_esc32(&c, 0xFFFFFF04, 5);
    CK(sh2_lee32(&c, 0xFFFFFF08) & 1, "DIVU: dividir por cero pone OVF");
    sh2_esc32(&c, 0xFFFFFF00, (uint32_t)-3); sh2_esc32(&c, 0xFFFFFF04, 100);
    CK(sh2_lee32(&c, 0xFFFFFF04) == (uint32_t)-33 && sh2_lee32(&c, 0xFFFFFF10) == 1 && sh2_lee32(&c, 0xFFFFFF24) == (uint32_t)-33, "DIVU 32/32 con signo (y su espejo)");
    /* DMA de memoria a memoria, por peticion propia, con interrupcion */
    memset(RAM, 0, sizeof RAM); for (int i = 0; i < 64; i++) RAM[0x1000 + i] = (uint8_t)(i * 3);
    suelto(&c, RAM);
    sh2_esc32(&c, 0xFFFFFF80, 0x06001000); sh2_esc32(&c, 0xFFFFFF84, 0x06002000); sh2_esc32(&c, 0xFFFFFF88, 16);
    sh2_esc32(&c, 0xFFFFFFA0, 0x48); c.oc[0xE2] = 0x05;                              /* IPRA: DMAC nivel 5 */
    sh2_esc32(&c, 0xFFFFFFB0, 1);
    sh2_esc32(&c, 0xFFFFFF8C, 0x5A00 | 0x0200 | 0x04 | 1);                          /* destino +, origen +, largos, AR, IE, DE */
    CK(!memcmp(RAM + 0x2000, RAM + 0x1000, 64) && (sh2_lee32(&c, 0xFFFFFF8C) & 2) && sh2_lee32(&c, 0xFFFFFF88) == 0, "DMA: 16 largos, TE y TCR a 0");
    CK(c.oc_nivel == 5 && c.oc_vec == 0x48, "DMA: pide su interrupcion");
    sh2_esc32(&c, 0xFFFFFF8C, 0x5A00 | 0x0200 | 0x04);
    CK(c.oc_nivel == 0, "DMA: borrar TE la quita");
    /* FRT: compara con OCRA */
    suelto(&c, RAM);
    sh2_esc32(&c, 0xFFFFFE10, 0x08000000);                                          /* TIER: OCIAE */
    c.oc[0x66] = 0x00; c.oc[0x67] = 0x55; c.oc[0x60] = 0x07; c.oc[0x61] = 0x00;     /* VCRC: OCI 0x55; IPRB: FRT nivel 7 */
    /* OCRA por bytes (alto y bajo) */
    sh2_esc32(&c, 0xFFFFFE14, 0x001000E0);                                          /* OCRA = 0x10 (OCRH y OCRL), TCR 0 (/8), TOCR */
    c.t += 8 * 0x20; sh2_paso(&c);
    CK((c.oc[0x11] & 8) && c.oc_nivel == 7 && c.oc_vec == 0x55, "FRT: la comparacion con OCRA y su interrupcion");
    /* el perro guardian como temporizador */
    suelto(&c, RAM);
    c.oc[0xE4] = 0x60; c.oc[0xE2] = 0x00; c.oc[0xE3] = 0x30;                       /* VCRWDT 0x60; IPRA: WDT nivel 3 */
    c.t = 0; c.wdt_t = 0;
    sh2_esc32(&c, 0xFFFFFE80, 0xA5200000);   /* palabra alta: WTCSR = 0x20 (intervalo, /2); la baja (RSTCSR) no hace nada */
    c.t += 600; sh2_paso(&c);
    CK((c.wtcsr & 0x80) && c.oc_nivel == 3 && c.oc_vec == 0x60, "WDT: desborda y pide su interrupcion");
    /* el puerto serie entre los dos SH-2 */
    static struct sh2 d; static uint8_t ram2[0x40000];
    suelto(&c, RAM); suelto(&d, ram2); c.otro = &d; d.otro = &c;
    sh2_esc32(&d, 0xFFFFFE00, 0x00005000);                                          /* SCR: RE y RIE */
    sh2_esc32(&d, 0xFFFFFE60, 0x90000044);                                          /* IPRB: SCI nivel 9; VCRA: RXI 0x44 */
    sh2_esc32(&c, 0xFFFFFE00, 0x0000205A);                                          /* SMR, BRR, SCR (TE), TDR = 0x5A */
    sh2_esc32(&c, 0xFFFFFE04, 0x04000000);                                          /* SSR: TDRE a 0: envia */
    CK(d.rdr == 0x5A && (d.ssr & 0x40) && d.oc_nivel == 9 && d.oc_vec == 0x44, "SCI: el byte llega al otro SH-2 con su interrupcion");
    CK((c.ssr & 0x84) == 0x84, "SCI: TDRE y TEND otra vez a 1");
}

/* ---------------------------------------------------------------- el 32X con el cartucho de prueba */
static struct s32x S;
static uint8_t ROM[MD_ROM_MAX];
static uint32_t rres(int i) { return rd32(S.sdram, 0x3E000 + (uint32_t)i * 4); }
static uint32_t px(int x, int y) { return S.md.pantalla[y * VDP_ANCHO + x] & 0xFFFFFF; }
static uint32_t hash_pantalla(void) { uint32_t h = 2166136261u; for (int i = 0; i < VDP_ANCHO * 224; i++) { h ^= S.md.pantalla[i]; h *= 16777619u; } return h; }
static int16_t AUD[8192];

static void prueba_32x(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(ROM, 1, sizeof ROM, f); fclose(f);
    CK(s32x_es_rom(ROM, n), "la cabecera dice SEGA 32X");
    CK(emu_detecta("/j/prueba.32x", ROM, 0x200, n) == &EMU_32X, ".32x es del 32X");
    CK(emu_detecta("/j/prueba.bin", ROM, 0x200, n) == &EMU_32X, "un .bin con SEGA 32X tambien");
    {   static uint8_t md[0x400]; memcpy(md, ROM, 0x400); memcpy(md + 0x100, "SEGA MEGA DRIVE ", 16);
        CK(emu_detecta("/j/otro.bin", md, 0x200, 0x10000) == &EMU_MD, "y uno de Mega Drive, a la Mega Drive"); }
    memset(&S, 0, sizeof S);
    CK(s32x_carga(&S, ROM, n, -1) == 0, "carga");
    CK(!strcmp(S.md.titulo, "SOMA 32X PRUEBA"), "titulo");
    s32x_pon_salida(&S, 44100);
    int audio = 0, cambios = 0, max = 0; int16_t ant = 0;
    for (int fr = 0; fr < 40; fr++) {
        s32x_cuadro(&S);
        int k = s32x_saca(&S, AUD, 2048);
        if (fr >= 30) for (int i = 0; i < k; i++) { int16_t v = AUD[i * 2]; audio++; if ((v > 2000) != (ant > 2000)) cambios++; ant = v; if (v > max) max = v; }
    }
    CK(rres(0) == 0x4D414553 && rres(10) == 0x45534C41, "los dos SH-2 arrancan con la BIOS propia");
    CK(rres(1) == g_hash, "el maestro da lo mismo que el anfitrion");
    CK(rres(2) == (uint32_t)-14 && rres(3) == (uint32_t)-2 && rres(4) == 0x55555555, "la DIVU del maestro (32/32 y 64/32)");
    CK(rres(5) == 0x56444F4B, "el VDP: el banco cambia en el retrazado");
    CK(rres(6) == 16 * 0x1000 + 120, "la cola DREQ: 16 palabras de la 68000 por la DMA");
    CK(rres(7) > 0 && rres(7) < 0x1000, "el FRT cuenta");
    CK(rres(8) >= 20 && rres(8) <= 40, "la interrupcion V del maestro, una por cuadro");
    CK(rres(11) == 3, "tres interrupciones CMD en el esclavo");
    CK(rres(12) >= 4 && rres(12) <= 8, "el perro guardian del esclavo, cada 2 M de ciclos");
    CK(rres(13) > 10000, "la interrupcion PWM, a 22 kHz");
    CK(S.md.ram[4] == 0x60 && S.md.ram[5] == 0x0D, "la 68000 acaba su parte");
    CK(!memcmp(S.md.ram + 0x14, "SEGA", 4) && !memcmp(S.md.ram + 0x18, "SEGA", 4), "la 68000 ve el cartucho en 0x880000 y en 0x900000");
    CK(rd32(S.md.ram, 0) >= 25, "la interrupcion V de la 68000 (por la tabla de 0x880200)");
    CK(px(0, 5) == 0xFF0000, "punto del 32X sobre el fondo de la Mega Drive");
    CK(px(70, 5) == 0xEEEEEE, "la casilla de la Mega Drive tapa al 32X sin prioridad");
    CK(px(200, 5) == 0x00FF00 && px(240, 5) == 0x00FF00, "el 32X con prioridad tapa a la Mega Drive");
    CK(px(0, 200) == 0x0000FF && px(300, 200) == 0x0000FF, "el relleno automatico");
    CK(px(10, 10) == 0xFFFF00 && px(11, 10) == 0xFF0000, "la sobreescritura no pisa con los ceros");
    CK(S.fs_ve == 1, "se ve el banco 1");
    CK(S.sh[0].saltado > S.sh[0].t / 2, "las esperas del maestro se saltan");
    /* el sonido PWM: un cuadrado de 440 Hz */
    CK(audio > 7000 && max > 4000, "el PWM suena");
    CK(cambios > 2 * 440 * 10 / 60 - 20 && cambios < 2 * 440 * 10 / 60 + 20, "a 440 Hz");
    /* el mando pasa por la 68000 al maestro: B pone amarillo el color 1 */
    S.md.pad[0].botones = MD_B;
    for (int fr = 0; fr < 3; fr++) s32x_cuadro(&S);
    CK(px(0, 5) == 0xFFFF00, "con B el color 1 es amarillo");
    S.md.pad[0].botones = 0;
    for (int fr = 0; fr < 3; fr++) s32x_cuadro(&S);
    CK(px(0, 5) == 0xFF0000, "y sin B, rojo");
    /* partidas guardadas */
    static uint8_t est[1u << 20];
    uint32_t t = s32x_estado_tam();
    CK(t < (1u << 20), "el estado cabe en el bufer de las consolas (1 MiB)");
    CK(s32x_estado_guarda(&S, est, sizeof est) == t, "guardar");
    S.md.pad[0].botones = MD_B;
    for (int fr = 0; fr < 5; fr++) s32x_cuadro(&S);
    uint32_t h1 = hash_pantalla(); uint32_t v1 = rres(8);
    CK(s32x_estado_carga(&S, est, t) == 0, "cargar");
    for (int fr = 0; fr < 5; fr++) s32x_cuadro(&S);
    CK(hash_pantalla() == h1 && rres(8) == v1, "despues de cargar sigue igual");
    {   /* SOMA_917_PARTIDAS_SEGURAS: lo que sobra del PWM enorme en la partida (el bucle del PWM no acababa nunca) */
        static uint8_t e2[1 << 20]; memcpy(e2, est, t);
        uint64_t malo = ~(uint64_t)0;
        uint32_t o = 8u + md_estado_tam() + 2u * SH2_ESTADO + (uint32_t)(offsetof(struct s32x, pwm_frac) - offsetof(struct s32x, sdram));
        memcpy(e2 + o, &malo, 8);
        CK(s32x_estado_carga(&S, e2, t) == 0 && S.pwm_frac == 0, "SOMA_917: el resto del PWM de la partida, a cero");
        s32x_cuadro(&S);
        CK(s32x_estado_carga(&S, est, t) == 0, "SOMA_917: y la buena otra vez");
    }
    est[3] ^= 0x55; CK(s32x_estado_carga(&S, est, t) != 0, "un estado roto no se carga");
    /* reiniciar arranca otra vez */
    s32x_reinicia(&S);
    for (int fr = 0; fr < 10; fr++) s32x_cuadro(&S);
    CK(rres(0) == 0x4D414553 && S.corren, "reiniciar vuelve a soltar los SH-2");
}

int main(int argc, char **argv)
{
    g_hash = prueba(g_esperado);
    if (argc > 2) prueba_cpu(argv[2]);
    prueba_instrucciones();
    prueba_chip();
    if (argc > 1) prueba_32x(argv[1]);
    printf("%s  32X (711): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
