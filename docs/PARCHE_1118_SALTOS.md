# SOMA_1118_SALTOS - adelantar y retrasar los videos de las webs, al momento

El autor: «hay que incrementar la agilidad en los videos como YouTube a la hora de adelantar o retrasar el momento de reproduccion».

## Que pasaba

- **A veces el salto no acababa nunca.** Tras saltar, el flujo que recibe el reproductor empieza donde se pide (el segundo 20, por ejemplo). Al abrirlo buscaba las dos pistas «hasta el segundo 2»: leia un solo
  bloque, el de la otra pista no aparecia, y esperaba para siempre con la imagen congelada (desde el 1032).
- **Cada salto era un reproductor nuevo**: parar el de antes, descomprimir y lanzar otro proceso, repartir su memoria y abrir los decodificadores. Lo mismo al cambiar de calidad.
- Entre lo que pide la pagina y lo que hace el reproductor pasaban hasta 40 ms, y otros 40 hasta mandarle los primeros datos.
- Se decodificaban todos los fotogramas desde la clave de antes hasta el punto pedido, aunque no se vieran.

## Que cambia

- El principio del flujo se lee desde donde empiece.
- **El mismo proceso sigue de un salto al siguiente** (`vps_flujo`, orden `VP_CMD_FLUJO`): suelta lo que tuviera, el nucleo le cambia la fuente y sigue. Si el video es el mismo, tambien el decodificador. La
  ultima imagen se queda a la vista hasta que sale la primera nueva. Arrastrando, los saltos intermedios se abandonan a medias y solo se hace el ultimo.
- La ventana mira lo que pide la pagina cada 8 ms mientras carga y cada 15 mientras suena.
- Camino del punto pedido, los fotogramas H.264 de los que ninguno depende no se decodifican. Tambien en el editor de video.
- **Archivos grandes por `fetch`**: hasta 96 MB (eran 24), sin cortarlos mientras lleguen datos, y un `ArrayBuffer` hasta 256 MB si la memoria del script da (eran 16). Una pagina que bajaba un video de 30 MB fallaba.

## Medido (QEMU, 4 nucleos emulados)

| Video | Solo con el cuelgue arreglado | Con todo |
|---|---|---|
| 640x360, claves cada 5 s | 650 a 755 ms | 110 a 240 ms |
| 1920x1080, claves cada 5 s | sin medir | 290 a 570 ms |

En el equipo los tiempos son otros (no emula), y si lo que se pide no esta descargado cuenta ademas la red.

## Pruebas

- `tests/test_vplay_252.py`, guion `flujos`: el reproductor de verdad con cambios de flujo en marcha, uno que empieza en el segundo 20, tres seguidos y uno sin sonido.
- `tests/prueba_saltos_1118.py`, en QEMU: seis saltos, arrastrar, en pausa y cambiar de `<video>`; compara la imagen con la del segundo pedido.

## Lo que no hace

Con VP9 y H.265 se siguen decodificando todos los fotogramas hasta el punto pedido. Un archivo suelto (MP4 sin MediaSource) y la aplicacion YouTube abren otra conexion en cada salto lejano, como antes.
YouTube de verdad no se ha probado aqui: hay que verlo en el equipo.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_page.c`, `src/arch/x86_64/web_r3.c`, `src/core/web_r3_abi.h`, `src/user/websvc.c`. <!-- SOMA_1130 -->
