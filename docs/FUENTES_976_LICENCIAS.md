# Letras de respaldo del navegador

<!-- SOMA_976_EMOJI -->

Van dentro del proceso del navegador (`src/user/web_letras.c`) y se abren la primera vez que una página las necesita.

| Archivo | Qué es | Autores | Licencia |
|---|---|---|---|
| `src/fonts/respaldo/emoji_twemoji.woff2` | Emoji en color: la fuente del paquete `twemoji-colr-font` 15.0.3, sin cambios | Dibujos: Twemoji, © Twitter, Inc y colaboradores. Fuente: Mozilla (twemoji-colr) | Dibujos: CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Fuente: SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| `src/fonts/respaldo/simbolos.woff2` | Símbolos y otras escrituras: los signos de DejaVu Sans 2.37 que no estaban en la letra del navegador | Bitstream, Inc. (Vera); los cambios de DejaVu son de dominio público | Bitstream Vera / DejaVu (`docs/licencias/Bitstream-Vera-DejaVu.txt`) |
| (dentro del anterior) | 305 símbolos que DejaVu no tiene | Noto Sans Symbols 2, © The Noto Project Authors | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |

Para regenerar los símbolos: `python3 tools/letras_976.py DejaVuSans.ttf NotoSansSymbols2.woff2` (necesita `fontTools` y `brotli`).
