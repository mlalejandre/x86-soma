/* SOMA_1411_NEOGEO_ESTUDIO: la parte de Consolas del estudio de juegos de Neo Geo (incluido en md_app.c, tras md_proyecto.inc; ver neo_juego.h) */
#include "neo_juego.h"
/* ---------------------------------------------------------------- lo que ve el estudio */
void nj_estado(struct nj_estado *e)
{
    md_app_init(); memset(e, 0, sizeof *e);
    e->puesto = g_nj_on; e->sonido = g_sonido; e->seq = g_seq;
    if (!g_nj_on) return;
    e->jugando = g_jugando; e->pausa = g_pausa; e->cargando = g_orden == O_CARGA || g_orden == O_NJ_VIVO || g_ocupado; e->fps = g_fps;
    e->cuadro = g_nj_cua; e->primero = g_nj_ini; e->ultimo = g_nj_ult; e->repite = g_nj_rep > g_nj_cua && !g_pausa;
    e->medida = g_insp; e->med = g_insp_m;
    if (g_nj_hay_ram) { e->hay_cpu = 1; e->pc = g_nj_cpu.pc; e->sr = g_nj_cpu.sr; for (int i = 0; i < 8; i++) { e->d[i] = g_nj_cpu.d[i]; e->a[i] = g_nj_cpu.a[i]; } }
    if (g_msg[0] && g_msg_err) { cpy(e->aviso, g_msg, sizeof e->aviso); e->aviso_mal = 1; }
}
uint32_t nj_tick(int mando)
{
    md_app_init();
    uint64_t ahora = timer_get_uptime_ms();
    mandos_carga();
    uint32_t f0 = mandos_funciones_jugador(0), f1 = mandos_funciones_jugador(1), f = f0 | f1;
    if (g_msg[0] && ahora - g_msg_t > 8000u) g_msg[0] = 0;
    g_teclado_juego = 0;
    if (!g_nj_on) return f;                                              /* lo que haya en marcha es de la Juegoteca: se queda parado */
    g_ult_tick = ahora;
    if (mando && g_jugando && !g_pausa) { lee_mando(); g_pad[0] = mf_a_eb(f0); g_pad[1] = mf_a_eb(f1); f &= 1u << MF_PAUSA; }
    else { g_botones = 0; g_pad[0] = g_pad[1] = 0; }
    for (int i = 0; i < 256; i++) g_ant[i] = (uint8_t)pulsada((uint8_t)i);
    return f;
}
int nj_pinta(int x, int y, int w, int h, int r[4])
{
    if (!g_nj_on || !g_jugando || !g_frente) return 0;
    int dh = h, dw = dh * 4 / 3; if (dw > w) { dw = w; dh = dw * 3 / 4; }
    int dx = x + (w - dw) / 2, dy = y + (h - dh) / 2;
    int k1 = dw > EF_MAX_W ? dw * 1024 / EF_MAX_W : 1024, k2 = dh > EF_MAX_H ? dh * 1024 / EF_MAX_H : 1024, k = k1 > k2 ? k1 : k2;
    g_dest_w = dw * 1024 / k; g_dest_h = dh * 1024 / k; g_img_y = dy; g_img_x = dx; g_img_w = dw;
    frente_cierra(); blit_juego(dx, dy, dw, dh); frente_abre();
    if (r) { r[0] = dx; r[1] = dy; r[2] = dw; r[3] = dh; }
    return 1;
}
void nj_orden(int o, uint32_t v)
{
    if (o == NJ_SONIDO) { g_sonido = v != 0; return; }
    if (o == NJ_MIDE) { g_insp = v != 0; return; }
    if (!g_nj_on) return;
    switch (o) {
    case NJ_PAUSA: g_pausa = 1; break;
    case NJ_SIGUE: if (g_nj_cua < g_nj_ult && g_nj_rep <= g_nj_cua) g_nj_rep = 0; g_pausa = 0; break;
    case NJ_REPITE: g_nj_rep = g_nj_ult; g_pausa = 0; break;
    case NJ_PASO: g_orden = O_NJ_PASO; break;
    case NJ_IR: g_nj_arg = v; g_pausa = 1; g_orden = O_NJ_IR; break;
    case NJ_REINICIA: nj_olvida(); g_pausa = 0; g_orden = O_REINICIO; break;
    case NJ_PARA: g_orden = O_PARA; break;
    default: break;
    }
}
void nj_abre(const char *neo, int vivo)
{
    md_app_init();
    if (g_jugando && !g_nj_on) vivo = 0;
    if (!g_njb) { g_njb = (uint32_t (*)[2])kmalloc(NJ_ENT * sizeof *g_njb); if (g_njb) memset(g_njb, 0, NJ_ENT * sizeof *g_njb); }
    if (vivo && g_jugando) { cpy(g_ruta_pedida, neo, sizeof g_ruta_pedida); g_ult_tick = timer_get_uptime_ms(); g_nj_arg = vivo > 1; /* SOMA_1414_NEOGEO_MUSICA */ g_orden = O_NJ_VIVO; ++g_ver; return; }
    nj_olvida(); g_nj_hay_ram = 0; g_nj_vivo = 0;
    md_app_abre(neo); g_nj_on = 1; g_pausa = 0; g_guia_t = 0;
}
/* SOMA_1419_NEOGEO_DEPURADOR */
void nj_depura(const uint32_t *cor, uint32_t nc, const uint32_t *para, uint32_t np)
{
    if (nc > NGD_MAX) nc = NGD_MAX;
    if (np > NGD_PARA) np = NGD_PARA;
    if (g_nd.pide) for (int i = 0; i < 40 && g_nd.pide; i++) thread_sleep(1);
    if (!g_nd.cor) { g_nd.cor = (uint32_t *)kmalloc((NGD_MAX + 1) * 4u); g_nd.cic = (uint32_t *)kmalloc((NGD_MAX + 2) * 4u); g_nd.vec = (uint32_t *)kmalloc((NGD_MAX + 2) * 4u); if (!g_nd.cor || !g_nd.cic || !g_nd.vec) return; }
    g_nd.on = 0; g_nd.nc = nc; g_nd.np = np; if (nc) memcpy(g_nd.cor, cor, (nc + 1) * 4u);
    for (uint32_t i = 0; i < np; i++) g_nd.para[i] = para[i];
    g_nd.hay = 0; g_nd.foto = 0; __atomic_store_n(&g_nd.pide, 1, __ATOMIC_RELEASE); if (g_pausa && !g_orden) g_orden = O_NJ_PON;
}
int nj_perfil(uint32_t *cic, uint32_t *vec, uint32_t nc, uint32_t *cuadros)
{
    if (!__atomic_load_n(&g_nd.hay, __ATOMIC_ACQUIRE) || nc != g_nd.nc) return 0;
    memcpy(cic, g_nd.cic, (nc + 2) * 4u); memcpy(vec, g_nd.vec, (nc + 2) * 4u); *cuadros = g_nd.cua; g_nd.hay = 0; return 1;
}
int nj_foto(struct ngd_foto *f, uint8_t *ram) { if (!__atomic_load_n(&g_nd.foto, __ATOMIC_ACQUIRE) || !g_nd.ram) return 0; *f = g_nd.f; memcpy(ram, g_nd.ram, 65536); g_nd.foto = 0; return 1; }
/* SOMA_1426_NEOGEO_PASOS */
void nj_paso(int modo) { if (!g_nj_on || !g_jugando) return; g_nd.modo = (uint32_t)modo; g_nd.foto = 0; g_pausa = 1; g_orden = O_NJ_DPASO; }
void nj_vigila(uint32_t dir, int bytes) { g_nd.v_dir = dir & 0xFFFFu; g_nd.v_n = bytes == 1 || bytes == 2 || bytes == 4 ? (uint32_t)bytes : 0; __atomic_store_n(&g_nd.vig, 1, __ATOMIC_RELEASE); if (g_pausa && !g_orden) g_orden = O_NJ_PON; }
int nj_video(uint16_t *vram, uint16_t *pal, uint32_t *reg) { if (!__atomic_load_n(&g_nj_hay_video, __ATOMIC_ACQUIRE) || !g_nj_vram) return 0; memcpy(vram, g_nj_vram, 0x8800 * 2); memcpy(pal, g_nj_pal, 8192); if (reg) { reg[0] = g_nj_vreg[0]; reg[1] = g_nj_vreg[1]; reg[2] = g_nj_vreg[2]; } return 1; }
void nj_mira(int si) { g_nj_mira = si; }
int nj_ram(uint8_t *o) { if (!g_nj_hay_ram || !g_nj_ram) return 0; memcpy(o, g_nj_ram, 65536); return 1; }
void nj_ram_pon(uint32_t dir, uint32_t v, int bytes)
{
    if (!g_nj_on || g_nj_pon_e - g_nj_pon_s >= 8u || (bytes != 1 && bytes != 2 && bytes != 4)) return;
    struct nj_pon *p = &g_nj_pon[g_nj_pon_e % 8u]; p->dir = dir & 0xFFFFu; p->v = v; p->n = bytes; g_nj_pon_e++; g_orden = O_NJ_PON;
}

/* ---------------------------------------------------------------- los trabajos */
static uint64_t g_nj_t0;
const char *nj_base(void) { return py_base(); }
const char *nj_base_des(void) { return dc_base(); }                          /* SOMA_1434_NEOGEO_DESMONTADO */
int nj_trabaja(int op, const char *carpeta, const char *nombre, const char *plantilla)
{
    md_app_init();
    if (g_dc.estado == 1 || op < 3 || op > 6) return 0;
    if (g_dc.prev) kfree(g_dc.prev);
    memset(&g_dc, 0, sizeof g_dc);
    cpy(g_dc.titulo, nombre, sizeof g_dc.titulo); cpy(g_dc.carpeta, carpeta, sizeof g_dc.carpeta); g_dc.consola = JT_NG; g_dc.sis = DECO_NG; g_dc.cat = g_dc.lib = -1; g_dc.estudio = 1;
    if (plantilla) cpy(g_dc.plantilla, plantilla, sizeof g_dc.plantilla);
    if (g_modo == MO_DECO) g_modo = MO_BIBLIO;
    g_nj_t0 = timer_get_uptime_ms();
    return dc_empieza(op);
}
void nj_cancela(void) { if (g_dc.estudio && g_dc.estado == 1) g_dc.cancelar = 1; }   /* SOMA_1417 */
int nj_trabajo(int *pct, struct nj_res *r)
{
    if (!g_dc.estudio) return 0;
    int e = __atomic_load_n(&g_dc.estado, __ATOMIC_ACQUIRE);
    if (pct) *pct = g_dc.pct;
    if (e == 1) return 1;
    if (e != 2) return 0;
    g_dc.estado = 3;
    if (r) { memset(r, 0, sizeof *r); r->op = g_dc.op; r->r = g_dc.r; cpy(r->err, g_dc.err, sizeof r->err); r->instrucciones = g_dc.cuenta[1]; r->tam = g_dc.cuenta[13]; r->avisos = g_dc.cambios; r->ms = (uint32_t)(timer_get_uptime_ms() - g_nj_t0); }
    return 2;
}
