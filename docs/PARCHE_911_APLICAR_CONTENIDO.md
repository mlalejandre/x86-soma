# Parche 911 — aplicarparches.py decide por el contenido

<!-- SOMA_911_APLICAR_CONTENIDO -->

Primero de la lista de mejoras de diciembre (lo más barato y con más beneficio).

## El fallo

`aplicarparches.py` daba un parche por aplicado si su **número** ya salía en el asunto de algún commit (`SOMA_896: ...`), y
además **borraba** el `.patch`. Cuando se entregó una corrección del 896 con el mismo número, se saltó sin aplicar, se borró, y la
CI de GitHub falló sin que se viera por qué.

## Lo que hace ahora

Para cada `.patch` de la carpeta, en este orden:

1. **Registro** (mismos bytes que uno ya tratado, en `.git/soma_parches_aplicados.txt`): se salta, como antes.
2. **Incluido en un acumulado** de la misma carpeta: se salta, como antes.
3. **Número ya en el historial**:
   - un acumulado (`690_750`): basta con los números, como antes (un diff de muchos commits no se puede comparar con uno);
   - un parche suelto: se compara su **contenido** con el de los commits de ese número con `git patch-id --stable` (no cambia
     con el asunto, el autor, la fecha ni los números de línea). Si es el mismo, se salta («mismo contenido»). Si no, lo dice
     claro — **«MISMO NÚMERO (896) QUE UN COMMIT TUYO, PERO CONTENIDO DISTINTO»** — y sigue para aplicarlo.
4. **El cambio ya está en el código** (`git apply --check -R`): se salta.
5. Se aplica como un commit (`git am --3way`). Si no entra, todo queda como estaba y el `.patch` se queda en la carpeta, como antes.

**Nada se borra:** cada `.patch` tratado (aplicado o saltado) se mueve a `.git/soma_parches/` (fuera de la carpeta, para no
tratarlo otra vez; no entra en los commits). Si ya hay uno con ese nombre y otro contenido, se guarda como `nombre.2.patch`.

## Pruebas

- `tests/test_aplicar_911.py` (en `make test`, repositorios de prueba en /tmp): el 896 entra y su `.patch` se guarda; el mismo
  parche con otro asunto y otro nombre se reconoce por su contenido; la corrección con el mismo número se avisa y **se aplica**;
  una corrección que no entra se queda en la carpeta sin tocar nada; dos con el mismo nombre se guardan los dos; el acumulado
  690-750 se sigue reconociendo.
- `tests/test_publicar_751.py` sigue pasando sin cambios.
