# SOMA_1133_CHINO - chino, japonés y coreano

Esas letras salían como «????». El navegador lleva ahora una letra con 14.384 caracteres: los de las normas de cada idioma (GB 2312, Big5 nivel 1, JIS X 0208 y KS X 1001), con los signos de puntuación, el hiragana, el katakana y las
sílabas coreanas. Es Noto Sans (la que usa Chrome en Linux y en Android), con licencia libre.

- Ocupa 1,8 MB comprimida y va dentro del proceso del navegador, como los emoji. Se abre la primera vez que una página la necesita: unos 60 ms, una sola vez. A las demás páginas no les cuesta nada.
- El renglón crece a lo que pide esa letra cuando la página no dice su altura, igual que en Chrome. Las líneas se parten por los mismos sitios.
- La negrita se hace engordando la letra normal, y la cursiva, inclinándola.

Probado con yahoo.co.jp, naver.com, sina.com.cn y nhk.or.jp.

## El tamaño del navegador

El núcleo no lanza programas de más de 12 MiB. El proceso del navegador ocupaba 11,9 y con esta letra se pasaba: compilaba bien, pero al abrirlo salía la página en blanco. Se vio en QEMU.

- Tres MiB de memoria de trabajo que iban fijos en el programa (los dibujos de letra ya hechos y la mesa donde se descomprimen las fuentes) se piden ahora cuando hacen falta. El proceso ocupa 10,7 MiB, menos que antes.
- `tools/programas_mod.py` mide los programas al compilar: si uno no se podría lanzar, **la compilación falla y dice por qué**.

## Lo que queda

- Un mismo carácter se dibuja igual en chino y en japonés (algunos cambian un poco de un país a otro).
- El título de la ventana y de la pestaña los escribe el escritorio, que no tiene estas letras: ahí siguen saliendo «?».
- El árabe, el hebreo y el tailandés necesitan además escribir de derecha a izquierda o unir las letras: no están.

## Pruebas

Bloque 1133 de `tests/test_motor_web_959.py`: anchos y altos de 50 textos, con lo que da Chrome. La letra se regenera con `tools/letras_1133.py`; licencia en `docs/FUENTES_976_LICENCIAS.md`.

No se ha tocado ningún archivo protegido.
