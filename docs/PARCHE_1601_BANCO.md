# Parche 1601: el banco del escritorio

<!-- SOMA_1601_BANCO -->

Va encima del 1600. La línea de trabajo está en [GRAFICA_PLAN.md](GRAFICA_PLAN.md): es la otra mitad de su fase A.

## Para qué sirve

Para saber si un cambio en el escritorio lo mejora o lo empeora hay que medir **siempre lo mismo**, y en el equipo de verdad: en QEMU todo va más lento y no hay vatios. `make banco-escritorio` ya lo hace desde fuera, por la consola serie de QEMU. En el portátil no hay consola serie.

La orden nueva lo hace SOMA sola:

```
escritorio banco
```

Tarda minuto y medio. No hay que tocar el ratón ni el teclado mientras dura. Al acabar dice dónde ha guardado el informe: `BANCO.TXT` del pendrive y `/banco.txt`. Con `escritorio banco estado` se ve cómo va o dónde quedó el último.

## Qué mide

Siete escenas, siempre las mismas y en el mismo orden, seis segundos cada una:

1. El escritorio vacío.
2. Una ventana quieta (la Calculadora).
3. Cinco ventanas quietas (se añaden Paint, la Terminal, Ajustes y Archivos, que queda delante).
4. El puntero dando vueltas sobre la ventana de delante, girando la rueda.
5. Arrastrar en círculo la ventana de delante.
6. Las cinco ventanas, translúcidas (al 85 %) y quietas.
7. Arrastrar con las ventanas translúcidas.

De cada una deja:

- **Lo que dice `escritorio medir`**: cuánto trabaja cada vuelta del escritorio, qué ventana se lleva más tiempo y cuánto cuesta volcar a la pantalla.
- **Lo que dice `rendimiento`**: fotogramas por segundo y tiempo entre fotogramas (p50, p95 y p99).
- **El consumo**: vatios del paquete, de los núcleos y de la gráfica, la ocupación de cada núcleo y el ritmo de descarga de la batería.
- **La memoria de dibujo**: el búfer de pantalla, las capas de transparencia y las copias de las ventanas.

La escena 5 es el criterio del plan para la fase C: con cinco ventanas abiertas, mover una tiene que ir a 50 fotogramas por segundo o más.

## Cómo se usa para comparar

Se pasa antes y después de un cambio, en el mismo equipo y en las mismas condiciones, y se comparan los dos archivos. Para que valga:

- **Recién arrancado y con el escritorio vacío.** El banco no cierra ventanas que no ha abierto él, por si tienen algo sin guardar: si hay alguna, lo dice y no empieza.
- **Con la batería, sin el cargador**, si se quiere el dato de la descarga. Con el cargador puesto lo avisa; los vatios del paquete valen igual.
- Con el mismo brillo y el mismo perfil de energía las dos veces.

## Lo que no hace todavía

Vídeo, juegos y Modelado 3D no están entre las escenas. Los juegos se miden con `megadrive medir`. Entrarán cuando el plan llegue a los planos de hardware (fase F), que es donde hacen falta.

## Cómo está hecho

- `src/core/banco_guion.h`: las escenas, el camino del puntero (un círculo de 64 pasos, uno cada 16 ms) y el recorte del registro. No toca el sistema.
- `src/core/banco_esc.c`: el hilo que pasa las escenas. Abre las ventanas con las órdenes de siempre, mueve el puntero como un ratón USB (`mouse_inject`) y mide con lo que ya había. El informe es lo que va escribiendo en el registro del núcleo, recortado desde su primera línea.
- `src/ui/gui_banco.c`: lo poco que el banco necesita leer del escritorio (cuántas ventanas hay y dónde está la de delante).

La opacidad de las ventanas se cambia solo mientras duran las dos últimas escenas, sin guardarla, y se deja como estaba. Al acabar se cierran las cinco ventanas.

La orden cuelga de `escritorio` (`shell_apps.c`) porque la tabla de órdenes está en un archivo protegido; por lo mismo no sale en su ayuda.

## Pruebas

- `tests/test_banco_1601.c`: las escenas, el círculo (empieza y acaba en el mismo punto, sin saltos) y el recorte del registro.
- `tests/prueba_banco_1601.py`, en QEMU: el banco entero. Pasan las siete escenas, cada una con su medida; el arrastre mueve la ventana de verdad; la opacidad vuelve a su valor; no queda ninguna ventana abierta; el informe se guarda en `/banco.txt`; y con una ventana abierta, el banco no empieza.

**En el T480s no se ha pasado.** Es lo siguiente, junto con la sonda del 1600: arrancar, escribir `escritorio banco`, esperar y mandar `BANCO.TXT`. Ese archivo será la línea base del plan.
