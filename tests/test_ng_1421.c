/* SOMA_1421_NEOGEO_CALIBRA: la ROM de calibracion da en SOMA los numeros que lleva escritos, y el .neo de un juego entero hecho aqui se desmonta y se vuelve
 * a montar igual, tambien con la ROM P como la guarda MAME. FOTO=carpeta. Si algo cambia en el emulador, dice que numeros hay que poner */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static void foto_(const char *n) { const char *d = getenv("FOTO"); if (!d) return; char b[300]; snprintf(b, sizeof b, "%s/%s.ppm", d, n); FILE *f = fopen(b, "wb"); if (!f) return; fprintf(f, "P6 %d %d 255\n", NG_ANCHO, NG_ALTO); for (int i = 0; i < NG_ANCHO * NG_ALTO; i++) { uint32_t c = N->pantalla[i]; fputc((int)(c >> 16 & 255), f); fputc((int)(c >> 8 & 255), f); fputc((int)(c & 255), f); } fclose(f); }
static void monta_(const char *pl) { snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/%s", pl); CK(!neo_proy_nuevo(&T_ES, pl, pl, &r_, err_, sizeof err_), "%s: %s", pl, err_); CK(!neo_proy_hace(5, &T_ES, &r_, err_, sizeof err_), "%s: %s", pl, err_); }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); return simbolo(T(b), n); }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static int distintos(int fila) { int k = 0; for (int f = fila; f < fila + 21; f++) k += (N->vram[0x7000 + 2 + f + 38 * 32] & 0xFF) == '<'; return k; }
/* desmontar y montar, todo en memoria */
static struct { char r[96]; uint8_t *d; uint32_t n; } M[4096]; static int nM;
static int m_b(const char *r) { for (int i = 0; i < nM; i++) if (!strcmp(M[i].r, r)) return i; return -1; }
static int m_e(void *c, const char *r, const uint8_t *d, uint32_t n) { (void)c; int i = m_b(r); if (i < 0) { if (nM == 4096) return -1; i = nM++; snprintf(M[i].r, sizeof M[i].r, "%s", r); } else free(M[i].d); M[i].d = malloc(n + 1); memcpy(M[i].d, d, n); M[i].d[n] = 0; M[i].n = n; return 0; }
static int m_l(void *c, const char *r, uint8_t **d) { (void)c; int i = m_b(r); if (i < 0) return -1; *d = malloc(M[i].n + 1); memcpy(*d, M[i].d, M[i].n + 1); return (int)M[i].n; }
int main(void)
{
    prepara(); monta_("calibra"); char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); CK(t_carga(ne), "arranca");
    uint32_t h = sim_("hecho"), md = sim_("medidas"); CK(h && md, "sus nombres"); int q = 0; for (; q < 1500 && !N->ram[h & 0xFFFF]; q++) cua(1, 0); CK(N->ram[h & 0xFFFF], "acaba de medir"); cua(4, 0); foto_("170_numeros"); int mal = distintos(5); CK(!mal, "%d numeros no coinciden", mal);
    if (mal) { printf("   lo que da ahora:"); for (int i = 0; i < 21; i++) printf(" %u", ng_lee16(N, md + (uint32_t)i * 2)); printf("\n"); }
    CK(ng_lee16(N, md + 32) == 264 && ng_lee16(N, md + 34) == 0xF8 && ng_lee16(N, md + 36) == 0x1FF && ng_lee16(N, md + 40) == 64, "264 lineas, de $F8 a $1FF, y 8 dibujos cada 8 cuadros");
    cua(3, NG_A); cua(12, 0); foto_("171_barras"); { int b = 0; const uint32_t *l = N->pantalla + 110 * NG_ANCHO; for (int x = 1; x < NG_ANCHO; x++) b += l[x] != l[x - 1] && l[x] == l[10]; CK(b == 96, "se ven %d barras", b); } cua(3, NG_A); cua(12, 0); foto_("172_encoger");
    /* de vuelta: medir otra vez da lo mismo */
    cua(3, NG_A); cua(10, 0); for (q = 0; q < 1500 && !N->ram[h & 0xFFFF]; q++) cua(1, 0); cua(4, 0); CK(!distintos(5), "la segunda vez, igual");
    /* un juego entero, desmontado */
    monta_("aventura"); snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); int i = busca(ne); CK(i >= 0, "el .neo"); if (i >= 0) {
        struct deco_es es = { 0, m_e, m_l, 0, 0, 0 }; uint32_t n = F[i].n; uint8_t *d = malloc(n); memcpy(d, F[i].d, n);
        for (int v = 0; v < 2; v++) { struct deco_res r; int x = deco_deshace(DECO_NG, d, n, "El faro dormido", 0, &es, &r, err_, sizeof err_); CK(!x && r.identica, "desmontado %d: %d %s", v, x, err_); if (!x) { printf("   %u archivos de codigo, %u instrucciones, %u sprites\n", r.codigo_archivos, r.instrucciones, r.sprites); deco_res_libera(&r); }
            x = deco_rehace(&es, &r, err_, sizeof err_); CK(!x && r.identica && r.rom_tam == n && !memcmp(r.rom_hecha, d, n), "montado igual %d: %s", v, err_); if (!x) deco_res_libera(&r); for (int k = 0; k < nM; k++) free(M[k].d);
            nM = 0; deco_ng_al_reves(d, n); }
        free(d);
    }
    printf("%s Neo Geo, la calibracion y desmontar (1421): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
