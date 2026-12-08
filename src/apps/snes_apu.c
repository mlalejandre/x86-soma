/* SOMA_380_SNES: el sonido de la Super Nintendo. El SPC700 (spc700.c) con su memoria de 64 KB, los puertos con la CPU
 * principal, los tres temporizadores, una ROM de arranque propia y el DSP de 8 voces, muestra a muestra (32 kHz). */
#include "snes.h"

#define RELOJ_NTSC 21477272ull
#define RELOJ_PAL  21281370ull

/* ROM de arranque escrita para SOMA: hace lo mismo que la de la consola (el mismo protocolo de carga por los puertos, que es
 * lo que usan los juegos): borra la pagina cero, anuncia $AA $BB, espera $CC y recibe bloques hasta la orden de saltar. */
static const uint8_t IPL[64] = {
    0xCD, 0xEF,             /* FFC0 MOV X,#$EF          */
    0xBD,                   /* FFC2 MOV SP,X            */
    0xE8, 0x00,             /* FFC3 MOV A,#$00          */
    0xC6,                   /* FFC5 MOV (X),A           */
    0x1D,                   /* FFC6 DEC X               */
    0xD0, 0xFC,             /* FFC7 BNE $FFC5           */
    0x8F, 0xAA, 0xF4,       /* FFC9 MOV $F4,#$AA        */
    0x8F, 0xBB, 0xF5,       /* FFCC MOV $F5,#$BB        */
    0x78, 0xCC, 0xF4,       /* FFCF CMP $F4,#$CC        */
    0xD0, 0xFB,             /* FFD2 BNE $FFCF           */
    0xBA, 0xF6,             /* FFD4 MOVW YA,$F6   orden: direccion */
    0xDA, 0x00,             /* FFD6 MOVW $00,YA         */
    0xBA, 0xF4,             /* FFD8 MOVW YA,$F4   A = puerto 0, Y = puerto 1 */
    0xC4, 0xF4,             /* FFDA MOV $F4,A     eco   */
    0xDD,                   /* FFDC MOV A,Y             */
    0x5D,                   /* FFDD MOV X,A             */
    0xF0, 0x1B,             /* FFDE BEQ $FFFB     puerto 1 = 0: saltar */
    0xEB, 0xF4,             /* FFE0 MOV Y,$F4     esperar el indice 0 */
    0xD0, 0xFC,             /* FFE2 BNE $FFE0           */
    0x7E, 0xF4,             /* FFE4 CMP Y,$F4     dato: llega el indice Y? */
    0xD0, 0x0B,             /* FFE6 BNE $FFF3           */
    0xE4, 0xF5,             /* FFE8 MOV A,$F5           */
    0xCB, 0xF4,             /* FFEA MOV $F4,Y           */
    0xD7, 0x00,             /* FFEC MOV [$00]+Y,A       */
    0xFC,                   /* FFEE INC Y               */
    0xD0, 0xF3,             /* FFEF BNE $FFE4           */
    0xAB, 0x01,             /* FFF1 INC $01             */
    0x10, 0xEF,             /* FFF3 BPL $FFE4     aun no: seguir esperando */
    0x7E, 0xF4,             /* FFF5 CMP Y,$F4           */
    0x10, 0xEB,             /* FFF7 BPL $FFE4           */
    0x2F, 0xD9,             /* FFF9 BRA $FFD4     el indice salto: orden nueva */
    0x1F, 0x00, 0x00,       /* FFFB JMP [$0000+X]       */
    0xC0, 0xFF              /* FFFE vector de reinicio  */
};

/* nucleo de interpolacion de 4 puntos (gaussiano, calculado para SOMA; los 4 pesos suman ~2040) */
static const int16_t GAUSS[512] = {
       7,    8,    8,    8,    8,    8,    8,    8,    9,    9,    9,    9,    9,   10,   10,   10,
      10,   10,   11,   11,   11,   11,   11,   12,   12,   12,   12,   13,   13,   13,   13,   14,
      14,   14,   14,   15,   15,   15,   15,   16,   16,   16,   17,   17,   17,   18,   18,   18,
      19,   19,   19,   20,   20,   20,   21,   21,   22,   22,   22,   23,   23,   24,   24,   24,
      25,   25,   26,   26,   27,   27,   28,   28,   29,   29,   30,   30,   31,   31,   32,   32,
      33,   33,   34,   35,   35,   36,   36,   37,   38,   38,   39,   40,   40,   41,   42,   42,
      43,   44,   44,   45,   46,   47,   47,   48,   49,   50,   51,   51,   52,   53,   54,   55,
      56,   57,   57,   58,   59,   60,   61,   62,   63,   64,   65,   66,   67,   68,   69,   70,
      71,   72,   74,   75,   76,   77,   78,   79,   80,   82,   83,   84,   85,   87,   88,   89,
      90,   92,   93,   95,   96,   97,   99,  100,  102,  103,  104,  106,  107,  109,  111,  112,
     114,  115,  117,  119,  120,  122,  123,  125,  127,  129,  130,  132,  134,  136,  138,  139,
     141,  143,  145,  147,  149,  151,  153,  155,  157,  159,  161,  163,  165,  167,  170,  172,
     174,  176,  178,  181,  183,  185,  188,  190,  192,  195,  197,  199,  202,  204,  207,  209,
     212,  215,  217,  220,  222,  225,  228,  230,  233,  236,  239,  241,  244,  247,  250,  253,
     256,  259,  262,  264,  267,  270,  274,  277,  280,  283,  286,  289,  292,  295,  299,  302,
     305,  308,  312,  315,  319,  322,  325,  329,  332,  336,  339,  343,  346,  350,  353,  357,
     361,  364,  368,  372,  375,  379,  383,  387,  391,  394,  398,  402,  406,  410,  414,  418,
     422,  426,  430,  434,  438,  442,  446,  450,  455,  459,  463,  467,  471,  476,  480,  484,
     489,  493,  497,  502,  506,  510,  515,  519,  524,  528,  533,  537,  542,  546,  551,  556,
     560,  565,  569,  574,  579,  583,  588,  593,  597,  602,  607,  612,  616,  621,  626,  631,
     636,  640,  645,  650,  655,  660,  665,  670,  674,  679,  684,  689,  694,  699,  704,  709,
     714,  719,  724,  729,  734,  739,  744,  749,  754,  759,  764,  769,  774,  779,  784,  789,
     794,  799,  804,  809,  814,  819,  824,  829,  834,  839,  844,  849,  854,  859,  864,  869,
     874,  879,  884,  889,  893,  898,  903,  908,  913,  918,  923,  928,  933,  937,  942,  947,
     952,  957,  961,  966,  971,  976,  980,  985,  990,  994,  999, 1004, 1008, 1013, 1018, 1022,
    1027, 1031, 1036, 1040, 1045, 1049, 1053, 1058, 1062, 1066, 1071, 1075, 1079, 1083, 1088, 1092,
    1096, 1100, 1104, 1108, 1112, 1116, 1120, 1124, 1128, 1132, 1136, 1140, 1143, 1147, 1151, 1155,
    1158, 1162, 1165, 1169, 1173, 1176, 1179, 1183, 1186, 1190, 1193, 1196, 1199, 1202, 1206, 1209,
    1212, 1215, 1218, 1221, 1223, 1226, 1229, 1232, 1235, 1237, 1240, 1243, 1245, 1248, 1250, 1252,
    1255, 1257, 1259, 1262, 1264, 1266, 1268, 1270, 1272, 1274, 1276, 1278, 1280, 1281, 1283, 1285,
    1286, 1288, 1289, 1291, 1292, 1294, 1295, 1296, 1297, 1298, 1300, 1301, 1302, 1303, 1304, 1304,
    1305, 1306, 1307, 1307, 1308, 1308, 1309, 1309, 1310, 1310, 1310, 1311, 1311, 1311, 1311, 1311,
};

/* periodos de los contadores del DSP (en muestras) y su desfase, para envolventes y ruido */
static const uint16_t RITMO[32] = { 0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
                                     64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 };
static const uint16_t DESFASE[32] = { 0, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536,
                                       0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 0, 0 };
static int toca(const struct snes_apu *a, int r)
{
    if (!r) return 0;
    if (r >= 31) return 1;
    return ((unsigned)(a->comun_cont + DESFASE[r]) % RITMO[r]) == 0;
}
static inline int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

/* ================================================================ el bus del SPC700 */
static void tick(struct snes *s);
static uint8_t a_lee(void *x, uint16_t d)
{
    struct snes *s = (struct snes *)x; struct snes_apu *a = &s->apu;
    tick(s);
    if (d >= 0xF0 && d <= 0xFF) {
        switch (d) {
        case 0xF2: return a->dsp_dir;
        case 0xF3: return a->dsp[a->dsp_dir & 0x7F];
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: return a->puerto_in[d - 0xF4];
        case 0xFD: case 0xFE: case 0xFF: { uint8_t v = a->t_cont[d - 0xFD]; a->t_cont[d - 0xFD] = 0; return v; }
        case 0xF0: case 0xF1: case 0xFA: case 0xFB: case 0xFC: return 0;
        }
        return a->ram[d];
    }
    if (d >= 0xFFC0 && a->rom_on) return IPL[d - 0xFFC0];
    return a->ram[d];
}
static void dsp_esc(struct snes_apu *a, uint8_t r, uint8_t v);
static void a_esc(void *x, uint16_t d, uint8_t v)
{
    struct snes *s = (struct snes *)x; struct snes_apu *a = &s->apu;
    tick(s);
    if (d >= 0xF0 && d <= 0xFF) {
        switch (d) {
        case 0xF1:
            for (int t = 0; t < 3; t++) if ((v >> t & 1) && !(a->control >> t & 1)) { a->t_div[t] = 0; a->t_cont[t] = 0; }
            if (v & 0x10) { a->puerto_in[0] = a->puerto_in[1] = 0; }
            if (v & 0x20) { a->puerto_in[2] = a->puerto_in[3] = 0; }
            a->rom_on = (v & 0x80) != 0;
            a->control = v; return;
        case 0xF2: a->dsp_dir = v; return;
        case 0xF3: if (a->dsp_dir < 0x80) dsp_esc(a, a->dsp_dir, v); return;
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: a->puerto_out[d - 0xF4] = v; return;
        case 0xFA: case 0xFB: case 0xFC: a->t_obj[d - 0xFA] = v; return;
        }
    }
    a->ram[d] = v;                                       /* tambien bajo la ROM de arranque */
}
static void a_io(void *x) { tick((struct snes *)x); }

uint8_t snes_apu_lee_puerto(struct snes *s, int p) { return s->apu.puerto_out[p & 3]; }
void snes_apu_esc_puerto(struct snes *s, int p, uint8_t v) { s->apu.puerto_in[p & 3] = v; }

void snes_apu_reinicia_punteros(struct snes *s)
{
    s->apu.cpu.ctx = s; s->apu.cpu.lee = a_lee; s->apu.cpu.esc = a_esc; s->apu.cpu.io = a_io;
}
void snes_apu_reinicia(struct snes *s)
{
    struct snes_apu *a = &s->apu;
    for (int i = 0; i < 0x10000; i++) a->ram[i] = 0;
    for (int i = 0; i < 128; i++) a->dsp[i] = 0;
    a->dsp[0x6C] = 0xE0;                                   /* FLG: reinicio, silencio, sin escribir eco */
    for (int i = 0; i < 4; i++) a->puerto_in[i] = a->puerto_out[i] = 0;
    a->control = 0x80; a->rom_on = 1; a->dsp_dir = 0;
    for (int t = 0; t < 3; t++) { a->t_obj[t] = 0; a->t_cont[t] = 0; a->t_div[t] = 0; a->t_sub[t] = 0; }
    a->resto32 = 32; a->ruido = 0x4000; a->comun_cont = 0; a->eco_pos = 0; a->eco_hist_pos = 0; a->eco_tam = 0;
    for (int i = 0; i < 8; i++) { a->eco_hist[i][0] = a->eco_hist[i][1] = 0; struct snes_voz *vz = &a->v[i]; vz->env = 0; vz->env_modo = 3; vz->kon_retraso = 0; vz->salida = 0; }
    a->kon = a->koff = a->endx = 0;
    snes_apu_reinicia_punteros(s);
    a->cpu.ciclos = 0;
    spc700_reinicia(&a->cpu);
}

void snes_apu_pon_al_dia(struct snes *s)
{
    uint64_t reloj = s->region_pal ? RELOJ_PAL : RELOJ_NTSC;
    uint64_t obj = s->maestro * 1024000ull / reloj;
    uint64_t base = s->apu_maestro * 1024000ull / reloj;
    /* ciclos del SPC700 que tocan desde el encendido (o la ultima carga) */
    int64_t falta = (int64_t)(obj - base) - (int64_t)s->apu.cpu.ciclos;
    long tope = 0;
    while (falta > 0 && tope++ < 4000000) {
        uint64_t c0 = s->apu.cpu.ciclos;
        spc700_paso(&s->apu.cpu);
        falta -= (int64_t)(s->apu.cpu.ciclos - c0);
    }
}

/* ================================================================ el DSP */
#define DR(v, r) a->dsp[((v) << 4) | (r)]
static void dsp_esc(struct snes_apu *a, uint8_t r, uint8_t v)
{
    a->dsp[r] = v;
    if (r == 0x4C) a->kon |= v;
    if (r == 0x5C) a->koff = v;
    if (r == 0x7C) { a->endx = 0; a->dsp[0x7C] = 0; }
}

static void brr_decodifica(struct snes_apu *a, struct snes_voz *vz)
{
    /* 4 muestras del bloque actual (bloque de 9 bytes: cabecera y 16 nibbles) */
    uint8_t cab = a->ram[vz->bloque];
    int shift = cab >> 4, filtro = cab & 0x0C;
    for (int k = 0; k < 4; k++) {
        int byte = vz->brr_pos * 2 + k;                       /* nibble dentro del bloque (0..15) */
        uint8_t b = a->ram[(uint16_t)(vz->bloque + 1 + (byte >> 1))];
        int n = (byte & 1) ? (b & 15) : (b >> 4);
        int sm = (int)(int8_t)(uint8_t)(n << 4) >> 4;
        sm = (sm * (1 << shift)) >> 1;
        if (shift >= 0xD) sm = sm < 0 ? -2048 : 0;
        int p1 = vz->buf[(vz->buf_pos + 11) % 12], p2 = vz->buf[(vz->buf_pos + 10) % 12] >> 1;
        if (filtro >= 8) {
            sm += p1; sm -= p2;
            if (filtro == 8) { sm += p2 >> 4; sm += (p1 * -3) >> 6; }
            else { sm += (p1 * -13) >> 7; sm += (p2 * 3) >> 4; }
        } else if (filtro) { sm += p1 >> 1; sm += (-p1) >> 5; }
        sm = clamp16(sm); sm = (int16_t)(sm * 2);
        vz->buf[vz->buf_pos] = (int16_t)sm; vz->buf_pos = (vz->buf_pos + 1) % 12;
    }
    vz->brr_pos += 2;                                         /* 2 bytes = 4 nibbles */
    if (vz->brr_pos >= 8) {                                   /* fin del bloque */
        vz->brr_pos = 0;
        if (cab & 1) {                                        /* ultimo bloque */
            a->endx |= (uint8_t)(1 << (vz - a->v));
            if (cab & 2) {                                    /* con bucle */
                uint16_t dir = (uint16_t)(a->dsp[0x5D] << 8);
                int srcn = DR(vz - a->v, 4);
                vz->bloque = (uint16_t)(a->ram[(uint16_t)(dir + srcn * 4 + 2)] | (a->ram[(uint16_t)(dir + srcn * 4 + 3)] << 8));
            } else { vz->env_modo = 3; vz->env = 0; vz->fin = 1; }
        } else vz->bloque = (uint16_t)(vz->bloque + 9);
    }
}

static void envolvente(struct snes_apu *a, struct snes_voz *vz, int i)
{
    int env = vz->env;
    if (vz->env_modo == 3) { env -= 8; if (env < 0) env = 0; vz->env = env; return; }   /* liberacion */
    uint8_t a1 = DR(i, 5), a2 = DR(i, 6), g = DR(i, 7);
    int ritmo;
    if (a1 & 0x80) {
        if (vz->env_modo == 0) {                                         /* ataque */
            ritmo = (a1 & 15) * 2 + 1;
            if (toca(a, ritmo)) env += ritmo == 31 ? 1024 : 32;
            if (env >= 0x7E0) { vz->env_modo = 1; }
        } else if (vz->env_modo == 1) {                                  /* decaimiento */
            ritmo = ((a1 >> 4) & 7) * 2 + 16;
            if (toca(a, ritmo)) env -= ((env - 1) >> 8) + 1;
            if ((env >> 8) == (a2 >> 5)) vz->env_modo = 2;
        } else {                                                         /* sostenimiento */
            ritmo = a2 & 0x1F;
            if (toca(a, ritmo)) env -= ((env - 1) >> 8) + 1;
        }
    } else if (!(g & 0x80)) env = (g & 0x7F) * 16;                       /* ganancia fija */
    else {
        ritmo = g & 0x1F;
        if (toca(a, ritmo)) switch ((g >> 5) & 3) {
            case 0: env -= 32; break;
            case 1: env -= ((env - 1) >> 8) + 1; break;
            case 2: env += 32; break;
            case 3: env += env < 0x600 ? 32 : 8; break;
        }
    }
    if (env < 0) env = 0;
    if (env > 0x7FF) env = 0x7FF;
    vz->env = env;
}

static void dsp_muestra(struct snes *s)
{
    struct snes_apu *a = &s->apu;
    uint8_t flg = a->dsp[0x6C];
    if (--a->comun_cont < 0) a->comun_cont = 0x77FF;
    /* ruido */
    if (toca(a, flg & 0x1F)) { int fb = (a->ruido << 13) ^ (a->ruido << 14); a->ruido = (fb & 0x4000) ^ (a->ruido >> 1); }
    /* encender y apagar voces */
    if (a->kon) {
        for (int i = 0; i < 8; i++) if (a->kon >> i & 1) {
            struct snes_voz *vz = &a->v[i];
            uint16_t dir = (uint16_t)(a->dsp[0x5D] << 8); int srcn = DR(i, 4);
            vz->bloque = (uint16_t)(a->ram[(uint16_t)(dir + srcn * 4)] | (a->ram[(uint16_t)(dir + srcn * 4 + 1)] << 8));
            vz->brr_pos = 0; vz->pos = 0; vz->env = 0; vz->env_modo = 0; vz->kon_retraso = 5; vz->fin = 0;
            for (int k = 0; k < 12; k++) vz->buf[k] = 0;
            vz->buf_pos = 0;
            a->endx &= (uint8_t)~(1 << i);
        }
        a->kon = 0;
    }
    if (flg & 0x80) for (int i = 0; i < 8; i++) { a->v[i].env_modo = 3; a->v[i].env = 0; }
    int ml = 0, mr = 0, el = 0, er = 0, prev = 0;
    for (int i = 0; i < 8; i++) {
        struct snes_voz *vz = &a->v[i];
        if (a->dsp[0x5C] >> i & 1) vz->env_modo = 3;            /* KOFF es un nivel: mientras siga puesto, liberando */
        int out = 0;
        if (vz->kon_retraso > 0) {
            vz->kon_retraso--;
            if (!vz->kon_retraso) { brr_decodifica(a, vz); brr_decodifica(a, vz); brr_decodifica(a, vz); vz->pos = 0; }
        } else {
            int sample;
            if (a->dsp[0x3D] >> i & 1) sample = (int16_t)(a->ruido << 1);
            else {
                int f = (int)(vz->pos >> 4) & 0xFF;
                unsigned base = (unsigned)vz->buf_pos + (unsigned)(vz->pos >> 12);   /* SOMA_571_FUZZ_ARCHIVOS: sin signo: una partida danada no lee fuera */
                int s0 = vz->buf[(base) % 12u], s1 = vz->buf[(base + 1u) % 12u], s2 = vz->buf[(base + 2u) % 12u], s3 = vz->buf[(base + 3u) % 12u];
                int o = (GAUSS[255 - f] * s0) >> 11;
                o += (GAUSS[511 - f] * s1) >> 11;
                o += (GAUSS[256 + f] * s2) >> 11;
                o = (int16_t)o;
                o += (GAUSS[f] * s3) >> 11;
                sample = clamp16(o) & ~1;
            }
            envolvente(a, vz, i);
            out = (sample * vz->env) >> 11;
            /* avanzar */
            int paso = (DR(i, 2) | (DR(i, 3) << 8)) & 0x3FFF;
            if (i && (a->dsp[0x2D] >> i & 1)) paso += ((prev >> 5) * paso) >> 10;
            if (paso > 0x3FFF) paso = 0x3FFF;
            if (paso < 0) paso = 0;
            vz->pos += (uint32_t)paso;
            while (vz->pos >= 0x4000) { vz->pos -= 0x4000; brr_decodifica(a, vz); }
        }
        vz->salida = out; prev = out;
        DR(i, 8) = (uint8_t)(vz->env >> 4);
        DR(i, 9) = (uint8_t)(out >> 7);
        int l = (out * (int8_t)DR(i, 0)) >> 7, r = (out * (int8_t)DR(i, 1)) >> 7;
        ml = clamp16(ml + l); mr = clamp16(mr + r);
        if (a->dsp[0x4D] >> i & 1) { el = clamp16(el + l); er = clamp16(er + r); }
    }
    a->dsp[0x7C] = a->endx;
    /* eco */
    uint16_t base = (uint16_t)(a->dsp[0x6D] << 8);
    if (!a->eco_pos) a->eco_tam = (a->dsp[0x7D] & 15) ? (a->dsp[0x7D] & 15) * 2048 : 4;
    uint16_t ea = (uint16_t)(base + a->eco_pos);
    a->eco_hist_pos = (a->eco_hist_pos + 1) & 7;
    a->eco_hist[a->eco_hist_pos][0] = (int16_t)((int16_t)(a->ram[ea] | (a->ram[(uint16_t)(ea + 1)] << 8)) >> 1);
    a->eco_hist[a->eco_hist_pos][1] = (int16_t)((int16_t)(a->ram[(uint16_t)(ea + 2)] | (a->ram[(uint16_t)(ea + 3)] << 8)) >> 1);
    int fl = 0, fr = 0;
    for (int k = 0; k < 8; k++) {
        int c = (int8_t)a->dsp[(k << 4) | 0x0F];
        const int16_t *h = a->eco_hist[(a->eco_hist_pos + 1 + k) & 7];
        if (k < 7) { fl += (h[0] * c) >> 6; fr += (h[1] * c) >> 6; }
        else { fl = (int16_t)fl; fr = (int16_t)fr; fl += (h[0] * c) >> 6; fr += (h[1] * c) >> 6; }
    }
    fl = clamp16(fl) & ~1; fr = clamp16(fr) & ~1;
    int ol = clamp16(((ml * (int8_t)a->dsp[0x0C]) >> 7) + ((fl * (int8_t)a->dsp[0x2C]) >> 7));
    int orr = clamp16(((mr * (int8_t)a->dsp[0x1C]) >> 7) + ((fr * (int8_t)a->dsp[0x3C]) >> 7));
    if (!(flg & 0x20)) {
        int wl = clamp16(el + ((fl * (int8_t)a->dsp[0x0D]) >> 7)) & ~1, wr = clamp16(er + ((fr * (int8_t)a->dsp[0x0D]) >> 7)) & ~1;
        a->ram[ea] = (uint8_t)wl; a->ram[(uint16_t)(ea + 1)] = (uint8_t)(wl >> 8);
        a->ram[(uint16_t)(ea + 2)] = (uint8_t)wr; a->ram[(uint16_t)(ea + 3)] = (uint8_t)(wr >> 8);
    }
    a->eco_pos += 4;
    if (a->eco_pos >= a->eco_tam) a->eco_pos = 0;
#ifdef SIN_ECO
    ol = clamp16((ml * (int8_t)a->dsp[0x0C]) >> 7); orr = clamp16((mr * (int8_t)a->dsp[0x1C]) >> 7);
#endif
    if (flg & 0x40) ol = orr = 0;
    snes_apu_muestra(s, (int16_t)ol, (int16_t)orr);
}

static void tick(struct snes *s)
{
    struct snes_apu *a = &s->apu;
    if (--a->resto32 <= 0) { a->resto32 = 32; dsp_muestra(s); }
    for (int t = 0; t < 3; t++) {
        if (++a->t_sub[t] < (t == 2 ? 16 : 128)) continue;
        a->t_sub[t] = 0;
        if (!(a->control >> t & 1)) continue;
        a->t_div[t]++;
        if (a->t_div[t] == a->t_obj[t]) { a->t_div[t] = 0; a->t_cont[t] = (a->t_cont[t] + 1) & 15; }
    }
}
