/* SOMA_1431_NEOGEO_MIDI: traer canciones de un MIDI: la rejilla, el reparto entre los canales de la consola, los instrumentos y la bateria, el ritmo con
 * decimales, lo que no cabe, los archivos rotos, y que el juego se monta y suena. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint8_t mb[400000]; static uint32_t mn, pista;
static void b1(int v) { mb[mn++] = (uint8_t)v; }
static void b2(int v) { b1(v >> 8); b1(v); }
static void b4(uint32_t v) { b2((int)(v >> 16)); b2((int)(v & 0xFFFF)); }
static void var(uint32_t v) { uint8_t o[4]; int k = 0; do o[k++] = v & 127; while (v >>= 7); while (k--) b1(o[k] | (k ? 128 : 0)); }
static void cab(int pistas, int div) { mn = 0; memcpy(mb, "MThd", 4); mn = 4; b4(6); b2(1); b2(pistas); b2(div); }
static void abre_p(void) { memcpy(mb + mn, "MTrk", 4); mn += 4; pista = mn; b4(0); }
static void cierra_p(void) { var(0); b1(0xFF); b1(0x2F); b1(0); uint32_t L = mn - pista - 4, z = mn; mn = pista; b4(L); mn = z; }
static void tempo_(uint32_t us) { b1(0xFF); b1(0x51); b1(3); b1((int)(us >> 16)); b2((int)(us & 0xFFFF)); }
static void nota_(int ch, int n, int v, int dura) { var(0); b1(0x90 | ch); b1(n); b1(v); var((uint32_t)dura); b1(0x80 | ch); b1(n); b1(0); }
static int trae_(const char *n) { char r[80]; snprintf(r, sizeof r, "/tmp/%s", n); vfs_write(r, (const char *)mb, (int)mn); int k = g_lca.k; mid_trae(r); pinta(); return g_lca.k == k + 1; }
static int monta_bien(void) { monta(M_VIVO); (void)espera_monta(); pasa(5); return !g_nerr; }
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas") && abre_nodo("sonido/campo.txt"), "la cancion del campo"); (void)pulsa(A_PEST, PE_SON); pinta(); CK(zona_de(A_SONID, 4) >= 0, "el boton del MIDI"); CK(g_ca.tempo == 600, "el ritmo de siempre: %d", g_ca.tempo); foto("200_boton");
    CK(pulsa(A_SONID, 4) && selector_activo(&g_selc) && g_selq == SQ_MIDI, "abre el cuadro de elegir archivo"); (void)neo_est_key(27); g_selq = SQ_NADA; pinta(); CK(!selector_activo(&g_selc), "y se cierra");
    /* ---- una melodia con bajo y bateria, a 120: corcheas y semicorcheas */
    cab(4, 480); abre_p(); var(0); tempo_(500000); var(0); b1(0xFF); b1(3); b1(8); memcpy(mb + mn, "Mi tema", 8); mn += 7; b1(0xF3); cierra_p();
    abre_p(); var(0); b1(0xC0); b1(73); for (int c = 0; c < 8; c++) for (int i = 0; i < 8; i++) nota_(0, 72 + (i * 5 + c % 2) % 12, 100, 240); cierra_p();
    abre_p(); var(0); b1(0xC1); b1(33); for (int c = 0; c < 8; c++) for (int i = 0; i < 4; i++) nota_(1, 36 + c % 4, 110, 480); cierra_p();
    abre_p(); for (int c = 0; c < 8; c++) for (int i = 0; i < 16; i++) { nota_(9, i % 8 == 0 ? 36 : i % 8 == 4 ? 38 : 42, 90, 120); } cierra_p();
    CK(trae_("Mi tema.mid"), "traida: %s", g_msg); CK(!strcmp(g_lca.n[g_lca.k - 1], "mi_tema") && g_sel.tipo == N_CANCION && !strcmp(g_sel.n, "mi_tema") && en_lista(&g_lca, "mi_tema") >= 0, "se llama como el archivo: %s", g_lca.n[g_lca.k - 1]);
    CK(!strcmp(g_ca.tit, "Mi tema\303\263"), "con su titulo: %s", g_ca.tit); CK(g_ca.tempo == 750, "120 negras por minuto son 7,5 pasos por semicorchea: %d", g_ca.tempo); CK(strstr(TX("sonido/mi_tema.txt"), "tempo: 7.5\n") && strstr(TX("sonido/mi_tema.txt"), "# Traida de un MIDI: Mi tema\n"), "escrito");
    CK(g_ca.nc == 3 && g_ca.k[0].cl == 0 && g_ca.k[1].cl == 0 && g_ca.k[2].cl == 2, "tres canales: %d", g_ca.nc); { int si = 0, ba = 0; for (int i = 0; i < 2; i++) { si |= !strcmp(g_in[g_ca.k[i].ins].n, "silbato"); ba |= !strcmp(g_in[g_ca.k[i].ins].n, "bajo"); } CK(si && ba, "la flauta y el bajo, con sus instrumentos"); }
    { int m = !strcmp(g_in[g_ca.k[0].ins].n, "silbato") ? 0 : 1; struct pat *p = &g_ca.p[g_ca.o[0]]; CK(p->filas == 64 && p->c[m].que == 72 - 12 + 1 && p->c[2 * 3 + m].que == 77 - 12 + 1 && !p->c[3 + m].que && p->c[1 - m].que == 36 - 12 + 1, "las notas, en su fila: %d %d", p->c[m].que, p->c[6 + m].que); int bo = ins_num(ins_de("bombo", 2)) + 1, ca = ins_num(ins_de("caja", 2)) + 1, pl = ins_num(ins_de("plato", 2)) + 1; CK(p->c[2].que == bo && p->c[4 * 3 + 2].que == ca && p->c[3 + 2].que == pl, "bombo, caja y plato"); }
    CK(g_ca.no == 2 && g_ca.np == 1, "lo que se repite, un patron: %d de %d", g_ca.np, g_ca.no); CK(strstr(g_msg, "224 notas en 3 canales.") != 0, "lo dice: %s", g_msg); foto("201_traida"); CK(monta_bien(), "y el juego se monta: %s", g_nerr ? g_err_t[0] : "");
    /* suena: con la sala de sonido se oye, y por donde va cuadra con el ritmo de 7,5 */
    CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(60); { int ma = 0; for (int i = 0; i < 40; i++) { pasa(1); } int o = -1, f = -1; (void)can_donde(&o, &f); uint32_t c0 = g_j.cuadro - g_can_c0; CK(o >= 0 && f == (int)(c0 * 100 / 750) % 64, "va por la fila %d a los %u cuadros", f, c0); (void)ma; } (void)pulsa(A_SONID, 1);
    /* el boton del ritmo sigue valiendo con decimales */
    (void)abre_nodo("sonido/mi_tema.txt"); (void)pulsa(A_PEST, PE_SON); pinta(); CK(pulsa(A_CTEMPO, 1) && g_ca.tempo == 650 && strstr(TX("sonido/mi_tema.txt"), "tempo: 6.5\n"), "un paso mas deprisa: %d", g_ca.tempo);
    /* ---- diez notas a la vez: se quedan siete, con la de arriba y la de abajo */
    cab(1, 96); abre_p(); for (int c = 0; c < 4; c++) { for (int i = 0; i < 10; i++) { var(0); b1(0x90); b1(48 + i * 3); b1(80); } var(96); b1(0x80); b1(48); b1(0); for (int i = 1; i < 10; i++) { var(0); b1(48 + i * 3); b1(0); } } cierra_p();
    CK(trae_("acordes.mid"), "acordes: %s", g_msg); CK(strstr(g_msg, "28 notas en 7 canales; 12 no cab") != 0, "lo que cabe: %s", g_msg); { int al = 0, ba = 0; for (int i = 0; i < g_ca.nc; i++) { al |= g_ca.p[0].c[i].que == 75 - 12 + 1; ba |= g_ca.p[0].c[i].que == 48 - 12 + 1; } CK(al && ba, "la melodia y el bajo estan"); } CK(monta_bien(), "se monta: %s", g_nerr ? g_err_t[0] : "");
    /* ---- tresillos, y el ritmo que cambia */
    cab(1, 480); abre_p(); var(0); tempo_(400000); for (int i = 0; i < 24; i++) nota_(0, 60 + i % 5, 80, 160); var(0); tempo_(600000); for (int i = 0; i < 24; i++) nota_(0, 60 + i % 5, 80, 160); cierra_p();
    CK(trae_("tresillos.mid") && g_ca.p[0].c[0].que && g_ca.p[0].c[g_ca.nc].que && g_ca.tempo == 1000, "tres filas por negra: tempo %d", g_ca.tempo); CK(strstr(g_msg, "se ha puesto el medio") != 0, "avisa del ritmo: %s", g_msg);
    /* ---- muy larga y con muchas notas: se corta para que quepa, y se monta */
    cab(1, 480); abre_p(); uint32_t se = 1; for (int i = 0; i < 9000; i++) { se = se * 1103515245u + 12345u; nota_((int)(se >> 28) % 3, 40 + (int)(se >> 20 & 31), 40 + (int)(se >> 12 & 63), 120); } cierra_p();
    CK(trae_("larga.mid") && strstr(g_msg, "se ha cortado"), "una muy larga: %s", g_msg); CK(g_ca.np <= 64 && g_ca.no <= 256, "%d patrones", g_ca.np); CK(monta_bien(), "y cabe en el cartucho: %s", g_nerr ? g_err_t[0] : "");
    /* ---- lo que no es un MIDI, o esta roto */
    int k = g_lca.k; mn = 0; for (int i = 0; i < 100; i++) b1(i); CK(!trae_("no.mid") && strstr(g_msg, "no es un MIDI") && g_lca.k == k, "no es un MIDI: %s", g_msg); cab(1, 480); abre_p(); cierra_p(); CK(!trae_("vacio.mid") && strstr(g_msg, "ninguna nota"), "vacio: %s", g_msg); cab(1, 0xE728); abre_p(); nota_(0, 60, 80, 10); cierra_p(); CK(!trae_("smpte.mid") && strstr(g_msg, "fotogramas"), "por fotogramas: %s", g_msg);
    /* ---- roto de mil maneras: ni se sale de su sitio ni se queda dando vueltas (con el vigilante de memoria) */
    { cab(3, 480); abre_p(); var(0); tempo_(500000); var(0); b1(0xFF); b1(0x58); b1(4); b1(3); b1(2); b1(24); b1(8); cierra_p(); for (int q = 0; q < 2; q++) { abre_p(); for (int i = 0; i < 60; i++) nota_(q, 50 + i % 20, 90, 100 + i); cierra_p(); } uint32_t n0 = mn; static uint8_t ori[4000]; memcpy(ori, mb, n0); int bien = 0; char dice[200];
      for (int v = 0; v < 6000; v++) { memcpy(mb, ori, n0); se = se * 1103515245u + 12345u; int c = 1 + (int)(se >> 24) % 6; for (int i = 0; i < c; i++) { se = se * 1103515245u + 12345u; mb[(se >> 8) % n0] = (uint8_t)(se >> 3); } uint32_t n = v % 3 ? n0 : (se >> 7) % n0; uint8_t *z = malloc(n ? n : 1); memcpy(z, mb, n); static struct mmidi m; const char *e = mid_lee(z, n, &m); if (!e) { bien++; for (int i = 0; i < m.n; i++) if (m.q[i].n > 127 || m.q[i].ch > 15 || !m.q[i].d) fallos++; if (v % 10 == 0) (void)mid_a_cancion(&m, "larga", dice, sizeof dice); } if (m.q) kfree(m.q); m.q = 0; free(z); }
      CK(bien > 1000, "seis mil archivos rotos: %d se pueden leer", bien); }
    printf("%s Neo Geo, traer un MIDI (1431): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
