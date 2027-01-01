# Parche 1632: la caja negra

<!-- SOMA_1632_CAJA_NEGRA -->

Va encima del 1631.

## El problema

Si el arranque fallaba, su registro se perdía. Solo quedaba el nombre de la etapa, y ni eso antes de tener disco (la etapa 6), que es donde más falla un equipo ajeno: APIC y ACPI.

## Qué hace

El registro del núcleo (`dmesg`) ya no vive en el montón, sino en una zona fija de la RAM que SOMA no reparte ni borra. **Un reinicio en caliente conserva la RAM**, así que el arranque siguiente encuentra ahí el registro entero del anterior, hasta su última línea.

- `INFORME.TXT` lo incluye, en «Registro del arranque ANTERIOR», si aquel no se apagó como es debido.
- `dmesg anterior` lo enseña en la Terminal.
- Tras un pánico, en vez de quedarse parado para siempre, SOMA espera **una tecla para reiniciar**. Así no hay que apagar con el botón, que borraría la RAM. Solo con teclado PS/2, como el interno del T480s.

## Lo que no cubre

- Apagar con el botón: la RAM se borra.
- Un firmware que limpie la RAM al reiniciar. Entonces no hay registro y no se nota nada más.

## Coste

Son 256 KiB más que antes (dos ranuras en vez de un búfer) y nada apreciable de tiempo. Cada línea acabada se saca de la caché del procesador (`clflush`), porque al reiniciar se pierde lo que solo está en ella.

Hay dos ranuras y cada arranque usa la que no tiene el registro anterior, así que leerlo no exige copiar nada. Lo que hay en la RAM al encender puede ser cualquier cosa: solo vale una cabecera coherente y con su suma. `soma.caja=off` lo quita.

## Pruebas

- `tests/test_caja_1632.c`: 200.000 cabeceras de basura y ninguna se da por buena; cualquier bit cambiado la invalida; las ranuras se turnan.
- En QEMU, con pánico y reinicio de verdad: dentro de `tests/prueba_diag_1633.py`.
