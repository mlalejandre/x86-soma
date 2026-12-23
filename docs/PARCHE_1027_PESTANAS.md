# Parche 1027: sOMA abre pestañas para enseñarte varias opciones, y pedírselo desde el sistema es lo mismo que pedírselo en el navegador

<!-- SOMA_1027_PESTANAS -->

Dos cosas que pediste al usar los modos.

## Pestañas

- Dos acciones nuevas para el modelo: `NUEVA dirección` (la abre en una pestaña nueva y pasa a ella) y `PESTANA n`.
- Con más de una pestaña, el modelo recibe la lista: número, título, dirección y cuál está viendo.
- Las instrucciones le dicen que, si se piden varias opciones o comparar, deje cada una en su pestaña y lo cuente al acabar.
- Como mucho 12 pestañas abiertas; con más, tiene que reutilizar.
- Cambiar de pestaña es mirar y no pregunta. `NUEVA` tiene el riesgo de `IR`.
- Que el modelo abra o cambie de pestaña no cuenta como que la persona ha tocado la página. Si las cambias tú, sí, y se para.

## Desde el sistema

- `ar_navega` reconoce el encargo: nombrar el navegador («usa el navegador para…», «navega…»), comparar precios, pedir pestañas, o un sitio con su dirección y algo que hacer en él («entra en renfe.com y…»).
- No cuenta abrir una página sin más («abre marca.com»), que sigue siendo una orden, ni lo que es de archivos o de ajustes.
- `browser_haz_soma` abre el navegador, arranca el encargo en autónomo, espera y devuelve a SOMA lo último que dijo.

## Pruebas

- `tests/test_navega_1027.c`: 22 frases.
- `tests/test_nav_agente_1024.c`: las acciones nuevas (172 comprobaciones en total).
- `tests/test_motor_web_959.py 1027`: un guion que abre pestañas en el banco, también con ASan.
- `navegador modos`: tres comprobaciones nuevas.

## Qué falta

- Que el modelo de SOMA sepa que tiene `navegador haz` cuando orquesta varias tareas: la descripción de las órdenes está en `shell.c`, protegido. Con tu permiso cambio esa línea.
- El modelo no cierra pestañas.
