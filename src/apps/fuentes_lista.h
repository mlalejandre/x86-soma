/* SOMA_517_FUENTES: las familias de letra anadidas al sistema (ademas de DejaVu, Liberation Sans y las propias Orbital y Tecnica).
 * Solo la lista (nombres, tipo, si tienen negrita): sin datos, para que la puedan usar el editor de documentos, los ajustes y las
 * pruebas sin enlazar nada. Los bytes de cada cara estan en web_font.c (web_fuentes_extra.h) y se leen con fx_datos().
 * El ORDEN es parte del formato: los documentos y los ajustes guardan el numero. Solo se anade al final.
 * Solo familias sin nombre reservado de la OFL (las caras van recortadas: ver tools/fuentes_517.py). */
#ifndef SOMA_FUENTES_LISTA_H
#define SOMA_FUENTES_LISTA_H
#include <stdint.h>

#define FX_NFAM  14
#define FX_SANS  0
#define FX_SERIF 1
#define FX_MONO  2
#define FX_ROTULO 3                 /* de rotulo: titulares, carteles */

struct fx_fam { const char *nombre, *clave, *nota; uint8_t tipo, negrita; };
static inline const struct fx_fam *fx_tab(void)
{
    static const struct fx_fam T[FX_NFAM] = {
        { "Roboto",          "roboto",       "palo seco neogrotesca (Android)",           FX_SANS,   1 },
        { "Open Sans",       "opensans",     "palo seco humanista muy legible",           FX_SANS,   1 },
        { "Fira Sans",       "firasans",     "palo seco humanista (Mozilla)",             FX_SANS,   1 },
        { "Montserrat",      "montserrat",   "geom\303\251trica de r\303\263tulos urbanos",             FX_SANS,   1 },
        { "DM Sans",         "dmsans",       "geom\303\251trica de bajo contraste",                 FX_SANS,   1 },
        { "Comic Relief",    "comicrelief",  "informal, anchos de Comic Sans",            FX_SANS,   1 },
        { "Anton",           "anton",        "condensada para titulares",                   FX_ROTULO, 0 },
        { "Archivo Black",   "archivoblack", "grotesca muy negra para r\303\263tulos",             FX_ROTULO, 0 },
        { "Liberation Serif","libserif",     "con serifa, anchos de Times",               FX_SERIF,  1 },
        { "DejaVu Serif",    "dejavuserif",  "con serifa, amplia y clara",                FX_SERIF,  1 },
        { "Caladea",         "caladea",      "con serifa, anchos de Cambria",             FX_SERIF,  1 },
        { "Crimson Text",    "crimson",      "con serifa de libro, estilo Garamond",      FX_SERIF,  1 },
        { "Gelasio",         "gelasio",      "con serifa, anchos de Georgia",             FX_SERIF,  1 },
        { "Cardo",           "cardo",        "con serifa cl\303\241sica para humanidades",       FX_SERIF,  1 },
    };
    return T;
}
static inline int fx_n(void) { return FX_NFAM; }
static inline const char *fx_nombre(int i) { return i >= 0 && i < FX_NFAM ? fx_tab()[i].nombre : ""; }
static inline const char *fx_clave(int i) { return i >= 0 && i < FX_NFAM ? fx_tab()[i].clave : ""; }
static inline const char *fx_nota(int i) { return i >= 0 && i < FX_NFAM ? fx_tab()[i].nota : ""; }
static inline int fx_tipo(int i) { return i >= 0 && i < FX_NFAM ? fx_tab()[i].tipo : FX_SANS; }
static inline int fx_con_negrita(int i) { return i >= 0 && i < FX_NFAM ? fx_tab()[i].negrita : 0; }
static inline const char *fx_generica(int i) { int t = fx_tipo(i); return t == FX_SERIF ? "serif" : t == FX_MONO ? "monospace" : "sans-serif"; }
/* familia por nombre (sin distinguir mayusculas; acepta la clave); -1 si no es de la lista */
static inline int fx_busca(const char *s)
{
    if (!s) return -1;
    for (int i = 0; i < FX_NFAM; i++) {
        const char *ns[2] = { fx_tab()[i].nombre, fx_tab()[i].clave };
        for (int k = 0; k < 2; k++) {
            const char *a = s, *b = ns[k];
            while (*a == ' ' || *a == '\'' || *a == '"') a++;
            while (*a && *b) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); if (x != y) break; a++; b++; }
            if (!*b && (!*a || *a == '\'' || *a == '"' || *a == ',' || *a == ';')) return i;
        }
    }
    return -1;
}
/* bytes de la cara (negrita: la negrita si la tiene); 0 si no esta en este programa (el navegador aislado no las lleva) */
int fx_datos(int i, int negrita, const uint8_t **d, uint32_t *n);
#endif
