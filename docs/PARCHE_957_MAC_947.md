# Parche 957: la prueba del 947 no compilaba en el Mac

<!-- SOMA_957_MAC_947 -->

La prueba incluye `src/drivers/fb.c` entero. En un Mac con Apple Silicon el compilador define `__aarch64__` y `fb.c` toma la rama de la
Raspberry Pi (`rpi_fb.h`), que la prueba no tiene. La regla de CLAUDE.md para estos casos es omitirla diciéndolo; en Linux x86_64 (la otra
mitad de la CI) se sigue pasando.

`tools/mac_check.py` lo detectaba. El fallo fue al entregar: la comprobación en segundo plano apuntaba el resultado del Mac, pero la
línea final que se miraba solo recogía el del resto. Ya suma los dos.
