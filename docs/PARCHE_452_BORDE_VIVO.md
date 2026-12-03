# Parche 452: el borde de la ventana brilla mientras su programa trabaja

Mientras el programa de una ventana está ocupado, un **destello luminoso gira por su borde**: una cabeza casi blanca con una estela
de color que se apaga, sobre un brillo tenue de todo el marco. Al terminar, el borde vuelve a ser el de siempre.

## Cuándo

| Ventana | Ocupada mientras… |
|---|---|
| Navegador | carga una página |
| Terminal | ejecuta una orden en segundo plano (las lentas: python, `buscar`, `prueba`…) |
| Chat | el agente prepara la respuesta |
| Red local | busca equipos |
| Wikipedia | carga un artículo, comprueba o descarga |
| Calculadora | calcula |
| Procesador de textos y hoja de cálculo | esperan la respuesta de la IA |
| Partituras | toca o graba |

La ventana activa brilla en azul y las de detrás en violeta; el destello no se pinta sobre las ventanas que tiene delante. Con el
orbe abierto (tecla Windows) no se pinta. `escritorio borde off` lo quita y `escritorio borde on` lo vuelve a poner.

## Cómo está hecho

- **`src/drivers/fb.c`** — `fb_halo(i, …)`: hasta 6 destellos. Como el puntero, se pintan en la pantalla al volcar
  (`fb_present`) y nunca en el bufer de dibujo: en cada volcado la franja del borde del destello anterior se vuelve a copiar del
  bufer y el destello se pinta en su nueva posición mezclado con lo que hay debajo. Así no hace falta repintar la ventana para
  animarlo y el programa no se entera. Cada píxel de la franja (8 px por fuera, 3 por dentro) sabe por dónde va del recorrido del
  borde (rectas y esquinas redondeadas) y a qué distancia está; con eso salen la estela y el halo. Funciona también con la
  resolución escalada (Ajustes → Pantalla) y en pantallas de 16 o 24 bits.
- **`src/ui/gui_borde.c`** — decide qué ventanas están ocupadas y dónde va la cabeza (unos 760 px por segundo, una vuelta cada
  pocos segundos), unas 30 veces por segundo, y pide un volcado.

Probado en QEMU (Partituras tocando: el destello da la vuelta a la ventana y desaparece al parar sin dejar rastro).

No hace falta nada más que compilar: `make`.
