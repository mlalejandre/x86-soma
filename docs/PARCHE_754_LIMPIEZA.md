# Parche 754: fuera dos archivos sueltos que ya no se usan

Marcador: `SOMA_754_LIMPIEZA`.

En la raíz del repositorio quedaban dos archivos de sesiones antiguas que nada usa:

| Archivo | Qué era | Por qué sobra |
| --- | --- | --- |
| `prompt.txt` | El mensaje con el que se empezaban las conversaciones con Claude en la época del parche 304 | Pedía parches en Python (`parche_NNN.py --comprobar/--revertir`), un flujo que ya no se usa. Lo sustituye `docs/EMPEZAR_SESION.md` (753) |
| `lcm-20261209-646-prueba.lcm` (4,5 MB) | Un modelo de prueba del LCM del 09/12/2026, del parche 646 | Ninguna prueba, herramienta ni documento lo usa. El LCM de verdad se genera con `tools/lcm_ordenes` |

Comprobado que nada los nombra: código, pruebas, `Makefile`, herramientas y documentos.

Siguen en el historial de git, por si alguna vez hicieran falta:

    git show 0cd8d4c:prompt.txt
