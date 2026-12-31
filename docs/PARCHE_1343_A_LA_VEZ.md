# Parche 1343: recoger la memoria de JavaScript sin parar la página

<!-- SOMA_1343_A_LA_VEZ -->

Va encima del 1342. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Paso 4 de la línea de trabajo: ninguna pausa de más de un cuadro (16 ms) por recoger memoria.

Hasta ahora, para saber qué memoria de JavaScript ya no se usa, el navegador paraba la página, recorría todo lo que sí se usa y luego la soltaba. En una web pesada, hasta una décima de segundo cada vez.

## Cómo va ahora

1. Se apuntan las variables y pilas de la página y se llama a dos ayudantes, en otros núcleos. **La página sigue.**
2. Los ayudantes recorren la memoria mientras la página la cambia.
3. Entre tarea y tarea se mira qué páginas de memoria se han escrito mientras tanto y se repasan solo esas. Si aún queda mucho, otra ronda; como mucho seis.
4. Lo que sobra se suelta poco a poco, dos milisegundos por tarea.

**Quién dice qué se ha escrito: el procesador.** Al escribir en una página de memoria marca un bit en su entrada de la tabla de páginas. El núcleo lee esos bits y los borra (`vmm_as_sucias`), y el navegador los pide con `SYS_WEB_POST`. Así no hay que añadir una comprobación en cada escritura de JavaScript, que es lo que hacen otros motores y lo que lo haría más lento. El proceso solo puede preguntar por su propio montón.

Se recoge todo de una vez, como antes, si no hay un núcleo libre, si hay menos de 16 MB vivos, si queda poca memoria o si otro marco de la página ya está en ello.

## Medido

98 webs grabadas, cuatro segundos cada una, una sola vez, en el banco:

| | Antes | Ahora |
|---|---|---|
| Peor pausa | 101 ms | 29 ms |
| Pausas de 16 ms o más | 146 | 13 |
| Webs con alguna | 57 | 7 |
| Tiempo parado, en total | 5,8 s | 3,0 s |
| Procesador, en total | 142 s | 149 s |

| Web | Peor pausa antes | Ahora |
|---|---|---|
| fifa.com | 101 ms | 13 ms |
| bancosantander.es | 77 ms | 26 ms |
| soundcloud.com | 72 ms | 14 ms |
| elcorteingles.es | 65 ms | 13 ms |
| vimeo.com | 63 ms | 11 ms |

El procesador sube un 5 %: es trabajo de los ayudantes y, en el banco, lo que cuesta que Linux avise de las escrituras. Falta medirlo en un equipo de verdad.

En SOMA, en QEMU sin aceleración, con una página de 150.000 objetos que no para: la peor pausa baja de 452 a 86 ms, y el total de 6,5 s a 1,1 s. En un equipo de verdad todo va mucho más rápido.

## Dos fallos encontrados al hacerlo

- Cada marco de una página tiene su propio montón, y todos comparten las mismas páginas de memoria. Si dos recogían a la vez, uno se llevaba los avisos del otro, y se habrían soltado cosas en uso. Ahora solo recoge así uno cada vez.
- La lista de lo que hay por mirar tenía un tope, y al llenarse alargaba la última ronda. Ahora crece.

## Pruebas

- **Un comprobador**: tras cada recogida se vuelve a mirar todo con la página parada, y se cuenta lo que falte. 360 páginas (todas las del repositorio y las 98 webs), 2.450 recogidas: no falta nada. Quitando el repaso a propósito, la prueba lo nota.
- El mismo comprobador en SOMA de verdad: `tests/prueba_recogida_1343.py prueba`, en QEMU con cuatro núcleos; 73 recogidas, no falta nada.
- `tests/web/1343/vivo.html` mueve objetos de cajones viejos a otros sin parar, que es lo que perdería un recogedor que no se enterase.
- `tests/test_vmm.c`: los bits de las páginas escritas, con tablas a medias y rangos que no valen.
- ASan en las páginas de esta prueba y en dos tandas de uso al azar sobre 118 webs: sin errores.

`navegador fluidez` dice ahora también cuántas recogidas se han hecho sin parar la página.

## Límites

- Quedan pausas de 20 a 29 ms en siete webs. Son montones de menos de 16 MB, que se recogen de una vez, o la última ronda cuando la página escribe mucho.
- Con un solo núcleo, todo sigue como antes.

## Archivos protegidos

`src/arch/x86_64/web_r3.c` y `src/core/web_r3_abi.h` (la pregunta nueva de `SYS_WEB_POST`), `src/user/websvc.c` (quien la hace) y `src/apps/web_page.c` (una frase del informe). El autor dio permiso el 30 de diciembre de 2026.
