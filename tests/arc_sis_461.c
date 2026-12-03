/* SOMA_461_FORMATOS: herramienta del anfitrion para tests/test_arc_461.py: la capa del sistema del Compresor (arc.c) de verdad, sobre
 * una unidad /usuario falsa (tests/arc_sis_host.h), sin servicio aislado (los descompresores aqui mismo).
 *   arc_sis_461 lista RAIZ /usuario/ARCHIVO [CLAVE]
 *   arc_sis_461 saca  RAIZ /usuario/ARCHIVO /usuario/DESTINO [CLAVE]
 *   arc_sis_461 prueba RAIZ /usuario/ARCHIVO [CLAVE] */
#include "arc_sis_host.h"
#include "arc.h"

static struct arc_prog P;
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "uso: arc_sis_461 lista|saca|prueba RAIZ RUTA [DESTINO] [CLAVE]\n"); return 2; }
    snprintf(RAIZ, sizeof RAIZ, "%s", argv[2]);
    const char *ruta = argv[3];
    int saca = !strcmp(argv[1], "saca");
    const char *dest = saca ? (argc > 4 ? argv[4] : 0) : 0;
    const char *clave = saca ? (argc > 5 ? argv[5] : 0) : (argc > 4 ? argv[4] : 0);
    struct arc_abierto *a = calloc(1, sizeof *a);
    char err[400];
    int r = arc_abre_clave(ruta, a, clave, &P, err, sizeof err);
    if (r) { printf("error %d %s\n", r, err); free(a); return 1; }
    printf("formato %s\n", arc_formato_nombre(a->formato));
    if (!strcmp(argv[1], "lista")) {
        for (uint32_t i = 0; i < a->l.n; i++) {
            const struct arc_ent *e = &a->l.e[i];
            printf("%c %llu%s %08x %d %s\n", e->tipo == ARC_T_CARPETA ? 'd' : e->tipo == ARC_T_ENLACE ? 'l' : e->tipo == ARC_T_OTRO ? 'o' : 'f',
                   (unsigned long long)e->tam, (e->extra & ARC_X_TAM_NO) ? "?" : "", e->crc, e->cifrado, arc_nombre(&a->l, i));
        }
        printf("total %u\n", a->l.n);
    } else {
        r = arc_extrae(a, 0, 0, dest, clave, ARC_X_SOBRESCRIBE, &P, err, sizeof err);
        printf("%s %d ok=%u mal=%u saltados=%u %s\n", r ? "error" : "bien", r, P.ok, P.mal, P.saltados, err);
    }
    arc_cierra(a); free(a);
    return r ? 1 : 0;
}
