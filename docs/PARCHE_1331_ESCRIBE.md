# Parche 1331: document.write escribe donde está el script

<!-- SOMA_1331_ESCRIBE -->

Va encima del 1330. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Qué pasaba

SOMA lee la página entera antes de ejecutar sus scripts, y lo que uno escribía con `document.write` iba a parar al final. Los anuncios, contadores y piezas antiguas salían debajo del pie, y una etiqueta abierta por un script y cerrada por otro no encerraba nada.

## Qué hace ahora

Lo escrito queda justo detrás del script, como en Chrome:

- Cuando un script escribe, se aparta lo que el analizador aún no habría leído, se sigue leyendo desde ahí con lo escrito y, al acabar el script, lo apartado vuelve detrás. Si lo escrito deja abierto un `<div>`, lo que sigue queda dentro.
- Se puede escribir a trozos: `"<b cla"` y luego `"ss=k>x</b>"`.
- Un script en línea escrito corre en el acto. Uno con dirección, en su turno; lo que se escribió detrás de él espera a que acabe, y si no llega a correr (un 404) se sigue igual.
- Desde la cabecera: un `<style>` se queda en ella; un `<div>` va al cuerpo.
- `document.writeln` pone el salto de línea, y los dos aceptan varios argumentos.

Solo cambia en las páginas que lo usan. En las demás no se aparta nada.

## Lo que no se ha hecho: un analizador que se pare en cada script

El punto 5 del guion pedía eso, y antes se ha medido. En 10 de 16 webs grabadas hay scripts que ven elementos que en Chrome aún no estarían, pero en ninguna se ha visto que falle nada por ello. Pararse de verdad retrasaría lo primero que se ve: hoy SOMA pinta la página entera antes de ejecutar los scripts. Se ha hecho la parte que descolocaba, y lo otro se deja hasta que aparezca una web que lo necesite.

## Límites

- Una etiqueta que empieza en lo escrito y acaba en la página (`document.write('<b')` y detrás ` title=t>`).
- Una negrita escrita y sin cerrar: vale hasta el final de su párrafo, no en los siguientes.
- Escribir cuando la página ya ha cargado añade al final; Chrome la vaciaría.

## Pruebas

`tests/web/1331`: 29 casos iguales que en Chrome, también con ASan (limpio). Las webs grabadas se ven igual, salvo las dos que cambian solas de una vez a otra. En el T480s no se ha probado.

## Archivos protegidos

`src/apps/web_page.c` (avisar de que el script ha acabado). El autor dio permiso el 30 de diciembre de 2026.
