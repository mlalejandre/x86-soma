# Parche 876 — Los marcos de la reserva alta, a cero antes de dárselos al proceso

<!-- SOMA_876_MARCO_LIMPIO -->

Las regiones bajo demanda de los procesos grandes (el montón del navegador, la IA y la voz) toman sus marcos de la reserva alta:
la memoria por encima de 512 MiB, que el núcleo no ve por identidad. Para ponerlos a cero, `demand_map` primero los metía en las
tablas del proceso y después los borraba **a través de la dirección de usuario ya mapeada**. Con un solo hilo daba igual. Desde el
867 (hilos de cálculo con memoria nueva) y el 871 (núcleo propio), otro hilo del mismo proceso que tocara esa página en ese
instante veía lo que hubiera en el marco: datos de otro proceso que lo usó antes.

## El arreglo

- **Una página de raspado por proceso** (`USER_RASPA_VA`, la última página de la mitad de usuario): ahí se mapea el marco nuevo
  **solo para el supervisor**, se pone a cero, se quita, y solo entonces entra en su sitio (`marco_limpio`). CR3 ya es el del
  proceso en los tres sitios donde se sirven páginas (el fallo de su hilo principal, las llamadas al sistema y el tic), así que
  no hace falta tocar las tablas compartidas del núcleo. Tocarlas haría que los secundarios vaciaran la TLB entera en el siguiente
  trabajo (862). Los secundarios nunca tocan la página de raspado: tampoco hay que avisarles.
- **`vmm_as_map_nucleo`** (`vmm.c`): `vmm_as_map` pone siempre el bit de usuario en la hoja, y la página de raspado no debe ser
  del proceso. La primera versión de este parche la mapeaba con `vmm_as_map`: el proceso habría podido leerla y, con SMAP, el
  núcleo no podía escribirla. La prueba de la IA, con `-cpu max`, lo vio: pánico al borrar el primer marco. Con la CPU por
  defecto de QEMU, sin SMAP, no se notaba.
- **Ninguna región puede llegar a la página de raspado** (`usermode_exec_ex`, `usermode_exec_region`), y `usermode_lee_proc` (el
  núcleo leyendo memoria del proceso por direcciones que en parte da el propio proceso) tampoco la lee.

## Pruebas

- `tests/prueba_ia_329.py` (`-cpu max`, con SMAP; el montón de la IA en la reserva alta): 14 de 14.
- `tests/prueba_navegador_341.py` (120 fotos, con 4 GiB y con 512 MB), también con `-cpu max`, y `prueba_nucleo_propio_871.py`:
  bien.
- `make test`, `make ci-nucleo` (`sbx test`) y `github_check.py`.
