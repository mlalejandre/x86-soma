# Parche 1341: una caída al leer una página que todavía se está bajando

<!-- SOMA_1341_AMEDIAS -->

Va encima del 1340. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Lo ha encontrado el uso al azar bajo ASan (paso 1 de la línea de trabajo, semilla 52): al recargar una página, a veces, el motor **leía memoria que ya no era suya**. En SOMA eso puede ser una pestaña que se cae, o las letras y direcciones de una página cambiadas por basura.

## Qué pasaba

Desde el parche 1030 una página se va leyendo mientras llega, para pedir cuanto antes sus hojas y scripts. Para leerla hay que descomprimirla, y descomprimir cede el turno de vez en cuando para que avancen las demás descargas.

Con HTTP/2, todas las descargas de un mismo servidor van por **una sola conexión**, y la que lee reparte lo que llega entre todas. Así que, mientras se descomprimía la página, otra descarga podía traer más trozos de esa misma página. Al crecer, el trozo de memoria se mudaba a otro sitio, y la descompresión seguía leyendo del viejo.

Hacían falta a la vez un servidor con HTTP/2, otra descarga en marcha por la misma conexión (al recargar es lo normal) y una página que llegara en varios trozos.

## Qué cambia

Lo que se lee a medias es una **copia**. Cuesta poco: la página se mira cada vez que hay el doble que la vez anterior.

Se ha revisado el otro sitio parecido, los `fetch` que se entregan según llegan: ahí los datos ya se apartaban antes de usarlos.

## Pruebas

- `tests/fuzz_h2_1000.c`, que ya simulaba un servidor HTTP/2: ahora, mientras se mira una página a medias, otra lectura de la misma conexión trae más. Con el código de antes falla siempre; con el nuevo pasa.
- La semilla 52, tres veces: limpia. Con el código de antes falló las dos veces que se pasó igual.
- Doce semillas más de uso al azar bajo ASan sobre 118 webs, 200 pasos cada una, cuatro de ellas con solo 600 MB: sin errores.
- `tests/prueba_desgaste_1333.py` admite otra lista de webs (`SOMA_WEBS=archivo`). El navegador de verdad en QEMU, 40 pasos con las webs nuevas: 0 caídas, 0 atascos, y la página de control más lenta en contestar, 4 s.

## Archivos protegidos

`src/apps/web_net.c` (copiar lo que se mira a medias). El autor dio permiso el 30 de diciembre de 2026.
