/* SOMA_976_EMOJI: letras de respaldo del navegador, comprimidas (WOFF2): 0 los emoji en color (Twemoji, COLR), 1 simbolos y otras escrituras, 2 chino, japones y coreano (SOMA_1133). Solo van en
 * el proceso del navegador: web_font.c las pide la primera vez que hacen falta. Rutas relativas a la raiz del proyecto, desde donde corre make.
 * Licencias: docs/FUENTES_976_LICENCIAS.md */
#include <stdint.h>
__asm__(".section .rodata\n"
        ".balign 4\n.globl letras_emoji\n.globl letras_emoji_fin\nletras_emoji:\n.incbin \"src/fonts/respaldo/emoji_twemoji.woff2\"\nletras_emoji_fin:\n.byte 0\n"
        ".balign 4\n.globl letras_simb\n.globl letras_simb_fin\nletras_simb:\n.incbin \"src/fonts/respaldo/simbolos.woff2\"\nletras_simb_fin:\n.byte 0\n"
        ".balign 4\n.globl letras_chino\n.globl letras_chino_fin\nletras_chino:\n.incbin \"src/fonts/respaldo/chino.woff2\"\nletras_chino_fin:\n.byte 0\n"
        ".previous\n");
extern const uint8_t letras_emoji[], letras_emoji_fin[], letras_simb[], letras_simb_fin[], letras_chino[], letras_chino_fin[];
int web_letras(int i, const uint8_t **d, uint32_t *n)
{
    if (i == 0) { *d = letras_emoji; *n = (uint32_t)(letras_emoji_fin - letras_emoji); return 1; }
    if (i == 1) { *d = letras_simb; *n = (uint32_t)(letras_simb_fin - letras_simb); return 1; }
    if (i == 2) { *d = letras_chino; *n = (uint32_t)(letras_chino_fin - letras_chino); return 1; }
    return 0;
}
