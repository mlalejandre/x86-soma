/* SOMA_1411_NEOGEO_ESTUDIO: volver atras y repetir (incluido en md_app.c, antes de x_cuadro; ver neo_juego.h y md_estudio.inc). El hilo de la consola es el de siempre; aqui se
 * apuntan los botones de cada cuadro y, cada NJ_CADA, una partida entera: con eso se vuelve a cualquier cuadro de los ultimos NJ_EST
 * segundos (la partida anterior y, sin pintar, los cuadros que faltan) y se repite lo jugado, tambien con el cartucho recien cambiado. */
#define NJ_CADA 60u
#define NJ_EST  60u
#define NJ_ENT  (NJ_CADA * (NJ_EST + 1u))
static uint8_t *g_nje[NJ_EST]; static uint32_t g_nje_n[NJ_EST], g_nje_c[NJ_EST];   /* las partidas: sus bytes y su cuadro + 1 (0: nada) */
static uint32_t (*g_njb)[2];                                              /* los botones de cada cuadro */
static volatile uint32_t g_nj_cua, g_nj_ult, g_nj_rep, g_nj_ini, g_nj_arg;
static volatile int g_nj_mira, g_nj_hay_ram, g_nj_vivo;
static uint8_t *g_nj_ram; static struct { uint32_t pc, sr, d[8], a[8]; } g_nj_cpu;
struct nj_pon { uint32_t dir, v; int n; }; static struct nj_pon g_nj_pon[8]; static volatile uint32_t g_nj_pon_e, g_nj_pon_s;

static int x_cuadro(int dibuja);
static int estado_mete(uint8_t *b, uint32_t k)                            /* 0 bien */
{
#ifdef EMU_REMOTO
    for (uint32_t off = 0; k && k <= EMU_EST_MAX && off < k; ) {
        uint32_t n = k - off > EMU_BUF_MAX ? EMU_BUF_MAX : k - off;
        r_cp(EMU_BUF_OFF, b + off, n, 1);
        if (r_orden(EMU_C_CARGA_EST, n, off, k, 0, 0) || g_rctl->r[0] != 0) return -1;
        off += n;
        if (off == k) return 0;
    }
    return -1;
#else
    return S->estado_carga(E, b, k);
#endif
}
static void nj_olvida(void) { for (uint32_t i = 0; i < NJ_EST; i++) g_nje_c[i] = 0; g_nj_cua = g_nj_ult = g_nj_rep = g_nj_ini = 0; }
static int nj_vale(void) { return g_nj_on && S == &EMU_NG && g_njb; }
static void nj_saca_ram(const uint8_t *b, uint32_t k)
{
    if (!g_nj_ram) g_nj_ram = (uint8_t *)kmalloc(65536);
    if (!g_nj_ram || k < 8 + sizeof(struct m68k) || k < 8 + offsetof(struct ng, ram) + 65536) return;
    struct m68k c; memcpy(&c, b + 8 + offsetof(struct ng, cpu), sizeof c); memcpy(g_nj_ram, b + 8 + offsetof(struct ng, ram), 65536);
    g_nj_cpu.pc = c.pc; g_nj_cpu.sr = c.sr; for (int i = 0; i < 8; i++) { g_nj_cpu.d[i] = c.d[i]; g_nj_cpu.a[i] = c.a[i]; }
    g_nj_hay_ram = 1;
}
static void nj_mira_ahora(void) { uint32_t k = 0; uint8_t *b = estado_saca(&k); if (b) { nj_saca_ram(b, k); kfree(b); } }
static void nj_aplica_pon(void)
{
    uint32_t k = 0; uint8_t *b = g_jugando && S == &EMU_NG ? estado_saca(&k) : 0; if (!b) return;
    if (k >= 8 + offsetof(struct ng, ram) + 65536) {
        uint8_t *m = b + 8 + offsetof(struct ng, ram);
        while (g_nj_pon_s != g_nj_pon_e) { struct nj_pon *p = &g_nj_pon[g_nj_pon_s % 8u]; for (int i = 0; i < p->n; i++) m[(p->dir + (uint32_t)i) & 0xFFFFu] = (uint8_t)(p->v >> (8 * (p->n - 1 - i))); g_nj_pon_s++; }
        (void)estado_mete(b, k); nj_saca_ram(b, k);
    }
    kfree(b);
}
/* SOMA_1419_NEOGEO_DEPURADOR: lo que pide el estudio (nj_depura) se pone en marcha aqui, en el hilo de la consola; lo medido se recoge dos veces por
 * segundo, y al pasar por un punto de parada, el juego se para y la foto queda en g_nd */
static struct ng_dep *g_nd_l;
static void nd_pon(void)
{
    g_nd.pide = 0; g_nd.on = 0; if (!g_jugando || S != &EMU_NG || (!g_nd.nc && !g_nd.np && !g_nd_l)) return;
#ifdef EMU_REMOTO
    if (g_nd.nc) r_cp(EMU_BUF_OFF, (uint8_t *)g_nd.cor, (g_nd.nc + 1) * 4u, 1);
    if (g_nd.np) r_cp(EMU_BUF_OFF + (g_nd.nc ? g_nd.nc + 1 : 0) * 4u, (uint8_t *)g_nd.para, g_nd.np * 4u, 1);
    if (r_orden(EMU_C_DEPURA, 1, g_nd.nc, g_nd.np, 0, 0) || !g_rctl->r[0]) return;
#else
    if (!g_nd_l && !(g_nd_l = (struct ng_dep *)kmalloc(sizeof *g_nd_l))) return;
    ngd_pon((struct ng *)E, g_nd_l, g_nd.cor, g_nd.nc, g_nd.para, g_nd.np);
#endif
    g_nd.on = g_nd.nc || g_nd.np; g_nd.cont = 0;
}
static void nd_lee(void)
{
    if (!g_nd.cic || g_nd.hay) return;
#ifdef EMU_REMOTO
    if (r_orden(EMU_C_DEPURA, 2, 0, 0, 0, 0) || (uint32_t)g_rctl->r[0] != g_nd.nc) return;
    uint32_t c = (uint32_t)g_rctl->r[1], k = (g_nd.nc + 2) * 4u; r_cp(EMU_BUF_OFF, (uint8_t *)g_nd.cic, k, 0); r_cp(EMU_BUF_OFF + k, (uint8_t *)g_nd.vec, k, 0); g_nd.cua = c;
#else
    if (!g_nd_l || g_nd_l->nc != g_nd.nc) return;
    memcpy(g_nd.cic, g_nd_l->cic, (g_nd.nc + 2) * 4u); memcpy(g_nd.vec, g_nd_l->vec, (g_nd.nc + 2) * 4u); g_nd.cua = (uint32_t)((struct ng *)E)->cuadros - g_nd_l->cua0; ngd_cero((struct ng *)E, g_nd_l);
#endif
    __atomic_store_n(&g_nd.hay, 1, __ATOMIC_RELEASE);
}
static void nd_tras_cuadro(void)                                          /* tras cada cuadro que se ve */
{
    if (!g_nj_on) return;
    if (g_nd.pide) nd_pon();
    if (!g_nd.on) return;
    if (g_nd.nc && ++g_nd.cont >= 30u) { g_nd.cont = 0; nd_lee(); }
    if (!g_nd.np || g_nd.foto) return;
#ifdef EMU_REMOTO
    if (!g_rctl->depura) return;
    if (!g_nd.ram && !(g_nd.ram = (uint8_t *)kmalloc(65536))) return;
    if (r_orden(EMU_C_DEPURA, 3, 0, 0, 0, 0) || !g_rctl->r[0]) return;
    r_cp(EMU_BUF_OFF, (uint8_t *)&g_nd.f, sizeof g_nd.f, 0); r_cp(EMU_BUF_OFF + sizeof g_nd.f, g_nd.ram, 65536, 0);
#else
    if (!g_nd_l || !g_nd_l->hay) return;
    if (!g_nd.ram && !(g_nd.ram = (uint8_t *)kmalloc(65536))) return;
    g_nd.f = g_nd_l->f; memcpy(g_nd.ram, g_nd_l->ram, 65536); g_nd_l->hay = 0;
#endif
    g_pausa = 1; __atomic_store_n(&g_nd.foto, 1, __ATOMIC_RELEASE);
}
/* antes de cada cuadro: la partida, si toca, y los botones (los de ahora o los que se apuntaron) */
static void nj_antes(uint32_t *b0, uint32_t *b1)
{
    if (!nj_vale()) return;
    if (g_nj_pon_s != g_nj_pon_e) nj_aplica_pon();
    uint32_t c = g_nj_cua, r = c % NJ_CADA;
    if (!r) {
        uint32_t i = c / NJ_CADA % NJ_EST;
        if (!(g_nj_rep > c && g_nje_c[i] == c + 1) || g_nj_vivo) {
            if (g_nje[i]) kfree(g_nje[i]);
            g_nje_c[i] = 0; g_nje_n[i] = 0; g_nje[i] = estado_saca(&g_nje_n[i]); if (g_nje[i]) g_nje_c[i] = c + 1;
            uint32_t v = c / NJ_CADA >= NJ_EST ? (c / NJ_CADA - NJ_EST + 1) * NJ_CADA : 0; if (g_nj_ini < v) g_nj_ini = v;
        }
    }
    uint32_t *e = g_njb[c % NJ_ENT];
    if (c < g_nj_rep) { *b0 = e[0]; *b1 = e[1]; } else { g_nj_rep = 0; g_nj_vivo = 0; e[0] = *b0; e[1] = *b1; g_nj_ult = c + 1; }
    g_nj_cua = c + 1;
    if (g_nj_mira && c % 10u == 5u) nj_mira_ahora();
}
/* al cuadro t: el estado de cuando se habian hecho t cuadros */
static void nj_ve_a(uint32_t t)
{
    if (!nj_vale() || !g_nj_ult) return;
    if (t < g_nj_ini + 1) t = g_nj_ini + 1;
    if (t > g_nj_ult) t = g_nj_ult;
    uint32_t c = (t - 1) / NJ_CADA * NJ_CADA, i = c / NJ_CADA % NJ_EST;
    if (g_nje_c[i] != c + 1 || !g_nje[i] || estado_mete(g_nje[i], g_nje_n[i])) return;
    g_nj_cua = c; g_nj_rep = g_nj_ult;
    while (g_nj_cua < t) if (x_cuadro(g_nj_cua + 1 == t) < 0) break;
    g_nj_rep = g_nj_cua; if (g_nd.np) g_nd.pide = 1;                     /* SOMA_1419: lo que se haya cruzado por el camino no cuenta */
    nj_mira_ahora();
}
static void nj_ordena(int o)
{
    switch (o) {
    case O_NJ_IR: if (g_jugando) { g_pausa = 1; nj_ve_a(g_nj_arg); } break;
    case O_NJ_PASO: if (g_jugando) { g_pausa = 1; if (g_nj_cua < g_nj_ult) g_nj_rep = g_nj_ult; (void)x_cuadro(1); nd_tras_cuadro(); g_nj_rep = g_nj_cua; nj_mira_ahora(); } break;
    case O_NJ_PON: nj_aplica_pon(); if (g_nd.pide) nd_pon(); break;
    case O_NJ_VIVO: {                                                    /* otro cartucho, la misma partida */
        uint32_t k = 0; uint8_t *b = g_jugando && S == &EMU_NG ? estado_saca(&k) : 0;
        int pa = g_pausa, son = (int)g_nj_arg; carga_rom(); g_nd.pide = g_nd.nc || g_nd.np; g_pausa = pa;
        if (b && son) { ng_estado_z80_nuevo(b, k); nj_olvida(); }          /* SOMA_1414: con otro sonido, lo de antes ya no se puede repetir */
        if (b) { if (g_jugando && !estado_mete(b, k)) { g_nj_vivo = 1; if (g_pausa) nj_ve_a(g_nj_cua); } else nj_olvida(); kfree(b); }
        else nj_olvida();
        break; }
    default: break;
    }
}

