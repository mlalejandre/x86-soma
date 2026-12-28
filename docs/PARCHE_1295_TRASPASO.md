# Parche 1295: todo preparado para seguir en otra conversación

<!-- SOMA_1295_TRASPASO -->

Va encima del 1294. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hay

- [`SOMA_PC_SIGUE.md`](SOMA_PC_SIGUE.md): en qué punto están SOMA PC y SOMA MAC, qué ha visto funcionar el autor y qué no ha confirmado nadie, qué sigue, la clase de fallo que más ha costado y cómo se busca uno en su equipo. Trae la línea que hay
  que pegar en la conversación nueva.
- `CLAUDE.md` y `SOMA_PC.md` llevan ahí, y ya no dicen que se va por el parche 1221.
- `tools/lab_pc.c` y `tools/lab_pc.sh`: el laboratorio con el que se han buscado los fallos, que hasta ahora se perdía con cada conversación. Mueve el motor de SOMA PC fuera de SOMA con un guion.
- `tools/entrega.py`: dar de alta un parche, cerrarlo, comprobarlo entero y sacarlo.

No cambia nada de SOMA.

## Pruebas

El laboratorio se ha compilado y ha arrancado FreeDOS; `entrega.py` ha cerrado, comprobado y sacado este mismo parche.

## Archivos protegidos

No toca ninguno.
