# Parche 936: la cache de las pruebas no sirve ejecutables vacíos (SOMA_936_CACHE_ATOMICA)

De «acelerar las comprobaciones» (y que no fallen sin motivo). En la batería del 935, `make test-rapido` dio cuatro fallos de vídeo
(`test_vplay_252`, `test_video_simd_863`, `test_video_hilos_864`, `test_vp9_simd_866`) con «Exec format error»: el ejecutable
`build/tests/vplay252/vplay_host` medía 0 bytes. Repetidas solas fallaban igual, y seguían fallando después de borrarlo.

## Qué pasaba

Las cuatro pruebas hacen el mismo ejecutable en la misma ruta y `test-rapido` las corre en paralelo. `tools/cc_cache.py` (374)
compilaba directamente en esa ruta y luego la copiaba a su cache. Con dos a la vez, una copiaba el archivo que la otra acababa de
vaciar al empezar a enlazar: la cache se quedaba con un ejecutable **vacío** y lo servía desde entonces en cada ejecución (mientras
no cambiaran las fuentes), aunque se borrara el de `build/tests`.

## El arreglo

- Se compila a una salida propia (`<salida>.cc.<pid>`) y se pone en su sitio con `os.replace`, de una vez: otra prueba que lea la
  ruta ve el ejecutable de antes o el nuevo, nunca uno a medias. Si la compilación falla o sale vacía, la salida propia se borra.
- Una salida vacía no se guarda en la cache, y una entrada vacía (como las que ya hubiera) no se sirve: se compila otra vez y la
  entrada queda bien.

## Prueba

`tests/test_cc_atomica_936.py` (en `make test`, 12 comprobaciones), en un directorio de usar y tirar: compila y funciona, se guarda
entero, una entrada vacía de la cache no se sirve (se recompila y se arregla), seis compilaciones a la vez de la misma salida dejan
un ejecutable entero y nuevo sin temporales sueltos ni entradas vacías, y un error de compilación se sigue viendo sin dejar nada.
Con el `cc_cache.py` de antes fallan 4.
