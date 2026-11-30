# Parche 415 — El Minero (5): la ventana

La orden `minero` del 414 ya sabía explorar y copiar; ahora hay una aplicación para hacerlo con el ratón o con el teclado, y un
icono en el escritorio (un pico sobre un disco, en la columna de TRABAJO, abajo).

## Cómo se usa

1. A la izquierda, **DISCOS DEL EQUIPO**: cada volumen con su tipo (NTFS, ext4, FAT, exFAT, BitLocker…), etiqueta y tamaño. Un
   punto amarillo avisa de algo (Windows hibernado, ext4 que no se apagó bien) y uno rojo, de un disco cifrado.
2. Se abre un disco y se busca lo que hay que salvar. Se elige con clic, **Ctrl+clic** (varios), **Mayús+clic** (un tramo) o
   **Ctrl+A**, y se pulsa **Copiar** (Ctrl+C).
3. Debajo, **GUARDAR EN**: el pendrive de SOMA y los USB externos con exFAT. Se abre el que sea, se entra en una carpeta o se crea
   una (**Nueva carpeta**, Ctrl+N).
4. **Pegar aquí** (Ctrl+V). La copia va en segundo plano: abajo se ve el progreso (archivos, bytes, velocidad, lo que se está
   copiando) y se puede **Cancelar**. Al terminar dice si todo se comprobó bien, cuántos archivos dieron problemas y dónde está
   el informe (`INFORME_MINERO.txt`). **Ver el destino** abre la carpeta donde ha quedado.

Lo que no se puede hacer también se dice: un disco cifrado muestra por qué no se lee, y **Cortar** explica que los discos del
equipo no se tocan.

### Teclado

| Tecla | Qué hace |
|---|---|
| Tab | pasa de la columna de la izquierda a la lista (y al revés) |
| ↑ ↓, Inicio, Fin, RePág, AvPág | moverse (con Mayús, elegir un tramo) |
| Intro, → | abrir la carpeta (en la columna: abrir el disco o el destino) |
| Retroceso, ← | subir una carpeta |
| Espacio | elegir o quitar el elemento actual |
| una letra | saltar al siguiente que empieza por ella |
| Ctrl+A, Ctrl+C, Ctrl+V, Ctrl+N | elegir todo, copiar, pegar, carpeta nueva |
| Esc | quitar lo elegido; sin nada elegido, cerrar |

La orden `minero ventana` abre la ventana (y el escritorio, si no estaba).

## Por dentro

- `src/apps/minero_gui.c` / `minero_gui.h`. Las carpetas se leen en un hilo aparte (`minero_lee`): con un disco lento o una
  carpeta con miles de archivos la ventana no se para. Se ordenan carpetas primero y por nombre (hasta 50 000 por carpeta).
- La copia de varias cosas a la vez es una sola copia (`minero_copia_varias` del 414), con un solo informe.
- La integración en el escritorio solo añade líneas: `APP_MINERO`, `ICON_MINERO`, el icono vectorial, su sitio en la rejilla,
  el título, el tamaño al abrir (grande, como el navegador), Esc, portapapeles, ratón, teclado y redibujado.

## Pruebas

- `python3 tests/prueba_minero_415.py` (a mano, con QEMU y `make ARCH=x86_64`): los discos de la prueba del 414. SOMA abre la
  ventana y se maneja con el teclado desde el monitor de QEMU. Elige tres carpetas del NTFS con Mayús+flecha, crea `fotos` en
  el USB y las pega; luego copia un PDF de un exFAT a la raíz del USB. Desde el anfitrión comprueba que todo está y es igual
  (CRC-32), que solo está lo elegido, que los discos internos no han cambiado ni un byte y que el vigilante no ha saltado.
  Con `FOTOS=carpeta` guarda una captura de cada paso.

## Lo que falta

- Las fechas de los archivos copiados son las de la copia (exFAT de SOMA aún no deja poner la fecha al escribir).
- Imágenes de disco y clonado, recuperar borrados, y escribir con cuidado en NTFS y ext4.
