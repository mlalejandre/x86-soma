# Parche 854 — Exportar e importar la Juegoteca

Marcador: `SOMA_854_JUEGOTECA_EXPORTA`.

## Qué hace

La página «Tu colección» (botón «Colección» de la Juegoteca) tiene una sección nueva, **Exportar e importar**. Ahí se elige
qué va dentro del archivo:

| Opción | Dentro del .zip | Por defecto |
|---|---|---|
| Datos escritos | `coleccion.txt` (favoritos, nota, estado, tiempo jugado, última partida, tus notas) y `descripciones.txt` (las descripciones y sinopsis que escribiste) | sí |
| ROM disponibles | `roms.txt`: la lista de tus ROM (consola, juego, tamaño y dónde estaban), sin los archivos | no |
| Formatos físicos | `fisico.txt`: lo que tienes en cartucho, CD o caja, con la fecha y el precio de compra | no |
| Carátulas | `caratulas/<consola>/<imagen>`: las de los juegos de tu colección | no |
| Archivos de ROM | `roms/<consola>/<rom>`: las ROM mismas | no |

Siempre va `juegoteca.txt` (`SOMA-JUEGOTECA-EXPORTA 1`, lo que contiene y cuántos de cada cosa). Se puede exportar a Mi unidad
o a un pendrive con exFAT. El archivo se llama `Juegoteca.zip` (`Juegoteca (2).zip` si ya hay uno). Las ROM y carátulas no se
copian antes a ninguna parte: el Compresor las lee de donde están (`arc_crea_con`, nuevo, pone a cada archivo el nombre de
dentro que se le dice).

**Importar** lista los `Juegoteca*.zip` de la raíz de Mi unidad y de los pendrives («Volver a mirar» tras enchufar uno). Se
junta con lo que tienes, sin borrar nada:

- favorito si lo es en alguna de las dos; la nota y el estado que llegan (si los trae); los minutos y la última partida, los
  mayores; las notas, las tuyas y debajo las que llegan (si no estaban ya: importar dos veces no las repite);
- las descripciones que no tengas (las tuyas mandan);
- lo físico (lo que llega sin fecha o sin precio no borra los tuyos);
- las ROM van a tu carpeta de ROM (`/usuario/roms/<consola>/` si la de ROM es de solo lectura para el Compresor) y entran en la
  Juegoteca; las que ya tienes con el mismo nombre y tamaño no se copian;
- las carátulas, a `<carpeta de ROM>/caratulas/<consola>/`;
- de `roms.txt`, las ROM que estén en este equipo en la misma ruta entran en la lista.

Comprimir y descomprimir va en un hilo (barra de progreso y «Cancelar»); preparar la lista y juntar los datos, en la ventana.

## Órdenes

    megadrive juegoteca exporta [datos] [lista] [fisico] [caratulas] [roms] [todo] [en <carpeta>]
    megadrive juegoteca importa <archivo.zip>

Sin opciones, `exporta` lleva solo los datos escritos a `/usuario`.

## Archivos

- `src/apps/md_exporta.inc` (nuevo): todo lo anterior.
- `src/apps/arc.c`, `arc.h`: `arc_crea_con` (con el nombre de dentro de cada archivo).
- `src/apps/juegoteca.c`, `.h`: `jt_col_mezcla`; `jt_fis_lee` ya no pisa la fecha ni el precio con «sin dato».
- `src/apps/md_desc.inc`: `desc_pon_g` (sin escribir el archivo en cada una).
- `src/apps/md_juegoteca.inc`, `md_app.c`: la sección, las acciones `A_EX_*` (en el hueco 3210–3241 de `A_COL_*`) y las órdenes.

## Pruebas

- `tests/test_exporta_854.c` (en `make test`): cómo se juntan la colección y lo físico.
- `tests/test_mdapp_372.c`: exportar todo y solo los datos (con un compresor de mentira), la sección de la página, importar en
  un equipo vacío, juntar, importar dos veces, un .zip que no es una Juegoteca y las órdenes.
- `tests/prueba_juegoteca_854.py` (QEMU, a mano): con un ZIP de verdad en Mi unidad y en un pendrive exFAT.
