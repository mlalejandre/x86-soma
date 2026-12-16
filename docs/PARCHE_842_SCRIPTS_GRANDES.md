# Parche 842: scripts grandes (YouTube llegaba cortado)

Marca: `SOMA_842_SCRIPTS_GRANDES`.

## El problema

En YouTube la página se quedaba en el esqueleto gris. La consola (827) decía:

> Uncaught SyntaxError: cadena sin cerrar (col 7: {name:"In) (…/ytmainappweb.base_module_set.en_US…)

El script no estaba mal. Llegaba **cortado**:

- el navegador bajaba cada `<script src>` con un tope de 2 MiB, y el módulo base de YouTube es más grande;
- al llegar al tope (también al descomprimir brotli o gzip), lo recibido se daba por bueno sin decir nada;
- el analizador encontraba el final del archivo a mitad de una cadena.

`fetch`/`XHR` tenía el mismo problema con 4 MiB. Ese tope también lo usan los módulos `import` y los `.wasm` grandes.

## Lo que cambia

- **Topes nuevos** (`web_page.c`):
  - un script puede tener hasta 16 MiB (6 MiB en equipos con poca memoria);
  - `fetch`/`XHR` llega hasta 24 MiB (6 MiB en equipos con poca memoria).
  - Los nuevos topes se aplican a todas las vías: los `<script src>` de la página, los dinámicos, la descarga en segundo
    plano y la adelantada.
- **Una respuesta cortada se reconoce** (`web_net.c`): si al descomprimir se llega al tope, la respuesta queda marcada como
  cortada (`WN_CORTE_TAMANO`), igual que cuando el tope se alcanza en la red.
- **Lo cortado no se usa**:
  - un script incompleto no se ejecuta. En la consola sale en rojo «script demasiado grande, no se ejecuta: …», o «cortado
    (tiempo agotado / la conexión se rompió)», y el `<script>` recibe `error`;
  - un `fetch` incompleto es un error de red, no datos a medias;
  - nada de eso entra en la caché.

## Pruebas

- **`tests/test_scripts_grandes_842.py`**: prueba de fuente (11 comprobaciones).
- **QEMU**: `navegador wasm`, `navegador worker` y `navegador hilos` siguen dando BIEN.
- **Con YouTube**: desde el entorno de pruebas no se llega a YouTube. Hay que comprobarlo en el equipo.

## Lo que puede venir después

Con el script entero, YouTube puede encontrarse con el siguiente límite: la memoria del proceso del navegador. Analizar un
script cuesta unos 64 bytes de montón por byte de fuente. Si no cabe, el motor lo rechaza con un mensaje claro: «script
demasiado grande para la memoria del navegador».
