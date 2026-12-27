/* SOMA_1222_MAC: los discos de SOMA MAC. La ROM tiene su controlador (.Sony) para la disquetera de Apple, que cambia de velocidad segun la pista. En vez de imitarla
 * pulso a pulso, sus cinco entradas saltan a un controlador propio (tests/asm/mac_sony_1222.s) que pide los sectores aqui: vale para disquetes de 400, 800 y 1440 KB
 * y para discos duros de cualquier tamano. La ROM no se toca: su suma de comprobacion sigue bien. */
#include "mac_maq.h"

#define NU (m->p->viejo ? 2u : (uint32_t)MAC_UNID)                /* SOMA_1241_MAC_MAS: el 128K y el 512K solo conocen los disquetes */
#define DIR(a) (m->p->ii ? (a) : (a) & 0xFFFFFF)
/* el controlador en la ROM: cabecera de 18 bytes con cinco desplazamientos y, detras, su nombre */
void mad_busca(struct mac_maq *m)
{
    static const uint8_t N[6] = { 5, '.', 'S', 'o', 'n', 'y' }; m->sony = 0;
    for (uint32_t i = 18; i + 6 < m->rom_n; i++) {
        uint32_t j = 0; while (j < 6 && m->rom[i + j] == N[j]) j++;
        if (j < 6 || (i & 1)) continue;
        const uint8_t *p = m->rom + i - 18; int bien = 1; uint32_t e[5];
        for (uint32_t k = 0; k < 5; k++) { e[k] = (uint32_t)p[8 + k * 2] << 8 | p[9 + k * 2]; if ((e[k] & 1) || e[k] < 24 || i - 18 + e[k] >= m->rom_n) bien = 0; }
        if (!bien) continue;
        m->sony = (m->p->ii ? 0x40800000u : 0x400000u) + i - 18; for (uint32_t k = 0; k < 5; k++) m->sony_e[k] = e[k];
        return;
    }
}
static uint32_t rec(const struct mac_maq *m, int u) { return m->vars + (uint32_t)u * 32; }      /* pista (2), protegido, dentro, puesta, caras; y el elemento de la cola */
static void apunta(struct mac_maq *m, int u)
{
    const struct mac_unidad *d = &m->u[u]; uint32_t r = rec(m, u), t = d->sect ? d->sect : 1600;
    mac_e8(m, r + 2, d->solo ? 0xFF : 0); mac_e8(m, r + 3, d->sect ? d->fijo ? 8 : 1 : 0); mac_e8(m, r + 4, 1); mac_e8(m, r + 5, 0xFF);
    mac_e16(m, r + 10, t > 0xFFFF ? 1 : 0); mac_e16(m, r + 18, t & 0xFFFF); mac_e16(m, r + 20, t >> 16);
}
/* SOMA_1247_MAC_DISCOS: ese volumen ya esta montado: su unidad sale en la lista de volumenes (VCBQHdr, 356h) */
static int montado(struct mac_maq *m, uint32_t u)
{
    uint32_t v = mac_l32(m, 0x358); for (int i = 0; i < 32 && v && !(v & 1); i++, v = mac_l32(m, v)) if (mac_l16(m, v + 72) == u) return 1;
    return 0;
}
/* que disco hay que anunciar (0, ninguno). Al Mac hay que decirle de cada disco que se ha metido, y tambien de los que ya estaban al encender: si no, el disco duro no sale en el
 * escritorio y no se puede instalar nada en el. No sirve decirlo antes de tiempo: hasta que no hay un volumen montado, el del arranque, nadie escucha; y los programas, al empezar,
 * tiran los avisos que haya. Por eso se repite cada tres segundos hasta que el Mac lo monta o, por lo menos, va a leerlo */
static uint32_t anuncia(struct mac_maq *m)
{
    if (m->cubre || !mac_l32(m, 0x358)) return 0;
    for (uint32_t i = 0; i < NU; i++) {
        struct mac_unidad *d = &m->u[i]; if (!d->nuevo) continue;
        if (!d->sect || montado(m, i + 1) || d->avisado > 20) { d->nuevo = 0; continue; }
        if (d->avisado && m->t < d->cuando) continue;
        if (!d->avisado) apunta(m, (int)i);
        d->avisado++; d->cuando = m->t + 3ull * MAC_HZ; return i + 1;
    }
    return 0;
}
static void acaba(struct mac_maq *m, int32_t e) { m->rd[0] = (uint32_t)e; m->espera = 0; }
/* leer o escribir, por trozos. e_n: sectores que quedan. 1: hay que esperar */
static int pasa(struct mac_maq *m)
{
    struct mac_unidad *d = &m->u[m->e_op & 15]; int esc = (int)(m->e_op >> 4 & 1), prueba = (int)(m->e_op >> 5 & 1);
    while (m->e_n) {
        uint32_t k = m->e_n > 64 ? 64 : m->e_n; if (!d->sect || m->e_lba + k > d->sect) { acaba(m, -65); return 0; }
        if (esc) for (uint32_t i = 0; i < k * 512; i++) m->sec[i] = (uint8_t)mac_l8(m, m->e_dir + i);
        int r = m->sectores ? m->sectores(m->ctx, (int)(m->e_op & 15), d->base + m->e_lba, k, m->sec, esc) : -1; if (r == 1) { m->espera = 1; return 1; }
        if (r) { acaba(m, -36); return 0; }                      /* ioErr */
        if (!esc && !prueba) for (uint32_t i = 0; i < k * 512; i++) mac_e8(m, m->e_dir + i, m->sec[i]);
        m->e_n -= k; m->e_lba += k; m->e_dir += k * 512;
    }
    uint32_t pb = m->ra[0], dce = m->ra[1], n = mac_l32(m, pb + 36); mac_e32(m, pb + 40, n); mac_e32(m, dce + 16, mac_l32(m, dce + 16) + n);
    for (uint32_t i = 0; i < 12; i++) mac_e8(m, 0x2FC + i, 0);     /* las etiquetas de los sectores: vacias */
    acaba(m, 0); return 0;
}
int mad_sigue(struct mac_maq *m) { return pasa(m); }
void mad_hook(struct mac_maq *m, uint32_t op)
{
    uint32_t *d_ = m->rd, *a_ = m->ra, pb = a_[0], u; m->lineas_a++;
    if (op == 1) { m->vars = DIR(a_[2]); d_[4] = NU; for (uint32_t i = 0; i < NU; i++) { apunta(m, (int)i); m->u[i].nuevo = m->u[i].sect != 0; m->u[i].avisado = 0; } return; }
    if (op == 5) { d_[0] = m->t < m->calla ? 0 : anuncia(m); m->calla = d_[0] ? m->t + mac_us(300000) : 0; return; }      /* uno cada vez */
    if (op < 2 || op > 4) return;
    m->a_ult = op << 12 | (mac_l16(m, op == 2 ? pb + 6 : pb + 26) & 0xFFF); u = mac_l16(m, pb + 22) - 1; if (u >= NU) { acaba(m, -56); return; }      /* nsDrvErr */
    struct mac_unidad *d = &m->u[u];
    if (op == 2) {
        uint32_t n = mac_l32(m, pb + 36), pos = mac_l32(m, a_[1] + 16); int esc = (mac_l16(m, pb + 6) & 255) == 3; mac_e32(m, pb + 40, 0);
        if (!d->sect) { acaba(m, -65); return; }                 /* offLinErr */
        if ((n | pos) & 511 || n / 512 > d->sect || pos / 512 > d->sect - n / 512) { acaba(m, -50); return; }
        if (d->avisado) d->nuevo = 0;                            /* ya ha venido a mirarlo */
        if (esc && d->solo) { acaba(m, -44); return; }           /* wPrErr */
        if (!mac_l8(m, rec(m, (int)u) + 3)) mac_e8(m, rec(m, (int)u) + 3, 2);
        else if (!d->fijo) mac_e8(m, rec(m, (int)u) + 3, 2);     /* con el disco dentro y ya leido */
        m->e_op = u | (uint32_t)esc << 4 | (!esc && (mac_l16(m, pb + 44) & 0x40) ? 32u : 0); m->e_n = n / 512; m->e_lba = pos / 512; m->e_dir = DIR(mac_l32(m, pb + 32)); (void)pasa(m); return;
    }
    uint32_t cs = mac_l16(m, pb + 26);
    if (op == 3) switch (cs) {
    case 5: case 6: acaba(m, !d->sect ? -65 : cs == 6 && d->solo ? -44 : 0); return;                /* comprobar y dar formato: una imagen siempre lo tiene */
    case 7: if (!d->fijo && d->sect) { d->sect = 0; d->saca = 1; apunta(m, (int)u); } acaba(m, 0); return;      /* expulsar */
    case 8: case 9: acaba(m, 0); return;
    case 23: mac_e32(m, pb + 28, d->fijo ? 0x00000401u | (u > 2 ? 0x800u : 0) : 0x00000004u | (u ? 0x900u : 0)); acaba(m, 0); return;
    default: acaba(m, -17); return;                              /* controlErr */
    }
    if (cs == 8) { for (uint32_t i = 0; i < 22; i++) mac_e8(m, pb + 28 + i, mac_l8(m, rec(m, (int)u) + i)); acaba(m, 0); return; }
    acaba(m, -18);                                               /* statusErr */
}
void mac_disco(struct mac_maq *m, int u, uint32_t base, uint32_t sect, int solo)
{
    if (u < 0 || u >= MAC_UNID) return;
    struct mac_unidad *d = &m->u[u]; d->base = base; d->sect = sect; d->solo = (uint8_t)solo; d->fijo = u >= 2 && u < 5; d->saca = 0; d->nuevo = sect != 0; d->avisado = 0; if (!sect && m->vars && (uint32_t)u < NU) apunta(m, u);
}
