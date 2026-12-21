# Parche 941: reemplazar un archivo nunca pierde el original

<!-- SOMA_941_REEMPLAZO_SEGURO -->

Lo encontró otra revisión y se ha comprobado aquí. Al pegar o mover un archivo encima de otro con el mismo nombre y elegir
«Reemplazar», el motor de Archivos (`src/apps/fop.c`, 762) copiaba el nuevo a un temporal (`.~nombre.soma-tmp`), **borraba el
original** y después renombraba el temporal a su sitio. Había dos fallos:

- **Donde no se puede renombrar, el original se perdía siempre.** El adaptador de SOMA (`fop_soma.c`) no renombra en RamFS ni en
  los pendrives FAT (`o_mismo` devuelve 0). Allí el renombrado fallaba cada vez: el original ya estaba borrado, el nuevo se quedaba
  con el nombre del temporal y la operación salía como fallida. En exFAT y BIGFS pasaba solo si fallaba el último paso.
- **Un temporal que ya existiera se borraba sin mirar** de quién era: podía ser de la persona o de una vez anterior que se cortó.

## Qué cambia

- **Los nombres aparte nunca pisan nada.** `nombre_aparte` busca uno libre: `.~nombre.soma-tmp`, `.~nombre.2.soma-tmp`… y lo
  mismo con `.soma-viejo`.
- **Donde se puede renombrar** (exFAT, BIGFS, mover dentro del mismo volumen), el orden es: el nuevo entero en el temporal, el viejo
  se aparta con un renombrado, el nuevo se pone en su sitio y solo entonces se borra el viejo. Si falla un paso, el viejo vuelve a
  su nombre y el temporal se borra. Si ni eso se puede, el error dice dónde quedó el original.
- **Donde no se puede renombrar** (RamFS, FAT), se hace antes una copia del original aparte y el nuevo se escribe encima. Si la
  escritura falla o se cancela, el original vuelve desde la copia; si todo va bien, la copia se borra. Si no hay sitio ni para la
  copia, no se toca nada y se dice. Hace falta espacio para una copia más del archivo durante la operación (RamFS guarda archivos
  pequeños; en un pendrive casi lleno, «Reemplazar» un archivo grande puede negarse cuando antes lo borraba).

## Pruebas

`tests/test_fop_762.c` tiene 12 comprobaciones nuevas (sección 17). Su sistema de archivos de prueba ya no renombra fuera de
`/a` y `/b`, igual que RamFS. Cada caso hace que falle algo a propósito:

- reemplazar donde no se renombra;
- no se puede escribir el destino ni devolverlo;
- falla a mitad del nuevo;
- cancelar a mitad;
- no hay sitio para la copia del original;
- falla el renombrado final;
- no se puede apartar el viejo;
- temporales ajenos que ya estaban, en los dos tipos de volumen;
- mover encima con el último paso fallando.

Con el `fop.c` de antes fallan 8 de esos casos (la pérdida del original en RamFS entre ellos); con el nuevo pasan todas
(75 comprobaciones). `test_fop_soma_762` (sobre exFAT de verdad) sigue en 31 de 31.
