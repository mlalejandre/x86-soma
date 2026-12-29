# Parche 1297: el ritmo de los cuadros, y un medidor de fluidez para cualquier página

<!-- SOMA_1297_RITMO -->

Va encima del 1296. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## Qué pasaba

- **El tiempo de pintar no contaba.** El motor calculaba «vuelve dentro de 16 ms» y después pintaba; la espera empezaba al acabar. Una animación que tarda 11 ms en pintarse iba a 37 cuadros por segundo teniendo tiempo de sobra para 60.
- **Mientras llegaban las fotos, todo iba a cuatro cuadros por segundo.** Desde el 342, para no repintar la página con cada foto, se pintaba como mucho cada 250 ms. Valía también para una animación, lo que se escribe o el botón bajo el ratón, y en un periódico las fotos tardan varios segundos.
- **Volver a colocar la página esperaba el triple de lo que cuesta**, también con la página ya cargada y como respuesta a un clic.

## Qué cambia

- Lo que se tarda en pintar se descuenta de la espera.
- Con fotos llegando se espera según lo que costó pintar la última vez (cuatro veces eso, entre 32 y 250 ms), y con la mano en el ratón o el teclado, un solo cuadro. Desde el 1132 casi todos los cambios cuestan 1 o 2 ms.
- Con la página cargada se vuelve a colocar esperando solo lo que cuesta, y al momento si es la respuesta a un movimiento, un clic o una tecla. Mientras carga, como antes.
- `tools/banco_web/fluidez.py`: cuadros por segundo, coste de mover el ratón y de desplazarse en veintiuna páginas de todo tipo y en las webs grabadas, con antes y después.
- `navegador fluidez` en SOMA: la primera vez empieza a medir; la segunda dice cuántos fotogramas ha dado el motor, lo que ha costado pintarlos y cuánto ha tardado en contestar al ratón, los clics y las teclas.

## Medidas

Cuadros por segundo en el banco (`fluidez.py`):

| Página | Antes | Ahora |
|---|---|---|
| Animación de CSS sobre un bloque grande | 37 | 60 |
| Fondo con degradado animado | 45 | 60 |
| Tarjeta con sombra de `filter` y un texto que cambia | 38 | 60 |
| 200 círculos de un SVG que cambian | 35 | 60 |
| Contador mientras llegan 40 fotos | 4 | 31 |

En QEMU la orden nueva da su informe y las animaciones van; allí todo cuesta unas ocho veces más y los números no sirven para comparar. **Falta verlo en el T480s.**

## Pruebas

Bloque 1297 de `tests/test_motor_web_959.py`: con treinta fotos llegando una a una, un contador tiene que pintarse al menos 30 veces en tres segundos (antes, 12). El 1113 y el 1132, que comprueban punto por punto lo que se repinta, siguen bien.

## Archivos protegidos

`src/user/websvc.c`, `src/apps/web_page.c`, `src/arch/x86_64/web_r3.c` y `web_r3.h`, con el permiso del autor del 22 de diciembre para los parches del navegador.
