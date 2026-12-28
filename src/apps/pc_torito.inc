/* SOMA_1266_ARRANQUE_CD: arrancar desde un CD (parte de pc_bios.c). Escrito a partir de la norma El Torito 1.0 y de la lista de interrupciones de Ralf Brown.
 * El CD trae, o un disquete entero, que ocupa el sitio de A: (la A: de verdad pasa a ser B:), o un programa suelto, que lee el CD por la unidad E0h con INT 13h.
 * Cuando: si no hay disquete en A: y C: no tiene sistema, sin preguntar. Si C: ya lo tiene, se ofrece cuatro segundos y, si no se pulsa nada, sigue con C: */
#define TOR (&m->tor)
#define TOR_DL 0xE0
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int tor_cd(struct pc_maq *m, uint32_t lba, uint8_t *b) { return m->cd && m->cd->pide ? pcd_sectores(m->cd, lba, 1, b, 0) : -1; }
/* hay algo que arrancar en el CD? Deja en tor lo que dice su catalogo */
static int tor_mira(struct pc_maq *m)
{
    static const char S[] = "CD001\1EL TORITO SPECIFICATION"; uint8_t b[2048]; uint32_t t = 0;
    TOR->tipo = TOR->en = 0; if (m->perfil->nivel < PCN_286 || tor_cd(m, 17, b) || b[0]) return 0;
    for (uint32_t i = 0; i < sizeof S - 1; i++) if (b[1 + i] != (uint8_t)S[i]) return 0;
    if (tor_cd(m, le32(b + 0x47), b) || b[0] != 1 || b[30] != 0x55 || b[31] != 0xAA || b[32] != 0x88 || (b[33] & 15) > 3) return 0;
    for (uint32_t i = 0; i < 32; i += 2) t += b[i] | (uint32_t)b[i + 1] << 8;
    if (t & 0xFFFF) return 0;
    TOR->medio = b[33] & 15; TOR->seg = (uint16_t)(b[34] | b[35] << 8); TOR->n = (uint16_t)(b[38] | b[39] << 8); TOR->lba = le32(b + 40); if (!TOR->seg) TOR->seg = 0x7C0;
    if (!TOR->n) TOR->n = TOR->medio ? 1 : 4;
    return TOR->lba > 17;
}
static int tor_arranca(struct pc_maq *m)                               /* 1: ya esta en marcha */
{
    struct pcc *c = &m->c; uint8_t b[2048]; uint32_t d = (uint32_t)TOR->seg << 4, n = TOR->medio ? 1 : TOR->n; if (n > 1024) n = 1024;
    for (uint32_t i = 0; i < n * 512; i++) { if (!(i & 2047) && tor_cd(m, TOR->lba + (i >> 11), b)) return 0; pcc_e8(c, d + i, b[i & 2047]); }
    TOR->tipo = 1; if (TOR->medio) { static const uint16_t T[3][2] = { { 2400, 15 }, { 2880, 18 }, { 5760, 36 } }; struct pc_disco *q = &TOR->d; q->total = T[TOR->medio - 1][0]; q->sec = T[TOR->medio - 1][1]; q->cil = 80; q->cab = 2; q->solo_lee = 1; q->cambiado = 0; TOR->tipo = 2; }
    c->r[PC_DX].d = TOR->tipo == 2 ? 0 : TOR_DL; c->r[PC_AX].d = 0; c->r[PC_SP].d = 0x7C00; for (int k = 0; k < 6; k++) if (k != PC_CS) { c->s[k].sel = 0; c->s[k].base = 0; }
    m->hecho = 1; c->fl |= PF_I; pcc_salta_a(c, TOR->seg == 0x7C0 ? 0 : TOR->seg, TOR->seg == 0x7C0 ? 0x7C00 : 0); return 1;
}
/* antes de probar con C:. 0: que siga; 1: esperando una tecla; 2: esperando un sector; 3: ha arrancado del CD */
static int tor_toca(struct pc_maq *m)
{
    struct pcc *c = &m->c; const uint8_t *s = m->sec_buf; int r, vacio = 0; static const uint8_t NUEVO[] = { 0x31, 0xC0, 0x8E, 0xD8, 0x8E, 0xD0, 0xBC, 0x00, 0x7C, 0xFC, 0xBE };
    if (TOR->paso == 0) { if (!tor_mira(m)) { TOR->paso = 9; return 0; } TOR->paso = 1; if (!m->d[2].total) vacio = 1; }
    if (TOR->paso == 1 && !vacio) {
        r = pasa_sectores(m, 2, 0, 1, 0x7C00, 0); if (r == 1) return 2;
        vacio = 1; if (!r && s[510] == 0x55 && s[511] == 0xAA) for (uint32_t i = 446; i < 510; i += 16) if (s[i] & 0x80) { TOR->part = le32(s + i + 8); if (TOR->part < m->d[2].total) { vacio = 0; TOR->paso = 2; } break; }
    }
    if (TOR->paso == 2) {                                               /* el primer sector de la particion: vacio, o el que pone SOMA en un disco nuevo */
        r = pasa_sectores(m, 2, TOR->part, 1, 0x7C00, 0); if (r == 1) return 2;
        if (r || s[510] != 0x55 || s[511] != 0xAA) vacio = 1; else { vacio = 1; for (uint32_t i = 0; i < sizeof NUEVO; i++) if (s[0x3E + i] != NUEVO[i]) vacio = 0; }
        if (!vacio) { dice(m, "Hay un CD de arranque. Pulsa una tecla para usarlo...", 0x0F); p16(c, 0x1A, b16(c, 0x1C)); TOR->hasta = pcm_ahora(m) + 4ull * PC_HZ; TOR->paso = 3; }
    }
    if (TOR->paso == 3) {
        if (b16(c, 0x1A) != b16(c, 0x1C)) { p16(c, 0x1A, b16(c, 0x1C)); vacio = 1; }
        else if (pcm_ahora(m) < TOR->hasta) { m->alarma = TOR->hasta; c->fl |= PF_I; return 1; }
        dice(m, "\n", 7);
    }
    TOR->paso = 9; return vacio && tor_arranca(m) ? 3 : 0;
}
/* INT 13h con el CD de arranque puesto. -1: que siga la de siempre */
static int tor_int13(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint8_t f = AH; if (!TOR->tipo) return -1;
    if (f == 0x4B && (DL == (TOR->tipo == 2 ? 0 : TOR_DL) || DL == 0x7F)) {   /* el estado, y con AL = 0, se acabo la emulacion */
        if (AL > 1) return fin13(m, 1);
        uint8_t p[19] = { 19, TOR->medio, (uint8_t)(TOR->tipo == 2 ? 0 : TOR_DL), 0, (uint8_t)TOR->lba, (uint8_t)(TOR->lba >> 8), (uint8_t)(TOR->lba >> 16), (uint8_t)(TOR->lba >> 24), 0, 0, 0, 0, (uint8_t)TOR->seg, (uint8_t)(TOR->seg >> 8), (uint8_t)TOR->n, (uint8_t)(TOR->n >> 8), 0, 0, 0 };
        if (TOR->tipo == 2) { p[16] = 79; p[17] = (uint8_t)TOR->d.sec; p[18] = 1; }
        for (uint32_t i = 0; i < 19; i++) pcc_e8(c, DS(SI + i), p[i]);
        if (!AL) TOR->tipo = 0;
        return fin13(m, 0);
    }
    if (TOR->tipo != 1 || DL != TOR_DL) return -1;
    switch (f) {                                                        /* la unidad E0h: el CD, en sectores de 2048 */
    case 0x00: case 0x0D: case 0x11: case 0x44: case 0x47: return fin13(m, 0);
    case 0x15: fin13(m, 0); AH = 1; return 0;
    case 0x41: if (BX != 0x55AA) return fin13(m, 1); fin13(m, 0); AH = 0x20; BX = 0xAA55; CX = 1; return 0;
    case 0x42: {
        uint32_t n = pcc_l16(c, DS(SI + 2)), a = ((uint32_t)pcc_l16(c, DS(SI + 6)) << 4) + pcc_l16(c, DS(SI + 4)), lba = pcc_l16(c, DS(SI + 8)) | (uint32_t)pcc_l16(c, DS(SI + 10)) << 16; uint8_t b[2048];
        if (n > 127) return fin13(m, 1);
        for (uint32_t i = 0; i < n; i++) { if (tor_cd(m, lba + i, b)) { pcc_e16(c, DS(SI + 2), (uint16_t)i); return fin13(m, 4); } for (uint32_t j = 0; j < 2048; j++) pcc_e8(c, a + i * 2048 + j, b[j]); }
        return fin13(m, 0); }
    case 0x48: { if (pcc_l16(c, DS(SI)) < 26) return fin13(m, 1);
        for (uint32_t i = 0; i < 24; i += 2) pcc_e16(c, DS(SI + 2 + i), 0);
        pcc_e16(c, DS(SI), 26); pcc_e16(c, DS(SI + 2), 0x74); pcc_e16(c, DS(SI + 16), (uint16_t)m->cd->toc.fin); pcc_e16(c, DS(SI + 18), (uint16_t)(m->cd->toc.fin >> 16)); pcc_e16(c, DS(SI + 24), 2048); return fin13(m, 0); }
    default: return fin13(m, 1);
    }
}
/* n sectores de 512 del disquete que trae el CD */
static int tor_lee(struct pc_maq *m, uint32_t lba, uint32_t n, uint32_t dir)
{
    uint8_t b[2048]; uint32_t ya = 0xFFFFFFFF;
    for (uint32_t i = 0; i < n; i++, lba++) { if (lba / 4 != ya) { ya = lba / 4; if (tor_cd(m, TOR->lba + ya, b)) return -0x20; } for (uint32_t j = 0; j < 512; j++) pcc_e8(&m->c, dir + i * 512 + j, b[(lba & 3) * 512 + j]); }
    return 0;
}
