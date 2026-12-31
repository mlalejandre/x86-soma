/* SOMA_1600_GPU_SONDA: sonda de la grafica Intel, SOLO LECTURA (orden `pantalla grafica`).
 *
 * SOMA dibuja con el procesador en la pantalla que deja preparada el firmware y no toca la grafica (salvo leer la linea de barrido,
 * 885). Antes de usar su hardware (puntero, cambio de bufer en el retrazado, planos con escala, ahorro: docs/GRAFICA_PLAN.md) hay que
 * saber como la ha dejado el firmware en el equipo de verdad, porque en QEMU no existe. Esta sonda lo deja escrito:
 *   - que grafica es y donde estan sus registros y su memoria (configuracion PCI, GGC, BDSM, tabla de direcciones);
 *   - las tuberias y los transcodificadores (en un portatil el panel va por el transcodificador eDP: por eso PIPECONF de A, B y C
 *     salia sin activar en el T480s, parche 904), con sus tiempos;
 *   - los tres planos y el puntero de cada tuberia, con su formato, su superficie, su reparto del bufer de pantalla y sus marcas;
 *   - los escaladores, las interrupciones de pantalla y el ahorro (FBC, PSR, estados DC, firmware DMC, reposo RC6 del motor);
 *   - los registros en crudo, para poder mirar despues lo que haga falta sin otra ronda en el portatil.
 * NO ESCRIBE NINGUN REGISTRO. Lo que solo se lee bien despertando antes el motor (escribiendo) se lee igual y se avisa de que puede
 * no ser fiable. Los nombres y los bits son los de la generacion 9 (Skylake, Kaby Lake, Coffee Lake), de los manuales publicos de
 * Intel; con otra generacion se dice y quedan los valores en crudo.
 * La parte que escribe el texto no toca el hardware: lo lee por struct gs_acceso, y tests/test_gpu_sonda_1600.c le pone uno simulado. */
#include <stdint.h>
#include "gpu_sonda.h"

struct sal { char *o; uint32_t cap, p; };
static void pc(struct sal *s, char c) { if (s->p + 1u < s->cap) s->o[s->p++] = c; }
static void ps(struct sal *s, const char *t) { while (*t) pc(s, *t++); }
static void pd(struct sal *s, uint64_t v)
{
    char t[24]; int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 23);
    while (n) pc(s, t[--n]);
}
static void phn(struct sal *s, uint64_t v, int cifras) { ps(s, "0x"); for (int i = cifras - 1; i >= 0; i--) pc(s, "0123456789abcdef"[(v >> (i * 4)) & 15u]); }
static void ph(struct sal *s, uint32_t v) { phn(s, v, 8); }
static void fin(struct sal *s) { if (s->cap) s->o[s->p < s->cap ? s->p : s->cap - 1u] = 0; }

static uint32_t R(const struct gs_acceso *a, uint32_t off) { return a->reg ? a->reg(a->ctx, off) : 0; }
static uint32_t P(const struct gs_acceso *a, uint32_t dev, uint32_t off) { return a->pci ? a->pci(a->ctx, dev, off) : 0xFFFFFFFFu; }

/* lo que se va sabiendo, para el resumen del final */
struct res {
    int gen9, tub;
    uint32_t robada_mb, gtt_mb; uint64_t robada_base;
    int plano_on[3], puntero_on, esc_on[2];
    uint32_t pl_buf[3], cur_buf;
    uint32_t surf; uint64_t surf_fis; int surf_hay, surf_presente, surf_reservada;   /* SOMA_1611: surf_hay: la 0 es una direccion como otra */
    int fbc, psr, psr2, dc, dmc, rc6_avanza; uint32_t rc6_ms;
    int vbl_hab, vbl_enm, maestra;
};

static const struct { uint16_t id; const char *n; } modelos[] = {
    { 0x5917, "UHD 620 (Kaby Lake R)" }, { 0x5916, "HD 620 (Kaby Lake)" }, { 0x591B, "HD 630 (Kaby Lake)" }, { 0x5912, "HD 630 (Kaby Lake)" },
    { 0x591E, "HD 615 (Kaby Lake)" }, { 0x5926, "Iris Plus 640 (Kaby Lake)" }, { 0x1916, "HD 520 (Skylake)" }, { 0x1912, "HD 530 (Skylake)" },
    { 0x191B, "HD 530 (Skylake)" }, { 0x191E, "HD 515 (Skylake)" }, { 0x3EA0, "UHD 620 (Whiskey Lake)" }, { 0x3E92, "UHD 630 (Coffee Lake)" },
    { 0x3E9B, "UHD 630 (Coffee Lake)" }, { 0x3E91, "UHD 630 (Coffee Lake)" }, { 0x9B41, "UHD (Comet Lake)" }, { 0x9BC4, "UHD (Comet Lake)" },
};

/* ---------------------------------------------------------------- el dispositivo y su memoria */
static int dispositivo(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    uint32_t id = P(a, 2, 0x00), rc = P(a, 2, 0x08), cmd = P(a, 2, 0x04);
    uint32_t ven = id & 0xFFFFu, dev = id >> 16;
    ps(s, "== Dispositivo\n  00:02.0 "); phn(s, ven, 4); pc(s, ':'); phn(s, dev, 4); ps(s, " revision "); phn(s, rc & 0xFFu, 2); ps(s, ", clase "); phn(s, rc >> 8, 6); ps(s, "\n");
    if (ven != 0x8086u || (rc >> 24) != 0x03u) { ps(s, "  No hay una grafica Intel en 00:02.0: nada que sondear. SOMA sigue dibujando por CPU en la pantalla del firmware.\n"); return -1; }
    const char *nom = 0;
    for (uint32_t i = 0; i < sizeof modelos / sizeof modelos[0]; i++) if (modelos[i].id == dev) nom = modelos[i].n;
    uint32_t fam = dev & 0xFF00u;
    r->gen9 = fam == 0x1900u || fam == 0x5900u || fam == 0x3E00u || fam == 0x9B00u || fam == 0x8700u;
    ps(s, "  modelo: Intel "); ps(s, nom ? nom : "sin nombre en la lista de la sonda");
    ps(s, r->gen9 ? "; generacion 9, la que conoce esta sonda\n"
                  : "; generacion NO reconocida: los nombres de abajo son los de la generacion 9 y pueden no valer (los valores en crudo si)\n");
    ps(s, "  orden PCI "); ph(s, cmd); ps(s, ": memoria "); ps(s, cmd & 2u ? "si" : "NO"); ps(s, ", bus master "); ps(s, cmd & 4u ? "si" : "no");
    ps(s, ", INTx "); ps(s, cmd & 0x400u ? "apagada" : "permitida"); ps(s, "\n");
    uint32_t b0 = P(a, 2, 0x10), b2 = P(a, 2, 0x18);
    uint64_t bar0 = b0 & ~0xFull, bar2 = b2 & ~0xFull;
    if (((b0 >> 1) & 3u) == 2u) bar0 |= (uint64_t)P(a, 2, 0x14) << 32;
    if (((b2 >> 1) & 3u) == 2u) bar2 |= (uint64_t)P(a, 2, 0x1C) << 32;
    ps(s, "  BAR0 (registros y tabla de direcciones) "); phn(s, bar0, 16); ps(s, "\n  BAR2 (ventana a la memoria de la grafica) "); phn(s, bar2, 16); ps(s, "\n");
    uint32_t il = P(a, 2, 0x3C);
    ps(s, "  interrupcion: linea "); pd(s, il & 0xFFu); ps(s, ", patilla "); pd(s, (il >> 8) & 0xFFu);
    if ((cmd >> 16) & 0x10u) {                                           /* lista de capacidades */
        uint32_t c = P(a, 2, 0x34) & 0xFCu; int msi = 0;
        for (int i = 0; i < 16 && c >= 0x40u; i++) {
            uint32_t v = P(a, 2, c);
            if ((v & 0xFFu) == 0x05u) { msi = 1; ps(s, "; MSI en "); phn(s, c, 2); ps(s, (v >> 16) & 1u ? " (encendida)" : " (apagada)"); }
            c = (v >> 8) & 0xFCu;
        }
        if (!msi) ps(s, "; sin MSI");
    }
    ps(s, "\n  OpRegion (ASLS) "); ph(s, P(a, 2, 0xFC)); ps(s, "\n");
    return 0;
}

static void memoria(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    uint32_t ggc = P(a, 2, 0x50) & 0xFFFFu, ggc0 = P(a, 0, 0x50) & 0xFFFFu, bdsm = P(a, 2, 0x5C);
    uint32_t gms = (ggc >> 8) & 0xFFu, ggms = (ggc >> 6) & 3u;
    r->robada_mb = gms < 0xF0u ? gms * 32u : (gms - 0xEFu) * 4u;
    r->gtt_mb = ggms ? 1u << ggms : 0;
    r->robada_base = bdsm & 0xFFF00000u;
    ps(s, "== Memoria de la grafica\n  GGC "); phn(s, ggc, 4); ps(s, " (en 00:00.0: "); phn(s, ggc0, 4); ps(s, "): memoria reservada "); pd(s, r->robada_mb);
    ps(s, " MiB, tabla de direcciones "); pd(s, r->gtt_mb); ps(s, " MiB ("); pd(s, (uint64_t)r->gtt_mb * 131072u); ps(s, " entradas, "); pd(s, (uint64_t)r->gtt_mb * 512u);
    ps(s, " MiB direccionables)\n  BDSM "); ph(s, bdsm); ps(s, ": la memoria reservada empieza en "); phn(s, r->robada_base, 8); ps(s, "\n  tabla, primeras entradas:");
    for (uint32_t i = 0; i < 4; i++) { pc(s, ' '); phn(s, a->gtt ? a->gtt(a->ctx, i) : 0, 16); }
    /* SOMA_1611_BANCO_PORTATIL: hasta donde esta puesta, y si va seguida: para el cambio de bufer hacen falta dos pantallas */
    if (a->gtt) {
        uint32_t hay = 0, seguidas = 0; int rota = 0; const uint64_t e0 = a->gtt(a->ctx, 0);
        for (uint32_t i = 0; i < 8192u; i++) {
            const uint64_t e = a->gtt(a->ctx, i);
            if (e & 1u) hay++;
            if (!rota && (e & 1u) && (e & ~0xFFFull) == (e0 & ~0xFFFull) + (uint64_t)i * 4096u) seguidas++; else rota = 1;
        }
        ps(s, "\n  de las primeras 8192 entradas (32 MiB): "); pd(s, hay); ps(s, " presentes, "); pd(s, seguidas); ps(s, " seguidas desde la 0 ("); pd(s, seguidas / 256u); ps(s, " MiB)");
    }
    ps(s, "\n  (la tabla se supone en BAR0 + 8 MiB, como en toda la generacion 8 y 9; entradas de 64 bits, bit 0 = presente)\n");
}

/* ---------------------------------------------------------------- transcodificadores y tuberias */
static const char *const tr_nom[4] = { "A", "B", "C", "eDP" };
static const uint32_t tr_tim[4] = { 0x60000u, 0x61000u, 0x62000u, 0x6F000u };
static const uint32_t tr_conf[4] = { 0x70008u, 0x71008u, 0x72008u, 0x7F008u };

static void pantalla(const struct gs_acceso *a, const struct gs_pantalla *pt, struct sal *s, struct res *r)
{
    ps(s, "== Pantalla\n  la del firmware: "); pd(s, pt->ancho); pc(s, 'x'); pd(s, pt->alto); ps(s, ", "); pd(s, pt->bpp); ps(s, " bits, framebuffer en "); phn(s, pt->fb_fis, 16);
    ps(s, "\n  barrido (885): ");
    if (pt->barrido_ok) {
        ps(s, "en uso, tuberia "); pc(s, (char)('A' + (pt->tuberia & 3))); ps(s, ", "); pd(s, pt->cuadro_us); ps(s, " us por cuadro");
        if (pt->cuadro_us) { uint32_t hz = 100000000u / pt->cuadro_us; ps(s, " ("); pd(s, hz / 100u); pc(s, ','); pc(s, (char)('0' + hz / 10u % 10u)); pc(s, (char)('0' + hz % 10u)); ps(s, " Hz)"); }
        ps(s, ", "); pd(s, pt->lineas_act); ps(s, " lineas visibles de "); pd(s, pt->lineas_tot); ps(s, "\n");
    } else ps(s, "sin usar\n");
    for (int t = 0; t < 4; t++) {
        uint32_t conf = R(a, tr_conf[t]), ddi = R(a, tr_tim[t] + 0x400u), ht = R(a, tr_tim[t]), vt = R(a, tr_tim[t] + 0x0Cu);
        ps(s, "  transcodificador "); ps(s, tr_nom[t]); ps(s, ": CONF "); ph(s, conf); ps(s, " DDI "); ph(s, ddi); ps(s, " HTOTAL "); ph(s, ht); ps(s, " VTOTAL "); ph(s, vt); ps(s, "\n");
        if (!(conf >> 31) && !(ddi >> 31)) continue;
        ps(s, "    encendido: "); pd(s, (ht & 0x1FFFu) + 1u); pc(s, 'x'); pd(s, (vt & 0x1FFFu) + 1u); ps(s, " visibles de "); pd(s, ((ht >> 16) & 0x1FFFu) + 1u); pc(s, 'x'); pd(s, ((vt >> 16) & 0x1FFFu) + 1u);
        if (ddi >> 31) {
            static const char *const modo[8] = { "HDMI", "DVI", "DisplayPort", "DisplayPort MST", "FDI", "?", "?", "?" };
            static const uint8_t bpc[8] = { 8, 10, 6, 12, 0, 0, 0, 0 };
            ps(s, "; puerto "); pc(s, (char)('A' + ((ddi >> 28) & 7u))); ps(s, ", "); ps(s, modo[(ddi >> 24) & 7u]); ps(s, ", "); pd(s, bpc[(ddi >> 20) & 7u]); ps(s, " bits por color, ");
            pd(s, ((ddi >> 1) & 7u) + 1u); ps(s, " carriles");
            if (t == 3) { uint32_t e = (ddi >> 12) & 7u; ps(s, "; lo alimenta la tuberia "); pc(s, e == 5u ? 'B' : e == 6u ? 'C' : 'A'); }
        }
        ps(s, "\n");
    }
    for (uint32_t p = 0; p < 3; p++) {
        uint32_t src = R(a, 0x6001Cu + p * 0x1000u), l1 = R(a, 0x70000u + p * 0x1000u) & 0x1FFFu;
        if (a->espera_ms) a->espera_ms(a->ctx, 3);
        uint32_t l2 = R(a, 0x70000u + p * 0x1000u) & 0x1FFFu;
        ps(s, "  tuberia "); pc(s, (char)('A' + p)); ps(s, ": SRC "); ph(s, src); ps(s, " ("); pd(s, ((src >> 16) & 0x1FFFu) + 1u); pc(s, 'x'); pd(s, (src & 0x1FFFu) + 1u);
        ps(s, "), linea de barrido "); pd(s, l1); ps(s, " y 3 ms despues "); pd(s, l2); ps(s, l1 != l2 ? " (se mueve)\n" : " (parada)\n");
    }
    r->tub = pt->barrido_ok ? (pt->tuberia & 3) : -1;
    if (r->tub > 2) r->tub = -1;
    for (int p = 0; p < 3 && r->tub < 0; p++) if (R(a, 0x70180u + (uint32_t)p * 0x1000u) >> 31) r->tub = p;
    if (r->tub < 0) r->tub = 0;
    ps(s, "  tuberia del panel para lo que sigue: "); pc(s, (char)('A' + r->tub)); ps(s, pt->barrido_ok ? " (la del barrido)\n" : " (la primera con el plano 1 encendido, o la A)\n");
}

/* ---------------------------------------------------------------- planos, puntero y escaladores */
static const char *formato(uint32_t f)
{
    switch (f) {
    case 0: return "YUV 4:2:2"; case 1: return "NV12 (YUV 4:2:0 en dos planos)"; case 2: return "RGB 2:10:10:10"; case 4: return "RGB 8:8:8:8";
    case 6: return "RGB 16:16:16:16"; case 8: return "YUV 4:4:4"; case 10: return "RGB 2:10:10:10 (XR)"; case 12: return "indexado de 8 bits"; case 14: return "RGB 5:6:5";
    default: return "formato sin nombre";
    }
}
static void reparto(struct sal *s, uint32_t cfg) { ps(s, "bloques "); pd(s, cfg & 0x3FFu); ps(s, " a "); pd(s, (cfg >> 16) & 0x3FFu); }

static void planos(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    ps(s, "== Planos y puntero\n");
    for (uint32_t p = 0; p < 3; p++) {
        uint32_t tb = p * 0x1000u; int vivo = (int)p == r->tub;
        for (uint32_t n = 0; n < 3; n++) if (R(a, 0x70180u + tb + n * 0x100u) >> 31) vivo = 1;
        if (R(a, 0x70080u + tb) & 0x3Fu) vivo = 1;
        if (!vivo) { ps(s, "  tuberia "); pc(s, (char)('A' + p)); ps(s, ": sin planos ni puntero encendidos\n"); continue; }
        for (uint32_t n = 0; n < 3; n++) {
            uint32_t b = 0x70180u + tb + n * 0x100u;
            uint32_t ctl = R(a, b), paso = R(a, b + 0x08u), pos = R(a, b + 0x0Cu), tam = R(a, b + 0x10u), surf = R(a, b + 0x1Cu), des = R(a, b + 0x24u);
            uint32_t wm0 = R(a, 0x70240u + tb + n * 0x100u), cfg = R(a, 0x7027Cu + tb + n * 0x100u);
            ps(s, "  tuberia "); pc(s, (char)('A' + p)); ps(s, ", plano "); pd(s, n + 1u); ps(s, ": CTL "); ph(s, ctl);
            if (ctl >> 31) {
                uint32_t tl = (ctl >> 10) & 7u;
                ps(s, " encendido, "); ps(s, formato((ctl >> 24) & 0xFu)); ps(s, ctl & (1u << 20) ? ", orden RGBX" : ", orden BGRX");
                ps(s, tl == 0 ? ", lineal" : tl == 1 ? ", en mosaico X" : tl == 4 ? ", en mosaico Y" : tl == 5 ? ", en mosaico Yf" : ", mosaico sin nombre");
                ps(s, ", giro "); pd(s, (ctl & 3u) * 90u); ps(s, ", alfa "); pd(s, (ctl >> 4) & 3u);
                ps(s, "\n    paso "); ph(s, paso); if (tl == 0) { ps(s, " ("); pd(s, (uint64_t)(paso & 0x3FFu) * 64u); ps(s, " bytes por linea)"); }
                ps(s, ", posicion "); pd(s, pos & 0x1FFFu); pc(s, ','); pd(s, (pos >> 16) & 0x1FFFu); ps(s, ", tamano "); pd(s, (tam & 0x1FFFu) + 1u); pc(s, 'x'); pd(s, ((tam >> 16) & 0x1FFFu) + 1u);
                ps(s, ", desplazamiento "); pd(s, des & 0x1FFFu); pc(s, ','); pd(s, (des >> 16) & 0x1FFFu); ps(s, "\n    superficie "); ph(s, surf);
                if ((int)p == r->tub) {
                    if (!r->plano_on[0] && !r->plano_on[1] && !r->plano_on[2]) { r->surf = surf & ~0xFFFu; r->surf_hay = 1; }
                    r->plano_on[n] = 1; r->pl_buf[n] = cfg;
                }
            } else {
                ps(s, " apagado; superficie "); ph(s, surf);
                if ((int)p == r->tub) r->pl_buf[n] = cfg;
            }
            ps(s, ", reparto del bufer: "); reparto(s, cfg); ps(s, ", marca 0: "); ph(s, wm0); ps(s, wm0 >> 31 ? " (activa, " : " (inactiva, "); pd(s, wm0 & 0x3FFu); ps(s, " bloques, "); pd(s, (wm0 >> 14) & 0x1Fu); ps(s, " lineas)\n");
        }
        uint32_t cc = R(a, 0x70080u + tb), cb = R(a, 0x70084u + tb), cp = R(a, 0x70088u + tb), cw = R(a, 0x70140u + tb), cf = R(a, 0x7017Cu + tb), cm = cc & 0x3Fu;
        ps(s, "  tuberia "); pc(s, (char)('A' + p)); ps(s, ", puntero: CTL "); ph(s, cc);
        ps(s, cm == 0 ? " apagado" : cm == 0x27u ? " encendido, 64x64 ARGB" : cm == 0x22u ? " encendido, 128x128 ARGB" : cm == 0x23u ? " encendido, 256x256 ARGB" : " encendido, modo sin nombre");
        ps(s, "; base "); ph(s, cb); ps(s, ", posicion "); ph(s, cp); ps(s, ", reparto del bufer: "); reparto(s, cf); ps(s, ", marca 0: "); ph(s, cw); ps(s, "\n");
        if ((int)p == r->tub) { r->puntero_on = cm != 0; r->cur_buf = cf; }
    }
    if (r->surf_hay && a->gtt) {                                            /* a que memoria fisica apunta la superficie del panel */
        uint64_t e = a->gtt(a->ctx, r->surf >> 12);
        r->surf_presente = (int)(e & 1u); r->surf_fis = e & 0x00007FFFFFFFF000ull;
        r->surf_reservada = r->robada_mb && r->surf_fis >= r->robada_base && r->surf_fis < r->robada_base + (uint64_t)r->robada_mb * 1048576u;
        ps(s, "  la superficie del panel ("); ph(s, r->surf); ps(s, ") es la entrada "); pd(s, r->surf >> 12); ps(s, " de la tabla: "); phn(s, e, 16);
        ps(s, r->surf_presente ? ", presente, memoria fisica " : ", NO presente, memoria fisica "); phn(s, r->surf_fis, 16);
        ps(s, r->surf_reservada ? " (dentro de la reservada)\n" : " (fuera de la reservada)\n");
    }
}

static void escaladores(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    ps(s, "== Escaladores\n");
    for (uint32_t p = 0; p < 3; p++) for (uint32_t e = 0; e < (p == 2 ? 1u : 2u); e++) {
        uint32_t b = 0x68180u + p * 0x800u + e * 0x100u, ctl = R(a, b), pos = R(a, b - 0x10u), tam = R(a, b - 0x0Cu);
        ps(s, "  "); pd(s, e + 1u); pc(s, (char)('A' + p)); ps(s, ": CTRL "); ph(s, ctl);
        if (ctl >> 31) {
            uint32_t pl = (ctl >> 25) & 7u;
            ps(s, " encendido, escala "); if (pl) { ps(s, "el plano "); pd(s, pl); } else ps(s, "la salida de la tuberia");
            ps(s, ", ventana "); pd(s, (tam >> 16) & 0x1FFFu); pc(s, 'x'); pd(s, tam & 0x1FFFu); ps(s, " en "); pd(s, (pos >> 16) & 0x1FFFu); pc(s, ','); pd(s, pos & 0x1FFFu);
            if ((int)p == r->tub) r->esc_on[e] = 1;
        } else ps(s, " apagado");
        ps(s, "\n");
    }
}

/* ---------------------------------------------------------------- ahorro e interrupciones */
static void ahorro(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    uint32_t fbc = R(a, 0x43208u), psr = R(a, 0x6F800u), pst = R(a, 0x6F840u), psr2 = R(a, 0x6F900u), dc = R(a, 0x45504u), dmc = R(a, 0x80000u);
    r->fbc = (int)(fbc >> 31); r->psr = (int)(psr >> 31); r->psr2 = (int)(psr2 >> 31); r->dc = (int)(dc & 3u); r->dmc = dmc != 0;
    ps(s, "== Ahorro de energia\n  compresion del bufer (FBC): CTL "); ph(s, fbc); ps(s, r->fbc ? " encendida\n" : " apagada\n");
    ps(s, "  autorrefresco del panel (PSR): CTL "); ph(s, psr); ps(s, r->psr ? " encendido" : " apagado"); ps(s, ", estado "); ph(s, pst);
    ps(s, (pst >> 29) == 2u ? " (el panel se refresca solo ahora mismo)" : (pst >> 29) == 0 ? " (en espera)" : " (de paso)");
    ps(s, "; PSR2 CTL "); ph(s, psr2); ps(s, r->psr2 ? " encendido\n" : " apagado\n");
    ps(s, "  estados DC: DC_STATE_EN "); ph(s, dc); ps(s, r->dc == 1 ? " (hasta DC5)" : r->dc == 2 ? " (hasta DC6)" : r->dc == 0 ? " (ninguno)" : " (valor raro)");
    ps(s, "; firmware DMC "); ps(s, r->dmc ? "cargado" : "sin cargar"); ps(s, " (primer registro del programa: "); ph(s, dmc); ps(s, ")\n");
    ps(s, "  pozos de energia: firmware "); ph(s, R(a, 0x45400u)); ps(s, ", controlador "); ph(s, R(a, 0x45404u)); ps(s, ", fusibles "); ph(s, R(a, 0x42000u)); ps(s, "\n");
    uint32_t c0 = R(a, 0x138108u);
    if (a->espera_ms) a->espera_ms(a->ctx, 250);
    uint32_t c1 = R(a, 0x138108u), d = c1 - c0;
    r->rc6_avanza = d != 0; r->rc6_ms = (uint32_t)((uint64_t)d * 128u / 100000u);
    ps(s, "  reposo del motor (RC6): contador "); ph(s, c0); ps(s, " y 250 ms despues "); ph(s, c1);
    if (d) { ps(s, ": avanza "); pd(s, d); ps(s, " (si la unidad es 1,28 us, unos "); pd(s, r->rc6_ms); ps(s, " ms descansando de 250)\n"); }
    else ps(s, ": NO avanza (el motor no entra en reposo, o el contador no existe)\n");
    ps(s, "  leidos SIN despertar el motor (pueden no ser fiables): RC_CONTROL "); ph(s, R(a, 0xA090u)); ps(s, ", RC_STATE "); ph(s, R(a, 0xA094u)); ps(s, ", PG_ENABLE "); ph(s, R(a, 0xA210u));
    ps(s, ", RP_CONTROL "); ph(s, R(a, 0xA024u)); ps(s, "\n");
}

static void interrupciones(const struct gs_acceso *a, struct sal *s, struct res *r)
{
    uint32_t m = R(a, 0x44200u);
    r->maestra = (int)(m >> 31);
    ps(s, "== Interrupciones de pantalla\n  maestra "); ph(s, m); ps(s, r->maestra ? " (encendida)\n" : " (apagada)\n");
    for (uint32_t p = 0; p < 3; p++) {
        uint32_t b = 0x44400u + p * 0x10u, isr = R(a, b), imr = R(a, b + 4u), iir = R(a, b + 8u), ier = R(a, b + 12u);
        ps(s, "  tuberia "); pc(s, (char)('A' + p)); ps(s, ": ISR "); ph(s, isr); ps(s, " IMR "); ph(s, imr); ps(s, " IIR "); ph(s, iir); ps(s, " IER "); ph(s, ier);
        ps(s, "; retrazado (bit 0): "); ps(s, ier & 1u ? "habilitada" : "sin habilitar"); ps(s, imr & 1u ? ", enmascarada\n" : ", sin mascara\n");
        if ((int)p == r->tub) { r->vbl_hab = (int)(ier & 1u); r->vbl_enm = (int)(imr & 1u); }
    }
}

/* ---------------------------------------------------------------- los registros en crudo */
static const struct { const char *n; uint32_t off; } crudo[] = {
    { "VGACNTRL", 0x41000 }, { "FUSE_STATUS", 0x42000 }, { "FBC_CTL", 0x43208 }, { "FBC_STATUS", 0x43210 },
    { "MASTER_IRQ", 0x44200 }, { "GT_ISR0", 0x44300 }, { "GT_IMR0", 0x44304 }, { "GT_IER0", 0x4430C },
    { "DE_PORT_ISR", 0x44440 }, { "DE_PORT_IMR", 0x44444 }, { "DE_PORT_IER", 0x4444C }, { "DE_MISC_ISR", 0x44460 }, { "DE_MISC_IMR", 0x44464 }, { "DE_MISC_IER", 0x4446C },
    { "PCU_ISR", 0x444E0 }, { "PCU_IMR", 0x444E4 }, { "PCU_IER", 0x444EC },
    { "DISP_ARB_CTL", 0x45000 }, { "DISP_ARB_CTL2", 0x45004 }, { "DBUF_CTL", 0x45008 }, { "WM_LINETIME_A", 0x45270 }, { "WM_LINETIME_B", 0x45274 }, { "WM_LINETIME_C", 0x45278 },
    { "PWR_WELL_BIOS", 0x45400 }, { "PWR_WELL_DRIVER", 0x45404 }, { "PWR_WELL_KVMR", 0x45408 }, { "PWR_WELL_DEBUG", 0x4540C }, { "DC_STATE_EN", 0x45504 },
    { "CDCLK_CTL", 0x46000 }, { "LCPLL1_CTL", 0x46010 }, { "LCPLL2_CTL", 0x46014 }, { "CHICKEN_DCPR_1", 0x46430 }, { "UTIL_PIN_CTL", 0x48400 },
    { "PIPE_CSC_MODE_A", 0x49028 }, { "GAMMA_MODE_A", 0x4A480 }, { "DFSM", 0x51000 },
    { "DDI_BUF_CTL_A", 0x64000 }, { "DDI_BUF_CTL_B", 0x64100 }, { "DDI_BUF_CTL_C", 0x64200 }, { "DDI_BUF_CTL_D", 0x64300 }, { "DDI_BUF_CTL_E", 0x64400 }, { "DP_TP_CTL_A", 0x64040 },
    { "PS_PWR_GATE_1A", 0x68160 }, { "DPLL_CTRL1", 0x6C058 }, { "DPLL_CTRL2", 0x6C05C }, { "DPLL_STATUS", 0x6C060 },
    { "PSR_CTL", 0x6F800 }, { "PSR_AUX_CTL", 0x6F810 }, { "PSR_STATUS", 0x6F840 }, { "PSR_PERF_CNT", 0x6F844 }, { "PSR2_CTL", 0x6F900 }, { "PSR2_STATUS", 0x6F940 },
    { "PIPE_MISC_A", 0x70030 }, { "PIPE_BOTTOM_COLOR_A", 0x70034 }, { "CUR_FBC_CTL_A", 0x700A0 }, { "CUR_WM_TRANS_A", 0x70168 },
    { "PLANE_KEYVAL_1A", 0x70194 }, { "PLANE_KEYMSK_1A", 0x70198 }, { "PLANE_KEYMAX_1A", 0x701A0 }, { "PLANE_SURFLIVE_1A", 0x701AC }, { "PLANE_AUX_DIST_1A", 0x701C0 },
    { "PLANE_WM_1A_1", 0x70244 }, { "PLANE_WM_1A_2", 0x70248 }, { "PLANE_WM_1A_3", 0x7024C }, { "PLANE_WM_1A_4", 0x70250 }, { "PLANE_WM_1A_5", 0x70254 }, { "PLANE_WM_1A_6", 0x70258 }, { "PLANE_WM_1A_7", 0x7025C },
    { "PLANE_WM_TRANS_1A", 0x70268 }, { "PLANE_NV12_BUF_CFG_1A", 0x70278 },
    { "PIPE_MISC_B", 0x71030 }, { "PIPE_MISC_C", 0x72030 },
    { "DMC_PROGRAM_0", 0x80000 }, { "DMC_SSP_BASE", 0x8F074 }, { "DMC_HTP", 0x8F004 },
    { "SFUSE_STRAP", 0xC2014 }, { "SDEISR", 0xC4000 }, { "SDEIMR", 0xC4004 }, { "SDEIIR", 0xC4008 }, { "SDEIER", 0xC400C },
    { "PP_STATUS", 0xC7200 }, { "PP_CONTROL", 0xC7204 }, { "PP_ON_DELAYS", 0xC7208 }, { "PP_OFF_DELAYS", 0xC720C }, { "BLC_PWM_PCH_CTL1", 0xC8250 }, { "BLC_PWM_PCH_CTL2", 0xC8254 },
    { "GT_CORE_STATUS", 0x138060 }, { "GT_RC6_LOCKED", 0x138104 }, { "GT_RC6", 0x138108 }, { "GT_RC6p", 0x13810C }, { "GT_RC6pp", 0x138110 },
    { "GT_PERF_STATUS", 0x145948 }, { "RP_STATE_CAP", 0x145998 },
    /* por debajo de 0x40000: sin despertar el motor pueden leerse a cero */
    { "FORCEWAKE_ACK_RENDER", 0x0D84 }, { "FORCEWAKE_ACK_MEDIA", 0x0D88 }, { "FORCEWAKE_ACK_BLITTER", 0x130044 },
    { "RPNSWREQ", 0xA008 }, { "RPSTAT1", 0xA01C }, { "RP_CONTROL", 0xA024 }, { "RC_CONTROL", 0xA090 }, { "RC_STATE", 0xA094 }, { "PMINTRMSK", 0xA168 }, { "PG_ENABLE", 0xA210 },
};

static void en_crudo(const struct gs_acceso *a, struct sal *s)
{
    ps(s, "== Registros en crudo (nombre, desplazamiento en BAR0, valor)\n");
    for (uint32_t i = 0; i < sizeof crudo / sizeof crudo[0]; i++) { ps(s, "  "); ps(s, crudo[i].n); pc(s, ' '); phn(s, crudo[i].off, 6); ps(s, " = "); ph(s, R(a, crudo[i].off)); ps(s, "\n"); }
}

/* ---------------------------------------------------------------- lo que decide cada paso del plan */
static void resumen(struct sal *s, const struct res *r)
{
    ps(s, "== Resumen para el plan (docs/GRAFICA_PLAN.md)\n");
    ps(s, "  - puntero por hardware: "); ps(s, r->puntero_on ? "YA encendido por el firmware" : "apagado, libre");
    ps(s, (r->cur_buf >> 16) & 0x3FFu ? "; tiene reparto del bufer de pantalla\n" : "; SIN reparto del bufer de pantalla: habra que darselo\n");
    ps(s, "  - planos de la tuberia del panel: 1 "); ps(s, r->plano_on[0] ? "encendido" : "apagado"); ps(s, ", 2 "); ps(s, r->plano_on[1] ? "encendido" : "apagado, libre");
    ps(s, ", 3 "); ps(s, r->plano_on[2] ? "encendido" : "apagado, libre (lo comparte con el puntero)"); ps(s, "\n");
    ps(s, "  - escaladores de esa tuberia: 1 "); ps(s, r->esc_on[0] ? "en uso" : "libre"); ps(s, ", 2 "); ps(s, r->esc_on[1] ? "en uso" : "libre"); ps(s, "\n");
    ps(s, "  - cambio de bufer: la superficie del panel esta "); ps(s, !r->surf_hay ? "sin localizar" : r->surf_reservada ? "en la memoria reservada" : "fuera de la memoria reservada");
    ps(s, "; tabla de "); pd(s, r->gtt_mb); ps(s, " MiB, reservada de "); pd(s, r->robada_mb); ps(s, " MiB\n");
    ps(s, "  - retrazado por interrupcion: maestra "); ps(s, r->maestra ? "encendida" : "apagada"); ps(s, ", la del panel "); ps(s, r->vbl_hab ? "habilitada" : "sin habilitar"); ps(s, r->vbl_enm ? " y enmascarada\n" : " y sin mascara\n");
    ps(s, "  - ahorro: reposo del motor "); ps(s, r->rc6_avanza ? "SI (el contador avanza)" : "NO se ve"); ps(s, ", FBC "); ps(s, r->fbc ? "si" : "no"); ps(s, ", PSR "); ps(s, r->psr ? "si" : "no");
    ps(s, ", PSR2 "); ps(s, r->psr2 ? "si" : "no"); ps(s, ", estados DC "); ps(s, r->dc ? "si" : "no"); ps(s, ", firmware DMC "); ps(s, r->dmc ? "si" : "no"); ps(s, "\n");
}

uint32_t gpu_sonda_texto(const struct gs_acceso *a, const struct gs_pantalla *pt, char *o, uint32_t cap)
{
    struct sal s = { o, cap, 0 }; struct res r = { 0 };
    static const struct gs_pantalla nada;
    if (!pt) pt = &nada;
    ps(&s, "SOMA: sonda de la grafica (SOMA_1600_GPU_SONDA). Solo lectura: no se ha escrito ningun registro.\n");
    if (dispositivo(a, &s, &r) == 0) {
        memoria(a, &s, &r);
        pantalla(a, pt, &s, &r);
        planos(a, &s, &r);
        escaladores(a, &s, &r);
        ahorro(a, &s, &r);
        interrupciones(a, &s, &r);
        resumen(&s, &r);
        en_crudo(a, &s);
    }
    ps(&s, "-- fin de la sonda --\n");
    fin(&s);
    return s.p;
}

uint32_t gpu_sonda_lee_texto(const struct gs_acceso *a, uint32_t off, uint32_t n, char *o, uint32_t cap)
{
    struct sal s = { o, cap, 0 };
    if (!n) n = 1;
    if (n > 64u) n = 64u;
    if ((off & 3u) || off >= GS_REG_MAX) ps(&s, "pantalla grafica lee: el desplazamiento va en hexadecimal, multiplo de 4 y por debajo de 0x200000\n");
    else for (uint32_t i = 0; i < n && off + i * 4u < GS_REG_MAX; i++) { ps(&s, "  "); phn(&s, off + i * 4u, 6); ps(&s, " = "); ph(&s, R(a, off + i * 4u)); ps(&s, "\n"); }
    fin(&s);
    return s.p;
}

#ifndef GPU_SONDA_PRUEBA
/* ================================================================ los accesos de verdad */
#include "pci.h"
#include "console.h"
#include "thread.h"
#include "acpi_sys.h"
#include "bootfb.h"
#include "barrido.h"
#include "usbdisk.h"
#include "fs.h"
#include "mem.h"

/* BAR0 se proyecta pagina a pagina segun se pide (unas 40 paginas en total), y cada una se recuerda: nunca se lee fuera de lo proyectado */
#define PAGS 128
static struct { uint32_t pag; volatile uint8_t *p; } g_pag[PAGS];
static int g_npag, g_mirado;
static uint64_t g_bar;

static void k_busca(void)
{
    if (g_mirado) return;
    g_mirado = 1;
    uint32_t rc = pci_config_read32(0, 2, 0, 0x08), cmd = pci_config_read32(0, 2, 0, 0x04), lo = pci_config_read32(0, 2, 0, 0x10);
    if (pci_vendor_id(0, 2, 0) != 0x8086 || (rc >> 24) != 0x03u || !(cmd & 2u) || (lo & 1u)) return;
    uint64_t bar = lo & ~0xFull;
    if (((lo >> 1) & 3u) == 2u) bar |= (uint64_t)pci_config_read32(0, 2, 0, 0x14) << 32;
    g_bar = bar;
}
static volatile uint8_t *k_pagina(uint32_t off)                        /* off dentro de BAR0 (16 MiB) */
{
    k_busca();
    if (!g_bar || off >= 0x1000000u) return 0;
    uint32_t pag = off >> 12;
    for (int i = 0; i < g_npag; i++) if (g_pag[i].pag == pag) return g_pag[i].p;
    if (g_npag >= PAGS) return 0;
    volatile uint8_t *p = (volatile uint8_t *)acpi_sys_map_mmio(g_bar + ((uint64_t)pag << 12), 4096);
    if (!p) return 0;
    g_pag[g_npag].pag = pag; g_pag[g_npag].p = p; g_npag++;
    return p;
}
static uint32_t k_pci(void *c, uint32_t dev, uint32_t off) { (void)c; return pci_config_read32(0, (uint8_t)dev, 0, (uint8_t)off); }
static uint32_t k_reg(void *c, uint32_t off)
{
    (void)c;
    if ((off & 3u) || off >= GS_REG_MAX) return 0;
    volatile uint8_t *p = k_pagina(off);
    return p ? *(volatile uint32_t *)(p + (off & 0xFFFu)) : 0;
}
static uint64_t k_gtt(void *c, uint32_t i)
{
    (void)c;
    if (i >= 0x100000u) return 0;                                      /* la mitad alta de BAR0: 8 MiB de entradas de 8 bytes */
    volatile uint8_t *p = k_pagina(0x800000u + i * 8u);
    return p ? *(volatile uint64_t *)(p + ((i * 8u) & 0xFFFu)) : 0;
}
static void k_espera(void *c, uint32_t ms) { (void)c; thread_sleep(ms); }
static const struct gs_acceso k_acc = { k_pci, k_reg, k_gtt, k_espera, 0 };

uint32_t gpu_sonda_informe(char *o, uint32_t cap)
{
    struct gs_pantalla pt = { 0 };
    const struct bootfb_info *fb = bootfb_get();
    const struct barrido_info *b = barrido_estado();
    if (fb && fb->valid) { pt.ancho = fb->width; pt.alto = fb->height; pt.bpp = fb->bpp; pt.fb_fis = fb->addr; }
    if (b && b->ok) { pt.barrido_ok = 1; pt.tuberia = b->tuberia; pt.cuadro_us = b->cuadro_us; pt.lineas_tot = b->totales; pt.lineas_act = b->activas; }
    return gpu_sonda_texto(&k_acc, &pt, o, cap);
}
uint32_t gpu_sonda_lee(uint32_t off, uint32_t n, char *o, uint32_t cap) { return gpu_sonda_lee_texto(&k_acc, off, n, o, cap); }

/* guardado en segundo plano, como el informe de arranque (bootdiag.c) */
static volatile int g_busy;
static const char *g_estado = "aun no se ha generado";
static void guarda(void *arg)
{
    (void)arg;
    const uint32_t cap = 24u * 1024u;
    char *buf = (char *)kmalloc(cap);
    if (!buf) { g_estado = "sin memoria para el informe"; g_busy = 0; return; }
    uint32_t n = gpu_sonda_informe(buf, cap);
    const char *why = "";
    int usb = usbdisk_bootfile_write("GRAFICA.TXT", buf, n, &why);
    int v = vfs_write("/grafica.txt", buf, n);
    if (v < 0) { vfs_create("/grafica.txt", ""); v = vfs_write("/grafica.txt", buf, n); }
    int us = vfs_write("/usuario/GRAFICA.TXT", buf, n);              /* SOMA_1608_INFORMES: y en la unidad USUARIO, como el banco */
    if (us < 0) { vfs_create("/usuario/GRAFICA.TXT", ""); us = vfs_write("/usuario/GRAFICA.TXT", buf, n); }
    if (usb != 0 && us >= 0) g_estado = "en GRAFICA.TXT de la unidad USUARIO del pendrive";
    else g_estado = usb == 0 ? (v >= 0 ? "en GRAFICA.TXT del pendrive y /grafica.txt" : "en GRAFICA.TXT del pendrive")
                        : v >= 0 ? "solo en /grafica.txt (no en el pendrive)" : "no se pudo guardar";
    if (usb != 0) { kprint("[GRAFICA] pendrive: "); kprint(why); kprint("\n"); }
    kprint("[GRAFICA] sonda guardada: "); kprint(g_estado); kprint("\n");
    kfree(buf);
    g_busy = 0;
}
int gpu_sonda_ocupada(void) { return g_busy; }
void gpu_sonda_guarda_async(void)
{
    if (g_busy) return;
    g_busy = 1; g_estado = "generando...";
    if (!thread_create("gpu_sonda", guarda, 0)) { g_busy = 0; g_estado = "no se pudo lanzar el guardado"; }
}
const char *gpu_sonda_estado(void) { return g_estado; }
#endif
