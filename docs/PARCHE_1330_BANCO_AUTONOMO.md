# Parche 1330: un banco de pruebas de la navegación autónoma, y los fallos que ha encontrado

<!-- SOMA_1330_BANCO_AUTONOMO -->

Va encima del 1329. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## El banco

Encargos de uno o dos pasos a muchos, en páginas de prueba y en webs de verdad. Cómo se usa, los niveles y los resultados: [NAVEGADOR_BANCO.md](NAVEGADOR_BANCO.md).

- **En SOMA**: `navegador banco`. Hace veinticuatro encargos con el modelo que haya puesto y deja el informe en Descargas (`banco_navegador.txt`): si acaba, los pasos, en qué se va el tiempo, las fotos que faltan, los errores, las webs que no dejan pasar y las caídas. A lo crítico contesta siempre que no.
- **En la sesión**: `python3 tools/banco_web/autonomo.py`, con un guion en lugar del modelo, para medir el navegador y no lo listo que sea el modelo. Con `--sistema`, dentro de SOMA en QEMU.

## Fallos encontrados y arreglados

- **`window.location = "/otra"` no iba a ningún sitio.** Cambiaba la propiedad y la página se quedaba igual. Es una de las formas más corrientes de cambiar de página, y con ella fallaban buscadores y botones enteros (el de la RAE, por ejemplo). Tampoco iban `location = …`, `self.location = …` ni `top.location = …`.
- **Los `<script async>` paraban la página.** Se descargaban y ejecutaban en su sitio, como uno corriente. Ahora corre cada uno cuando llega, sin parar a los de detrás, que es lo que hace Chrome. Con eso, además, lo que la página les prepara unas líneas más abajo ya está puesto (tiempo.com daba un error por cada anuncio). Un `document.write` suyo no hace nada, también como en Chrome.
- **`setTimeout(f(), 0)`**, con `f` sin devolver nada, es un descuido corriente que en Chrome no hace nada. Aquí daba un error y paraba el script (aemet.es).
- **`location.search` y `document.URL`** dan la dirección como la escribe Chrome (el apóstrofo, `%27`).
- **La foto de un `data-src`**, que SOMA adelanta antes de que la página la pida, avisaba con un `load` de más.

En la navegación de SOMA:

- **Siete segundos parado en cada página corta.** Se esperaba a que creciera, por si aún estaba cargando. Ahora el motor dice si la página espera algo (la red, un script, un temporizador); si no, se sigue. En QEMU, un encargo de tres pasos ha pasado de 25 a 4 segundos sin contar al modelo.
- **Si lo que se va a pulsar se está moviendo**, se espera a que pare (medio segundo como mucho). Un aviso de cookies que sube desde abajo se quedaba sin pulsar.
- Con doce pestañas abiertas por la persona, SOMA no podía abrir ninguna. Ahora solo cuentan las suyas.
- Los nombres de los botones se leen mejor: «Cesta (3)» y no «Cesta ( 3 )»; y en una fila de enlaces con el mismo rótulo oculto, también lo que pone cada uno.

## Pruebas

`tests/web/1330` da lo mismo que Chrome (catorce formas de cambiar de página, el orden de los scripts, los temporizadores). El banco local entra en `test_motor_web_959.py 1330`. Las webs grabadas se ven igual que antes, salvo un trozo que cambia solo en tres de ellas. ASan, limpio en los encargos locales y en cuatro webs grabadas. Con un modelo de verdad y en el T480s no se ha probado.

## Archivos protegidos

`src/apps/web_page.c` (los `<script async>` y el aviso de más de las fotos adelantadas) y `src/agent/shell.c` (la ayuda de `navegador`). El autor dio permiso el 30 de diciembre de 2026.
