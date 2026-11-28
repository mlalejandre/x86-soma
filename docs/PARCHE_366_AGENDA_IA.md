# Parche 366: Contactos y Calendario en lenguaje natural con IA, y voces desde archivo

## Contactos: alta en lenguaje natural

En **Nuevo contacto** se escribe como se diría. Si hay un modelo configurado (Ajustes › Inteligencia artificial, cualquiera de los
proveedores, también el local), la frase va al modelo con `AIA_SYS_CONTACTO` y contesta con líneas `campo: valor`. SOMA las convierte
en la ficha (`aia_contacto`):

| Dice el modelo | Va a |
|---|---|
| `nombre`, `apellidos` (o el nombre completo en `nombre`) | nombre y apellidos |
| `calle` (vía y número), `ciudad`, `cp`, `provincia`, `pais` | dirección (también *dirección*, *localidad*, *pueblo*, *código postal*…) |
| `nacimiento` (AAAA-MM-DD o --MM-DD) | fecha de nacimiento (y el cumpleaños en el Calendario) |
| `movil`, `fijo`, `telefono`, `email` | teléfonos y correos (validados) |
| `relacion` (tía, primo, jefa…) | la nota («Tía») y, si es familia, el grupo Familia |
| `empresa`, `cargo`, `web`, `grupo`, `nota` | lo mismo |

Después, `aia_completa_contacto` añade los emails, teléfonos y fecha que hayan sacado las reglas de siempre y el modelo no. Si el
modelo no contesta (no hay ninguno, o tarda más de 40 s) o no da nada útil, se usan solo las reglas. Si la persona ya estaba (mismo
nombre completo o email), se completa su ficha.

## Calendario: citas en lenguaje natural

La línea de abajo del Calendario hace lo mismo con `AIA_SYS_CITA`, dándole al modelo la fecha y la hora de ahora: título, fecha,
hora (o todo el día), duración, lugar, aviso (minutos, horas o días), repetición (diaria, semanal, mensual, anual, laborables) y
categoría. Sin modelo, las reglas de siempre (`ag_parsea`).

En las dos ventanas la petición va en un hilo aparte: «Entendiendo la frase…» y, al acabar, el resultado (con «(entendido con IA)»
cuando fue el modelo). Si no se entiende, la frase vuelve a la línea para corregirla.

## Voz de un contacto desde un archivo

Pestaña **Voz** › **Importar un archivo de voz (.wav)**: sugiere los `.wav` de Audio, Descargas y Mi unidad (o se escribe la ruta, también
de un USB). Acepta WAV PCM de 16 bits, mono o estéreo y a cualquier frecuencia: se mezcla a mono, se pasa a 16 kHz (interpolación lineal)
y se queda con los primeros 30 s, igual que una grabada. Los MP3 se reconocen y se pide convertirlos a WAV.

## Pruebas

- `tests/test_agenda_ia_366.c` (25): la frase del ejemplo, viñetas y negritas, sinónimos, nombre completo en un campo, parentesco a nota
  y Familia, cumpleaños sin año, respuestas inútiles o con valores no válidos, completar con las reglas sin duplicar teléfonos, y citas
  (hora, duración, lugar, aviso «1 hora», categoría, todo el día, anual, laborables, d/m/a, «7h», sin fecha, sin título, 30 de febrero).
- Las pruebas de siempre de Contactos (31682) y de los manifiestos de Contactos (291) y Calendario (170), con un `llm.h` sin modelo.
