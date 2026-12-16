/* SOMA_854_JUEGOTECA_EXPORTA: importar una Juegoteca la junta con la tuya (jt_col_mezcla y jt_fis_lee), sin borrar nada. */
#include <stdio.h>
#include <string.h>
#include "juegoteca.h"
static int fallos, n;
#define CK(c, m) do { n++; if (!(c)) { fallos++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
int main(void)
{
    const char *mia = "SOMA-JUEGOTECA 1\nmd:sonic the hedgehog\t0\t5\t2\t120\t1000\tLo tengo de pequeno\nmd:altered beast\t1\t-1\t0\t0\t0\t\n";
    CK(jt_col_lee(mia, (uint32_t)strlen(mia)) == 2 && !jt_col_sucia(), "la mia");
    const char *llega = "SOMA-JUEGOTECA 1\nmd:sonic the hedgehog\t1\t9\t0\t60\t2000\tComprado en 1992\\nCaja original\n"
                        "md:altered beast\t0\t7\t3\t0\t0\t\nnes:tetris\t1\t-1\t0\t5\t0\tDe otro equipo\n";
    CK(jt_col_mezcla(llega, (uint32_t)strlen(llega)) == 3 && jt_mio_n() == 3 && jt_col_sucia(), "se juntan: tres juegos");
    struct jt_mio *s = jt_mio("md:sonic the hedgehog", 0), *a = jt_mio("md:altered beast", 0), *t = jt_mio("nes:tetris", 0);
    CK(s && s->fav == 1 && s->nota == 9 && s->estado == 2 && s->minutos == 120 && s->ultima == 2000, "Sonic: favorito, la nota que llega, el estado que habia, los minutos y la fecha mayores");
    CK(s && !strcmp(s->notas, "Lo tengo de pequeno\nComprado en 1992\nCaja original"), "Sonic: las notas de las dos");
    CK(a && a->fav == 1 && a->nota == 7 && a->estado == 3, "Altered Beast: sigue de favorito aunque llegue sin serlo");
    CK(t && t->fav == 1 && t->minutos == 5 && !strcmp(t->notas, "De otro equipo"), "Tetris: nuevo");
    CK(jt_col_mezcla(llega, (uint32_t)strlen(llega)) == 3 && !strcmp(s->notas, "Lo tengo de pequeno\nComprado en 1992\nCaja original"), "importar dos veces no repite las notas");
    const char *f1 = "SOMA-JUEGOTECA-FISICO 1\nmd:sonic the hedgehog\t20240105\t1999\t\n";
    const char *f2 = "SOMA-JUEGOTECA-FISICO 1\nmd:sonic the hedgehog\t0\t-1\t\nmd:altered beast\t19920301\t-1\t\n";
    CK(jt_fis_lee(f1, (uint32_t)strlen(f1)) == 1 && s->fisico && s->compra == 20240105 && s->precio == 1999, "en fisico");
    CK(jt_fis_lee(f2, (uint32_t)strlen(f2)) == 2 && s->compra == 20240105 && s->precio == 1999 && a->fisico && a->compra == 19920301 && a->precio == -1, "lo que llega sin fecha ni precio no borra los que habia");
    CK(jt_col_mezcla("basura", 6) == 0 && jt_mio_n() == 3, "sin cabecera, nada");
    CK(jt_col_lee(mia, (uint32_t)strlen(mia)) == 2 && jt_mio_n() == 2, "leer (no juntar) sigue vaciando antes");
    printf("test_exporta_854: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
