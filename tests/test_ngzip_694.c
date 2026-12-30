/* SOMA_694_NEOGEO_ZIP: prueba de anfitrion de los .zip de MAME para la Neo Geo (ng_zip.c con el inflado de arc_inflate.c).
 *   build/tests/test_ngzip_694 JUEGO.neo BIOS.rom JUEGO.zip NEOGEO.zip      (los .zip los hace tests/ng_zip_694.py)
 * Jugar el .zip (P con los bytes cambiados, C en c1/c2, BIOS en neogeo.zip) tiene que dar lo mismo que el .neo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"
#include "ng_zip.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)c; (void)n; (void)tam; return 0; }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t *lee(const char *r, uint32_t *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)t); *n = (uint32_t)fread(b, 1, (size_t)t, f); fclose(f); return b;
}
static int reservas;
static void *reserva_cuenta(uint32_t n) { reservas++; return malloc(n); }

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 5) { printf("uso: test_ngzip_694 juego.neo bios.rom juego.zip neogeo.zip\n"); return 2; }
    uint32_t nn, nb, nz, nbz;
    uint8_t *neo = lee(argv[1], &nn), *bios = lee(argv[2], &nb), *zip = lee(argv[3], &nz), *bzip = lee(argv[4], &nbz);
    if (!neo || !bios || !zip || !bzip) { printf("faltan archivos\n"); return 2; }
    struct ngz_ent e[NGZ_MAX];
    int ne = ngz_lista(zip, nz, e, NGZ_MAX);
    CK(ne == 8, "8 chips en el .zip (%d)", ne);
    CK(ngz_es_zip(zip, nz) && ngz_parece_juego(zip, nz) && !ngz_parece_juego(bzip, nbz), "el juego parece de Neo Geo y neogeo.zip no");
    CK(ngz_busca(e, ne, "692-P1.P1") && !ngz_busca(e, ne, "692-p3.p3"), "buscar sin distinguir mayusculas");
    uint32_t t = ngz_tam_neo(e, ne);
    CK(t == 4096u + 0x100000u + 0x20000u + 0x10000u + 0x4000u + 0x1000u, "tamano montado %u", t);
    uint8_t *m = malloc(t), *aux = malloc(ngz_tam_aux(e, ne));
    CK(ngz_arma_neo(zip, nz, e, ne, m, t, aux, ngz_tam_aux(e, ne), "prueba") == 0, "se monta");
    /* la C entrelazada otra vez y la S tal cual: iguales a las del .neo */
    struct ng_neo h1, h2; ng_neo_cabecera(neo, nn, &h1); ng_neo_cabecera(m, t, &h2);
    const uint8_t *c1 = neo + 4096 + h1.p + h1.s + h1.m + h1.v1 + h1.v2, *c2 = m + 4096 + h2.p + h2.s + h2.m + h2.v1 + h2.v2;
    CK(h2.c == h1.c && !memcmp(c1, c2, h1.c), "la ROM C, entrelazada igual");
    CK(!memcmp(neo + 4096 + h1.p, m + 4096 + h2.p, h1.s), "la ROM S igual");
    int pmal = h1.p != h2.p; for (uint32_t i = 0; !pmal && i < h1.p; i++) pmal = neo[4096 + i] != m[4096 + (i ^ 1u)];
    CK(!pmal, "la ROM P, con p2 detras de p1, igual que la del .neo");   /* SOMA_1405_NEOGEO_ZIP: antes p2 iba al mega siguiente */
    CK(h2.v1 == 0x4000 && h2.v2 == 0, "V1 con v1 y v2 seguidos");
    CK(m[4096 + 0x200] == 0xFC && m[4096 + 0x201] == 0x33, "la P sigue con los bytes cambiados (la detecta ng_carga)");

    /* jugar los dos y comparar */
    emu_reserva = reserva_cuenta; emu_libera = free;
    const struct emu_sis *s = &EMU_NG;
    CK(emu_detecta("/roms/prueba.zip", zip, nz < 0x200 ? nz : 0x200, nz) == &EMU_NG, "Consolas reconoce el .zip");
    CK(!emu_detecta("/roms/neogeo.zip", bzip, 0x200, nbz), "y no la BIOS");
    void *a = calloc(1, s->tam), *b = calloc(1, s->tam);
    const uint8_t *pz[4] = { bios, 0, 0, 0 }; uint32_t pt[4] = { nb, 0, 0, 0 };
    CK(s->carga_piezas(a, neo, nn, pz, pt, -1, "/roms/prueba.neo") == 0, "el .neo con la BIOS suelta");
    const uint8_t *pzz[4] = { bzip, 0, 0, 0 }; uint32_t ptz[4] = { nbz, 0, 0, 0 };
    CK(s->carga_piezas(b, zip, nz, pzz, ptz, -1, "/roms/prueba.zip") == 0, "el .zip con neogeo.zip");
    struct ng *na = (struct ng *)a, *nb2 = (struct ng *)b;
    CK(!nb2->mvs && nb2->sfix && nb2->sm1 && nb2->lo, "de neogeo.zip: la BIOS de AES, sfix, sm1 y la tabla");
    CK(!strcmp(nb2->titulo, "prueba"), "titulo del nombre del archivo: '%s'", nb2->titulo);
    for (int i = 0; i < 60; i++) { s->cuadro(a, 1); s->cuadro(b, 1); }
    CK(!memcmp(na->pantalla, nb2->pantalla, sizeof na->pantalla), "la misma imagen");
    CK(!memcmp(na->ram, nb2->ram, 0x20) && nb2->ram[0x12] == 0x43, "la misma RAM y el Z80 responde");
    /* lo que no vale */
    uint8_t *mal = malloc(nz); memcpy(mal, zip, nz);
    const struct ngz_ent *c1e = ngz_busca(e, ne, "692-c1.c1");
    mal[c1e->off + 30 + 9 + 20] ^= 0x55;                                 /* un byte de los datos de c1 */
    void *c = calloc(1, s->tam);
    CK(s->carga_piezas(c, mal, nz, pzz, ptz, -1, "x.zip") != 0, "un chip estropeado no pasa (CRC)");
    memcpy(mal, zip, nz);
    for (uint32_t i = 0; i + 9 < nz; i++) if (!memcmp(mal + i, "692-c2.c2", 9)) memcpy(mal + i, "692-x2.x2", 9);
    struct ngz_ent e2[NGZ_MAX]; int ne2 = ngz_lista(mal, nz, e2, NGZ_MAX);
    CK(ne2 == 8 && ngz_tam_neo(e2, ne2) == 0, "sin c2 no es un juego entero");
    CK(s->no_juega(mal, nz) && strstr(s->no_juega(mal, nz), "chips"), "y lo dice: %s", s->no_juega(mal, nz));
    CK(ngz_lista(zip, 100, e2, NGZ_MAX) < 0 && ngz_lista(zip + 1, nz - 1, e2, NGZ_MAX) <= 8, "un .zip cortado no rompe nada");
    reservas = 0; CK(s->carga_piezas(c, zip, nz, pzz, ptz, -1, "x.zip") == 0 && reservas > 0, "cargar otro suelta lo anterior y reserva de nuevo");
    if (argc >= 7) {   /* SOMA_884_NEOGEO_ZIP: un texto delante y chips "prueba_p1.rom": de Neo Geo igual (antes: MSX por el .rom) */
        uint32_t nv, nm; uint8_t *var = lee(argv[5], &nv), *mz = lee(argv[6], &nm);
        CK(var && mz, "faltan las variantes del 884");
        if (var && mz) {
            char nom[200]; uint32_t tz = 0; const struct emu_sis *sz = 0;
            CK(!ngz_parece_juego(var, nv), "la primera entrada (leeme.txt) no parece de Neo Geo");
            CK(emu_zip_rom(var, nv, nv, nom, sizeof nom, &tz, &sz, 0) == 0 && sz == &EMU_NG && tz == nv, "pero el .zip entero si: %s", sz ? sz->nombre : "nada");
            CK(emu_zip_rom(zip, nz, nz, nom, sizeof nom, &tz, &sz, 0) == 0 && sz == &EMU_NG, "el de MAME tambien");
            CK(emu_zip_rom(mz, nm, nm, nom, sizeof nom, &tz, &sz, 0) == 0 && sz == &EMU_MSX && !strcmp(nom, "juego.rom"), "y uno de MSX sigue siendo de MSX");
            CK(emu_zip_rom(bzip, nbz, nbz, nom, sizeof nom, &tz, &sz, 0) != 0 || sz != &EMU_NG, "la BIOS (neogeo.zip) no es un juego");
            void *d = calloc(1, s->tam);
            CK(s->carga_piezas(d, var, nv, pzz, ptz, -1, "/roms/prueba.zip") == 0, "y se juega");
            for (int i = 0; i < 60; i++) s->cuadro(d, 1);
            CK(!memcmp(((struct ng *)d)->pantalla, na->pantalla, sizeof na->pantalla), "con la misma imagen que el .neo");
            free(d);
        }
        free(var); free(mz);
    }
    {   /* SOMA_724_BARRAS_NEOGEO: neogeo.zip trae la BIOS de AES y la de MVS: se usa la que pide el usuario, y el reloj va en hora */
        emu_hora_s = 1765454400;                                         /* 11/12/2025 12:00:00 */
        void *d = calloc(1, s->tam); struct ng *nd = (struct ng *)d;
        CK(s->carga_piezas(d, zip, nz, pzz, ptz, 0xFF | EMU_NG_MVS, "x.zip") == 0 && nd->mvs, "MVS pedido: la BIOS de recreativa de neogeo.zip");
        CK(nd->rtc.t[2] == 0x12 && nd->rtc.t[3] == 0x11 && (nd->rtc.t[4] >> 4) == 12 && nd->rtc.t[5] == 0x25, "el reloj del MVS, en la hora de SOMA");
        CK(s->carga_piezas(d, zip, nz, pzz, ptz, 0xFF | EMU_NG_AES, "x.zip") == 0 && !nd->mvs, "AES pedido: la de consola");
        CK(s->carga_piezas(d, zip, nz, pzz, ptz, -1, "x.zip") == 0 && !nd->mvs, "Auto: la primera (la de consola), como antes");
        emu_hora_s = 0; free(d);
    }
    free(a); free(b); free(c); free(m); free(aux); free(mal);
    printf("%s Neo Geo .zip (694): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
