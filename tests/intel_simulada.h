/* SOMA_1616_INTEL_PUNTERO: la grafica simulada de las pruebas del controlador de la Intel (1614 en adelante), con los valores del GRAFICA.TXT
 * del T480s. Incluir DESPUES de pc_intel.c. Lo que se pide surte efecto en el retrazado siguiente, como en la de verdad:
 *   - PLANE_SURF -> PLANE_SURFLIVE;
 *   - el puntero: CTL y POS esperan a que se escriba BASE; BASE -> CUR_SURFLIVE;
 *   - `hambre` se enciende si un plano encendido no tiene bloques, si comparte los de otro o si su marca de agua no cabe en ellos. */
enum { ENT = 65536 };
struct maq {
    uint32_t pci2[64]; struct { uint32_t off, v; } reg[128]; int nreg; uint64_t gtt[ENT];
    int escr_reg, escr_gtt, sordo, vaciada; uint64_t us; uint32_t pedida, viva; uint64_t cuadro;
    uint32_t pla[8], viva2, viva2_surf; int pla_sordo, esc_mal;          /* SOMA_1617: el plano 2 armado (ctl, tamano, paso, surf, ps_ctrl, win_pos, win_sz) y vivo */
    uint32_t cur_base, cur_ctl, cur_pos, viva_base, viva_ctl, viva_pos; int cur_sordo, hambre, hambres;   /* armado y vivo */
};
static uint32_t *reg(struct maq *m, uint32_t off) { for (int i = 0; i < m->nreg; i++) if (m->reg[i].off == off) return &m->reg[i].v; m->reg[m->nreg].off = off; m->reg[m->nreg].v = 0; return &m->reg[m->nreg++].v; }
/* los bloques de cada plano encendido, sin huecos ni pisarse, y la marca de agua por debajo de lo repartido */
static int bien_repartido(struct maq *m)
{
    uint32_t de[4], a[4], wm[4]; int n = 0;
    for (uint32_t k = 0; k < 3; k++) if (k == 1 ? m->viva2 >> 31 : *reg(m, PLANE_CTL + k * 0x100u) >> 31) { const uint32_t c = *reg(m, PLANE_BUF_CFG + k * 0x100u), w = *reg(m, 0x70240u + k * 0x100u); de[n] = c & 0x3FFu; a[n] = (c >> 16) & 0x3FFu; wm[n++] = w; }
    if (m->viva_ctl & 0x27u) { const uint32_t c = *reg(m, CUR_BUF_CFG); de[n] = c & 0x3FFu; a[n] = (c >> 16) & 0x3FFu; wm[n++] = *reg(m, CUR_WM0); }
    for (int i = 0; i < n; i++) {
        if (a[i] <= de[i] || a[i] >= 892u || !(wm[i] >> 31) || (wm[i] & 0xFFFu) + 1u > a[i] - de[i] + 1u) return 0;
        for (int j = 0; j < i; j++) if (de[i] <= a[j] && de[j] <= a[i]) return 0;
    }
    return 1;
}
static void panel(struct maq *m)
{
    const uint64_t c = m->us / 16670u;
    if (c == m->cuadro) return;
    m->cuadro = c;
    if (!m->sordo) m->viva = m->pedida;
    if (!m->pla_sordo) {
        m->viva2 = m->pla[0]; m->viva2_surf = m->pla[3];
        /* los dos escaladores a la vez solo si el 1 no esta en alta calidad; el plano 2, siempre con el suyo; y no se encoge */
        if ((m->viva2 >> 31) && (!(m->pla[4] >> 31) || ((m->pla[4] >> 25) & 7u) != 2u || ((*reg(m, PS_CTRL) >> 31) && ((*reg(m, PS_CTRL) >> 28) & 3u) == 1u)
            || (m->pla[6] >> 16) < (m->pla[1] & 0xFFFFu) + 1u || (m->pla[6] & 0xFFFFu) < (m->pla[1] >> 16) + 1u || (m->pla[5] >> 16) + (m->pla[6] >> 16) > 1920u || (m->pla[5] & 0xFFFFu) + (m->pla[6] & 0xFFFFu) > 1080u
            || m->pla[2] * 64u < ((m->pla[1] & 0xFFFFu) + 1u) * 4u)) m->esc_mal++;
        if ((m->viva2 >> 31)) for (uint32_t i = m->viva2_surf / 4096u, n = m->pla[2] * 64u * ((m->pla[1] >> 16) + 1u) / 4096u + 130u; n; i++, n--) if (!(m->gtt[i] & 1u)) { m->esc_mal++; break; }   /* lo que lee y lo que lee por delante, puesto en la tabla */
    }
    if (!m->cur_sordo) { m->viva_base = m->cur_base; m->viva_ctl = m->cur_ctl; m->viva_pos = m->cur_pos; }
    if (!bien_repartido(m) || m->hambre) { m->hambres++; if (!(*reg(m, DE_PIPE_IMR) >> 31)) *reg(m, DE_PIPE_IIR) |= 0x80000000u; }
}
static uint32_t f_pci(void *c, uint32_t dev, uint32_t off) { struct maq *m = c; return dev == 2 ? m->pci2[(off & 0xFCu) >> 2] : 0xFFFFFFFFu; }
static uint32_t f_lee(void *c, uint32_t off) { struct maq *m = c; panel(m); return off == PLANE_SURFLIVE ? (m->viva | 0x20u) : off == CUR_SURFLIVE ? m->viva_base : off == PLANE_SURFLIVE + PLANE2 ? m->viva2_surf : *reg(m, off); }   /* 0x20: asi lo leyo la sonda en el portatil */
static void f_pon(void *c, uint32_t off, uint32_t v) { struct maq *m = c; panel(m); if (off == GFX_FLSH_CNTL) m->vaciada++; else m->escr_reg++; if (off == DE_PIPE_IIR) { *reg(m, off) &= ~v; return; }   /* escribir un 1 lo borra */
    *reg(m, off) = v; if (off == PLANE_SURF) m->pedida = v;
    if (off == PLANE_SURF + PLANE2) { m->pla[0] = *reg(m, PLANE_CTL + PLANE2); m->pla[1] = *reg(m, PLANE_SIZE + PLANE2); m->pla[2] = *reg(m, PLANE_STRIDE + PLANE2); m->pla[3] = v; m->pla[4] = *reg(m, PS_CTRL + PS2); m->pla[5] = *reg(m, PS_WIN_POS + PS2); m->pla[6] = *reg(m, PS_WIN_SZ + PS2); }
    if (off == CUR_BASE) { m->cur_base = v; m->cur_ctl = *reg(m, CUR_CTL); m->cur_pos = *reg(m, CUR_POS); } }
static uint64_t f_gtt(void *c, uint32_t i) { struct maq *m = c; return i < ENT ? m->gtt[i] : 1; }
static void f_gtt_pon(void *c, uint32_t i, uint64_t v) { struct maq *m = c; m->escr_gtt++; if (i < ENT) m->gtt[i] = v; }
static void f_espera(void *c, uint32_t us) { struct maq *m = c; m->us += us; }
/* el T480s, con `hasta` entradas de la tabla puestas */
static void t480s(struct maq *m, uint32_t hasta)
{
    memset(m, 0, sizeof *m);
    m->pci2[0] = 0x59178086u; m->pci2[1] = 0x00100007u; m->pci2[2] = 0x03000007u; m->pci2[4] = 0xEB000004u; m->pci2[6] = 0xA000000Cu;
    m->pci2[0x50 >> 2] = 0x01C1u; m->pci2[0x5C >> 2] = 0x9A800001u;
    *reg(m, PLANE_CTL) = 0x84000000u; *reg(m, PLANE_STRIDE) = 0x78u; *reg(m, PLANE_SIZE) = (1079u << 16) | 1919u; *reg(m, PSR_CTL) = 0x00100001u; *reg(m, PSR2_CTL) = 0x00002811u;
    *reg(m, PLANE_BUF_CFG) = 445u << 16; *reg(m, 0x70240u) = 0x80004004u; *reg(m, CUR_WM0) = 0x4007u; *reg(m, DBUF_CTL) = 0xC000000Au;
    *reg(m, PS_CTRL) = 0x90800000u; *reg(m, PS_WIN_SZ) = 1920u << 16 | 1080u; *reg(m, 0x70340u) = 0x4007u; *reg(m, DE_PIPE_IMR) = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < hasta; i++) m->gtt[i] = 0x9A800001ull + (uint64_t)i * 4096u;
}
