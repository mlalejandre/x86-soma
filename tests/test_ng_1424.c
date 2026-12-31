/* SOMA_1424_NEOGEO_RAPIDO: lo que gasta el motor, medido: cada nivel del juego de muestra, con un tope; pintar en ensamblador da lo mismo que daba (espejo, boca
 * abajo, recortes, encogido y la cola de cambios); el marcador solo se escribe cuando cambia; y las letras con tilde del codigo */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static int monta_(const char *pl, const char *cod)
{
    snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/%s", pl); int x = neo_proy_nuevo(&T_ES, pl, "vacio", &r_, err_, sizeof err_); char r[200]; snprintf(r, sizeof r, "%s/codigo/principal.ns", t_carp); vfs_write(r, cod, (int)strlen(cod));
    if (!x) x = neo_proy_hace(5, &T_ES, &r_, err_, sizeof err_); CK(!x, "%s: %s", pl, err_); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return !x && t_carga(ne);
}
/* lo que tiene que haber en la memoria de video de una tira: sus casillas y sus atributos */
static int tira_es(int s, int filas, int casilla, int atr, int suma) { for (int f = 0; f < filas; f++) if (N->vram[s * 64 + f * 2] != (uint16_t)(casilla + f * suma) || N->vram[s * 64 + f * 2 + 1] != (uint16_t)atr) return 0; return 1; }
int main(void)
{
    prepara();
    /* pintar: las mismas tiras que antes de pasarlo a ensamblador */
    CK(monta_("pinta", "import motor\nh = imagen(\"graficos/heroe.png\")\nveces: u16\nlibres: u16\ndef principal():\n    pon_paleta(16, paleta(\"graficos/heroe.png\"))\n    while True:\n        pinta(h, 100, 50, 2, 2, 16)\n        pinta(h, 150, 50, 2, 2, 17, ESPEJO)\n        pinta(h, 200, 50, 2, 2, 18, BOCA_ABAJO)\n        pinta(h, -20, 80, 2, 2, 19)\n        pinta(h, 310, 80, 2, 2, 20)\n        pinta(h, 40, 230, 2, 2, 21)\n        pinta(h, -40, 100, 2, 2, 22)\n        pinta_encogido(h + 4, 60, 120, 2, 2, 23, ESPEJO | BOCA_ABAJO, 0x77F)\n        libres = tiras_libres()\n        veces += 1\n        espera_cuadro()\n"), "se monta");
    cua(90, 0); int s = 1; uint32_t he = 0; { char b[300]; snprintf(b, sizeof b, "%s/salida/generado.asm", t_carp); const char *g = T(b), *z = strstr(g, "pinta"); CK(z != 0, "generado"); } he = N->vram[s * 64];
#define ALT(s) N->vram[0x8200 + (s)]
#define COL(s) N->vram[0x8400 + (s)]
#define ENC(s) N->vram[0x8000 + (s)]
    CK(tira_es(1, 2, (int)he, 16 << 8, 1) && tira_es(2, 2, (int)he + 2, 16 << 8, 1) && ALT(1) == (uint16_t)((496 - 50) << 7 | 2) && COL(1) == 100 << 7 && COL(2) == 116 << 7 && ENC(1) == 0x0FFF, "normal: %04X %04X %04X %04X", N->vram[64], N->vram[65], ALT(1), COL(1));
    CK(tira_es(3, 2, (int)he + 2, 17 << 8 | 1, 1) && tira_es(4, 2, (int)he, 17 << 8 | 1, 1) && COL(3) == 150 << 7, "en espejo, la ultima columna primero: %04X %04X", N->vram[3 * 64], N->vram[3 * 64 + 1]);
    CK(tira_es(5, 2, (int)he + 1, 18 << 8 | 2, -1) && tira_es(6, 2, (int)he + 3, 18 << 8 | 2, -1), "boca abajo: %04X %04X", N->vram[5 * 64], N->vram[5 * 64 + 1]);
    CK(tira_es(7, 2, (int)he + 2, 19 << 8, 1) && COL(7) == (uint16_t)((uint16_t)-4 << 7), "por la izquierda se ahorra una tira: %04X %04X", N->vram[7 * 64], COL(7)); CK(tira_es(8, 2, (int)he, 20 << 8, 1) && COL(8) == 310 << 7 && N->vram[9 * 64 + 1] != (20 << 8), "y por la derecha");
    CK(tira_es(9, 2, (int)he + 4 + 3, 23 << 8 | 3, -1) && tira_es(10, 2, (int)he + 4 + 1, 23 << 8 | 3, -1) && ENC(9) == 0x77F && COL(10) == (60 + 8) << 7 && ALT(9) == (uint16_t)((496 - 120) << 7 | 1) /* 1436: el hueco, encogido */, "encogido, en espejo y boca abajo: %04X %04X %04X %04X", N->vram[9 * 64], N->vram[9 * 64 + 1], ENC(9), COL(10));
    CK(l_(sim_("libres"), 2) == 381 - 11 && (ALT(11) & 0x3F) == 0, "once tiras: %u", l_(sim_("libres"), 2)); CK(l_(sim_("veces"), 2) > 30 && l_(sim_("perdidos"), 2) < 3, "sin perder cuadros");
    /* los textos con tilde */
    CK(monta_("tildes", "import motor\nlargo: u16\ndef principal():\n    pon_paleta(0, paleta(\"motor/letras.png\"))\n    escribe(2, 2, \"Pu\303\261etazo \302\277s\303\255? \\xDB\" \"\303\211\")\n    largo = len(\"a\303\261o\")\n    while True: espera_cuadro()\n"), "con tildes"); cua(30, 0);
    { static const uint8_t Q[] = { 'P', 'u', 0xA4, 'e', 't', 'a', 'z', 'o', ' ', 0xA8, 's', 0xA1, '?', ' ', 0xDB, 0x90 }; int mal = 0; for (unsigned i = 0; i < sizeof Q; i++) mal += (N->vram[0x7000 + 2 + 2 + (2 + i) * 32] & 0xFF) != Q[i]; CK(!mal && l_(sim_("largo"), 2) == 3, "las letras de la consola: %d mal, largo %u", mal, l_(sim_("largo"), 2)); }
    /* el marcador: quieto, no escribe nada; cambia un numero y se ve; se borra todo y vuelve */
    snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/plat"); CK(!neo_proy_nuevo(&T_ES, "plat", "plataformas", &r_, err_, sizeof err_), "%s", err_); { char r[200]; snprintf(r, sizeof r, "%s/salida/prueba.txt", t_carp); vfs_write(r, "vivo\nnivel campo\n", 17); } CK(!neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_), "%s", err_); { char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); CK(t_carga(ne), "arranca"); }
    cua(400, 0); uint32_t pu = sim_("puntos"); CK(l_(sim_("nivel_actual"), 1) == 0 && l_(sim_("jugador"), 4), "jugando"); N->vram[0x7000 + 2 + 1 + 7 * 32] = 0x1234; cua(5, 0); CK(N->vram[0x7000 + 2 + 1 + 7 * 32] == 0x1234, "quieto no se escribe");
    N->ram[(pu + 3) & 0xFFFF] = 77; cua(3, 0); CK((N->vram[0x7000 + 2 + 1 + 7 * 32] & 0xFF) == '7' && (N->vram[0x7000 + 2 + 1 + 6 * 32] & 0xFF) == '7', "cambia y se ve");
    /* cuanto gasta: los cinco niveles del juego de muestra, andando, con un tope cada uno */
    snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/av"); CK(!neo_proy_nuevo(&T_ES, "av", "aventura", &r_, err_, sizeof err_), "%s", err_); static const int TOPE[5] = { 46, 44, 34, 48, 42 }; static const char *const NI[5] = { "playa", "pinar", "cueva", "faro", "cima" };
    for (int i = 0; i < 5; i++) { char r[200], q[40]; snprintf(r, sizeof r, "%s/salida/prueba.txt", t_carp); int k = snprintf(q, sizeof q, "vivo\nnivel %s\n", NI[i]); vfs_write(r, q, k); CK(!neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_), "%s", err_); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); if (!t_carga(ne)) continue;
        uint32_t pct = 0; for (int f = 0; f < 3; f++) {                     /* SOMA_1443_NEOGEO_MARCADOR: de tres maneras de empezar, la media: segun con quien se cruza, una sola va de 38 a 50 */
            if (!t_carga(ne)) break; cua(290 + f * 11, 0); ng_mide(N, 1); for (int v = 0; v < 8; v++) { cua(30, NG_A); cua(50, (uint16_t)(NG_DCHA | (v & 1 ? NG_A : 0))); } pct += (uint32_t)(N->med.cpu_suma * 100 / ((uint64_t)N->med.cuadros * NGM_CUADRO)); }
        pct /= 3; printf("   %s: %u %% del procesador\n", NI[i], pct); CK(pct <= (uint32_t)TOPE[i] && pct > 5, "%s gasta %u %%, y el tope es %d", NI[i], pct, TOPE[i]); }
    printf("%s Neo Geo, el motor mas rapido (1424): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
