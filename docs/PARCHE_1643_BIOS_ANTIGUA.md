# Parche 1643: el pendrive arranca también sin UEFI

<!-- SOMA_1643_BIOS_ANTIGUA -->

Va encima del 1642. El pendrive de SOMA solo arrancaba en equipos con UEFI. Ahora el mismo pendrive arranca también en los que tienen BIOS antigua.

## Con UEFI no cambia nada

- El `BOOTX64.EFI` se hace con la misma orden de antes y no se vuelve a tocar.
- La tabla de particiones, la firma del disco, los archivos de la partición SOMA y las otras tres particiones quedan igual. Lo comprueba `tests/test_bios_1643.py`, octeto a octeto.
- Lo nuevo va donde la UEFI no mira:
  - los 440 primeros octetos del sector 0, que estaban a cero;
  - el hueco de 1 MiB de antes de la primera partición, que estaba vacío;
  - una carpeta `/boot` en la partición SOMA (51 MB de los 1024), con el mismo núcleo y el mismo menú.

**Un caso a vigilar:** hay equipos con UEFI que tienen activado el modo «Legacy» y además lo prefieren («Legacy First»). Esos verán ahora un arranque BIOS que antes no existía y pueden elegirlo. SOMA arranca igual, pero sin la vuelta automática a la versión anterior. En el T480s se mira en `F1` > *Startup* > *UEFI/Legacy Boot*: con *UEFI Only* o *UEFI First* todo sigue como hasta ahora.

`python3 construyeimagen.py --grabar --sin-bios` deja el pendrive solo con UEFI, como antes.

## Qué equipos

- El procesador tiene que ser de 64 bits.
- **Para guardar archivos hace falta USB 3.0 (xHCI).** SOMA no tiene controlador para el USB 2.0 de los equipos más viejos: en ellos llega al escritorio, pero todo se pierde al apagar, y un teclado USB puede no responder. Los de portátil (PS/2) sí.
- Está probado en QEMU. En equipos antiguos de verdad, no.
- Con BIOS no funcionan la vuelta a la versión anterior ni el paso automático al modo diagnóstico. Las dos entradas del menú para diagnosticar y arrancar a prueba de fallos sí están (tecla `m`).

## Para el autor

- `make t480s-usb` deja lo nuevo en `build/usb/BIOS`. Necesita GRUB para `i386-pc`, que el contenedor de Docker ya lleva (`grub-pc-bin`). Si falta, avisa y el pendrive sale solo con UEFI.
- Lo coloca `tools/soma_disco.py` (`lee_bios` y `pon_bios`), en Python puro. Comprueba que los dos arranques llevan el mismo SOMA.
- Al actualizar un pendrive que ya tenías se añade solo. DATOS, MODELOS y USUARIO no se tocan.
- La imagen comprimida crece 0,1 MB.

## Pruebas

- `tests/test_bios_1643.py`: lo que se añade, lo que no cambia, actualizar con y sin ello, y un disco GPT, que no se toca.
- `tests/prueba_bios_1643.py`, en QEMU: la misma imagen en un PC con BIOS, en uno con UEFI y en otro con BIOS más antiguo. En los tres llega al escritorio, guarda en USUARIO y escribe el informe.
