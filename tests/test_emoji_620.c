/* SOMA_620_EMOJI: los datos de los emoji (src/core/emoji.c): todos se descomprimen enteros, el indice los encuentra, la escala
 * conserva el color, y UTF-8 */
#include <stdio.h>
#include <string.h>
#include "../src/core/emoji.h"
static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    static uint32_t im[1024], o[64 * 64];
    int n = emoji_n(), malos = 0, vacios = 0;
    for (int i = 0; i < n; i++) {
        uint32_t cp = emoji_cp(i);
        if (!emoji_tiene(cp) || emoji_decodifica(cp, im)) { malos++; continue; }
        int op = 0; for (int k = 0; k < 1024; k++) op += (im[k] >> 24) > 128;
        if (op < 60) vacios++;
    }
    CK(n > 300 && !malos && !vacios, "%d emoji, %d mal, %d casi vacios", n, malos, vacios);
    CK(emoji_tiene(0x1F600) && emoji_tiene(0x2764) && !emoji_tiene('A') && !emoji_tiene(0xE9) && !emoji_tiene(0x1F1EA), "tiene los que tiene");
    CK(emoji_ncat() == 7 && !strcmp(emoji_nombre_cat(0), "Caras") && emoji_cat(0) == 0, "categorias");
    emoji_decodifica(0x1F600, im);
    emoji_escala(im, o, 16);
    uint32_t c = o[8 * 16 + 4];                                      /* la cara sonriente es amarilla */
    CK((c >> 24) > 200 && ((c >> 16) & 255) > 180 && ((c >> 8) & 255) > 120 && (c & 255) < 120, "escalada sigue amarilla (%08x)", c);
    CK(o[0] >> 24 < 40, "y la esquina transparente");
    emoji_escala(im, o, 64); CK((o[32 * 64 + 10] >> 24) > 200, "ampliada tambien");
    char u[5]; CK(emoji_utf8(0x1F600, u) == 4 && !strcmp(u, "\xF0\x9F\x98\x80") && emoji_utf8(0x2764, u) == 3 && !strcmp(u, "\xE2\x9D\xA4"), "UTF-8");
    printf("test_emoji_620: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
