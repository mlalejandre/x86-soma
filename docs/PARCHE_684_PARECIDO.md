# Parche 684 — «¿Querías decir…?» para las rutas mal escritas

<!-- SOMA_684_PARECIDO -->

Lo más frecuente en una terminal es escribir mal un nombre. Antes SOMA decía que no existía y ya; ahora propone la orden
corregida y **Intro la hace**:

```
soma ~> cd Documento
cd: no existe la carpeta "Documento" (mira las que hay con: ls)
  ¿Querías decir cd Documentos? (Intro lo hace)
soma ~/Documentos> cat acta_reunon.txt
cat: no encontrado '/usuario/Documentos/acta_reunon.txt'
  ¿Querías decir cat acta_reunion.txt? (Intro lo hace)
```

- `tc_ruta_parecida` (`terminal_core.c`): recorre cada ruta de la orden parte a parte desde la carpeta actual (o `/`, `~`, `..`);
  la parte que no existe se cambia por la más parecida de su carpeta (sin mayúsculas; 1, 2 o 3 letras de diferencia según lo
  larga que sea, o el principio de un nombre: «Descarga» → «Descargas»). Si hay dos igual de parecidas (tema1, tema2), no
  adivina.
- Solo en las órdenes que reciben rutas (cd, ls, cat, head, tail, cp, mv, rm, abrir, listar...); en grep, sed y awk el patrón
  no se toca; `mkdir` y `touch` no se corrigen (crean).
- Usa la sugerencia atenuada de siempre (648/655): Intro o Tab la escribe; escribir otra cosa la quita.
- De paso: `rm nada.txt` decía «No se pudo mover a la Papelera»; ahora «rm: no existe …». Y «No encuentro la carpeta…» (listar)
  se reconoce como error (en rojo, con `?`).

Pruebas: `tests/test_terminal_684.c`.
