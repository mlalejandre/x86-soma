# Parche 1311: memoria nueva para JavaScript sin tocarla antes de usarla, y las pausas del recolector

<!-- SOMA_1311_MEMORIA -->

Va encima del 1310. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Pasos B1 y B7 del plan.

- **Un trozo nuevo de memoria se reparte avanzando** (`avanza`, `web_js_gc.c`). Antes, al pedir 64 KB se recorrían enteros para enlazar todos sus huecos antes de usar el primero: era el 2,4 % del
  tiempo en las webs pesadas. Ahora cada hueco se toca al darlo. Antes de barrer, lo que quede sin dar pasa a ser hueco corriente (`avanza_cierra`).
- **Se mide cuánto para el recolector**: el total, la peor pausa y cuántas hay de menos de 5 ms, de 16, de 50 y de más (`wjs_gc_pausas`; en el banco, con `BANCO_MIDE=1`). En las webs grabadas, la
  peor es de unos 50 a 100 ms, con dos a cinco recogidas en los primeros ocho segundos.

Enseñar la peor pausa en `navegador fluidez` pide cambiar `web_r3_abi.h` y `websvc.c`, que son protegidos: queda pendiente del permiso del autor.

## Comprobado

`add_chunk` deja de salir en el perfil de bbc.com y aemet.es. Las pruebas del recolector (`test_web_js_gc_189`, con y sin cuarentena) y `test_motor_web_959`.

## Archivos protegidos

Ninguno.
