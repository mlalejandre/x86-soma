# Parche 494 · La Wikipedia copiada al pendrive ya se encuentra

Petición del propietario: «he descargado la Wikipedia en formato .zim en otro ordenador, la he metido en la carpeta Wikipedia del
pendrive de SOMA y no la detecta».

## Por qué no la veía

1. **Las ZIM recientes no se abrían.** Las que hace Kiwix desde 2024 (libzim 9, formato ZIM 6.3) ya no traen en la cabecera la
   lista de artículos ordenada por título (`titlePtrPos = 0xFFFF…`): esa lista va dentro del propio archivo, en la entrada
   `X/listing/titleOrdered/v0` (o `v1`), comprimida. SOMA la exigía en la cabecera y daba el archivo por no válido, **sin decir
   nada**. Comprobado con una ZIM hecha con libzim 9 (`tests/data/wiki_zim63_494.zim`): antes, «formato no válido»; ahora se abre.
2. **Los «._» de macOS.** Al copiar a un disco exFAT desde un Mac, macOS deja junto al `.zim` un `._wikipedia_…zim` de 4 KB. SOMA
   elegía la ZIM por las últimas letras del nombre y, si ese salía antes, intentaba abrir el de 4 KB.
3. **Solo se miraba un sitio** (`/usuario/Wikipedia`) y, si no había nada, la aplicación no decía dónde había buscado.

## Qué cambia

- **ZIM 6.3**: si la cabecera no trae la lista por título, SOMA la lee de `X/listing/titleOrdered/v0` o `v1` (descomprimida en el
  servicio aislado, como el resto) y la comprueba (cada índice dentro del archivo). La búsqueda por título funciona igual.
- **Dónde busca**: la carpeta `Wikipedia` y la raíz de USUARIO y de MODELOS, y las de los pendrives y discos USB enchufados.
- **Qué vale**: `.zim` (sin importar mayúsculas) de 16 KiB o más, sin los nombres que empiezan por punto. También las **ZIM partidas**
  de Kiwix para FAT32 (`.zimaa`, `.zimab`…): se leen como un solo archivo.
- **Cuál abre**: la de fecha más nueva en el nombre (`AAAA-MM`) y, a igual fecha, la más grande; si una no se abre, prueba la siguiente.
- **Dice qué pasa**: en la Biblioteca de la Wikipedia (y en `wiki estado`), en rojo: «Hay X.zim pero no se puede abrir: no es un
  archivo ZIM o está incompleto (¿se copió entero?)» o «No encuentro ningún .zim (lo busco en …)».

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_wiki_494.c`: qué archivos valen (los `._`, diminutos, partes), la fecha del nombre, el orden, los nombres de las partes y una ZIM 6.3 real (se abre, carga la lista de `X/listing/titleOrdered`, encuentra «lince» y la portada, rechaza una lista que no cuadra): 15 comprobaciones | PASS |
| `tests/test_wiki_438.c` (sin cambios: las ZIM de antes siguen igual) | PASS |
| QEMU, pendrive con `USUARIO/Wikipedia/._wikipedia_es_prueba_mini_2025-11.zim` (4 KB, como macOS) y el `.zim` 6.3 de verdad: `wiki estado` y la aplicación la abren (portada) y «lince» abre el artículo | PASS |
| QEMU, la misma ZIM partida en `MODELOS/…2025-12.zimaa` y `.zimab`: la abre | PASS |
| QEMU, un `.zim` roto en MODELOS: «Hay wikipedia_rota_2025-10.zim pero no se puede abrir…» | PASS |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); anfitrión: 121 pruebas bien, ninguna falla; x86_64 y AArch64 compilan sin avisos |

No se ha probado con la Wikipedia completa en español (100 GB): la ZIM de prueba es pequeña pero del mismo formato.

## Cómo se quita

`python3 parche_494_wiki_pendrive.py --revertir` y `make`.
