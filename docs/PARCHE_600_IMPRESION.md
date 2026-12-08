# Parche 600 — Imprimir sin controladores (IPP Everywhere)

<!-- SOMA_600_IMPRESION -->

Sugerencia 7 de la valoración. SOMA no podía imprimir. Casi todas las impresoras de red de los últimos diez años hablan
**IPP Everywhere**: no hace falta controlador, basta con preguntarles qué aceptan y mandarles un formato estándar.

## Cómo funciona

1. **Buscar** (`imprimir buscar`): el explorador de la red local (SOMA_437) barre la red. A cada equipo con el puerto 631 se le
   pregunta por IPP (*Get-Printer-Attributes*) su modelo, su estado y lo que acepta. La primera encontrada queda elegida. También
   se puede elegir a mano: `imprimir usar 192.168.1.30` (se guarda en `/etc/impresora.conf`).
2. **Imprimir** (`imprimir <archivo> [copias N] [doble] [gris]`, o **Imprimir…** en el menú del procesador de textos):
   - un PDF va tal cual; un documento (.docx, .odt, .md, .txt, .html, .tex, .sdoc) se convierte antes a PDF, el mismo que sale con
     *Exportar a PDF*;
   - si la impresora acepta PDF, se le manda el PDF;
   - si no, cada página se dibuja a su resolución (300 ppp) con el lector de PDF de SOMA y se manda en **PWG Raster** (el formato
     que toda impresora IPP Everywhere acepta), en color o en gris según pueda y se pida;
   - *Print-Job* con copias, doble cara y modo de color, y luego se sigue el trabajo (*Get-Job-Attributes*) hasta «Impreso» o
     hasta saber por qué no.
3. `imprimir estado` dice cómo va; `imprimir impresoras`, las encontradas.

Todo va en su propio hilo («imprime»): el escritorio no espera. La red pasa por el proceso aislado de siempre (netsvc). IPP y PWG
Raster son código propio, pequeño y sin memoria dinámica (`src/net/ipp.c`, `src/apps/pwg.c`).

Límites: impresoras de red IPP (no USB, no las que solo hablan el puerto 9100 o protocolos propios); sin cifrado IPPS todavía.

## Comprobado

- `tests/prueba_impresion_600.py` (nueva, QEMU), contra dos impresoras falsas que leen IPP de verdad:
  - la que acepta PDF recibe el PDF entero del documento, con 2 copias;
  - la que solo acepta PWG Raster recibe una página A4 a 300 ppp en gris con el texto dibujado;
  - SOMA sigue los dos trabajos hasta «Impreso» (11/11).
- `tests/test_ipp_600.c` (nueva): peticiones, respuestas, mensajes cortados y basura, y PWG Raster comprimido que se descomprime
  igual en color y en gris (22/22).
- x86_64 y aarch64 compilan sin avisos. Necesita `make`.
