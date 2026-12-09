# Parche 662 — `? <orden>`: qué haría, sin hacerlo

<!-- SOMA_662_EXPLICA -->

Antes de ejecutar algo que no se tiene claro, basta con ponerle `?` delante (o «explica», «qué hace»):

```
? comprimir notas.zip clase -n 9
explica rm -f acta.txt
qué hace extraer fotos.rar Viaje -s
```

SOMA lo explica en lenguaje llano con la documentación real de la orden: qué hace cada parte, y **si borra, mueve o sobrescribe
algo lo dice lo primero** (y si se puede deshacer). Si la orden está mal escrita, propone la correcta. No ejecuta nada: la orden
queda atenuada en la línea y Tab la escribe para lanzarla. Sin modelo, enseña la descripción y el uso de la orden.

`? <pregunta>` sigue siendo la ayuda del 648 («? cómo comprimo una carpeta»): solo cambia cuando lo primero es una orden con
argumentos. `explica_orden` (`ayuda.c`); la frase «explica ...», en `term_pregunta_ayuda` (`gui_ventanas.c`).
