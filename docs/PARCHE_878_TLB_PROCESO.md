# Parche 878 — Quitar páginas a un proceso con hilos en otros núcleos

<!-- SOMA_878_TLB_PROCESO -->

Hasta ahora, las tablas de páginas de un proceso solo crecían mientras sus hilos corrían en los núcleos secundarios (867). La TLB
no guarda las entradas ausentes, así que añadir páginas no necesitaba avisar a nadie. Pero **quitarlas** sí: `vmm_as_unmap`
borraba la entrada y el marco volvía al PMM, y el núcleo secundario que ejecutaba un hilo de ese proceso conservaba la traducción
vieja en su TLB. Los secundarios no tienen reloj, así que esa traducción podía durar indefinidamente. Ese hilo podía seguir leyendo
y escribiendo un marco que ya era de otro proceso o del núcleo.

Hoy solo `svc_trim` (los servicios aislados residentes, entre una petición y la siguiente) quita páginas, y esos servicios no
lanzan hilos. Este parche es la condición previa para darles hilos o núcleo propio.

## El arreglo

- **`smp_tlb_proceso(as)`** (`smp.c`): a cada secundario que ejecuta un hilo de ese espacio le manda un IPI (vector `0xF2`).
  El secundario recarga CR3 (las páginas de usuario no son globales) y contesta; el núcleo 0 espera las respuestas.
  - **Cuándo llama `vmm_as_unmap`:** después de borrar la entrada y antes de devolver el marco, y solo si hay hilos fuera.
  - **Sin hilos fuera** cuesta una lectura.
  - **Si un hilo termina** mientras tanto, no hace falta esperarlo: al terminar, el secundario carga el CR3 del núcleo, que ya
    vacía su TLB.
- **Con IF=0 el secundario solo espera en un sitio:** la espera de un fallo de página pedido al núcleo 0, que es justo quien
  manda el aviso. Ese bucle también atiende el vaciado pendiente. Sin esto, se habrían bloqueado el uno al otro.
- **`vmm_as_unmap` también hace `invlpg` en el núcleo 0** si el espacio es el cargado.
  - `vmm_as_unmap_nucleo` no avisa a los secundarios. Lo usa la página de raspado del 876, que solo toca el núcleo 0: avisar
    costaría un IPI por cada página servida.
- **Un hilo que no se detiene al morir el proceso** (`smp_user_kill_owner` ahora devuelve cuántos quedan): su memoria y sus
  tablas ya no vuelven al PMM. Antes se liberaban mientras ese hilo seguía corriendo con ellas en otro núcleo. Se pierden esas
  páginas, pero ningún otro proceso puede recibirlas.

## Prueba

`sbx test` (`sandbox_test.c`, op `SBX_EVIL_TLB_VIEJA` de `sbxevil.c`):

1. Un hilo de cálculo lee sin parar una página de su montón.
2. La prueba se la quita, como haría `svc_trim`, y escribe una marca en el marco viejo.
3. El hilo nunca debe ver la marca, y sí la página nueva, a cero, que le sirve el núcleo 0 en el siguiente fallo.

Resultados:

- **Sin el arreglo:** el hilo leyó el marco viejo 27 366 543 veces (FALLO).
- **Con el arreglo:** 0 veces, con la CPU por defecto y con `-cpu max`.

`prueba_nucleo_propio_871.py`, `make ci-nucleo`, `github_check.py` y `make test-rapido`.
