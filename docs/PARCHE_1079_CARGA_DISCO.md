# SOMA_1079_CARGA_DISCO: el escritorio ya no arranca con el disco a medio leer

En el T480s SOMA abrió la bienvenida con la configuración intacta en el pendrive. El informe de arranque muestra
«[PRIMEROS PASOS] abierto» antes que «211 archivos cargados»: el disco se estaba leyendo todavía.

El pendrive queda registrado como disco antes de que acabe la etapa del disco (quedan por montar sus unidades). Si en ese hueco
otro hilo usaba un archivo (`sysmon` escribe uno cada 2 s), la carga corría en ese hilo sin cerrojo. El resto del arranque la daba
por hecha: leía un sistema de archivos a medias y podía crear archivos en ranuras que aún no se habían leído, encima de los que
había. SOMA_888 solo cubría el caso anterior, el de «todavía no hay disco».

## Cambios

- `src/fs/fs.c`: carga un solo hilo, con el cerrojo del VFS tomado hasta el final; `vfs_init` de los demás espera a que acabe.
- `vfs_disco_listo` espera también a una carga a medias antes de decidir si hay que recargar.
- `vfs_create` inicia el VFS antes de tomar el cerrojo, para que no puedan quedarse esperándose dos hilos.

El fallo no depende del Observatorio: el parche se puede aplicar también sin él.

## Lo que no hace

No repara lo que arranques anteriores hayan podido escribir mal. Conviene sacar una copia con `tools/datos.py` antes de arrancar.

## Pruebas

`test_fs disco-medio`: dos hilos de verdad, uno carga el disco y se detiene a medias mientras el otro pide archivos. Sin el
arreglo la lectura devuelve «no existe»; con él, espera y devuelve el contenido.
