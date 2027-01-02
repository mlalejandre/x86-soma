# Parche 1644: un banco de pruebas para el dictado

<!-- SOMA_1644_BANCO_DICTADO -->

No cambia cómo funciona el dictado: sirve para medirlo. Hasta ahora, cada ajuste se juzgaba con una o dos frases.

**En el ordenador**, `tools/banco_dictado.py`:

- Crea los audios. Unos salen de voces sintéticas de Piper, a partir de 63 textos propios (`tools/banco_dictado/corpus.txt`), limpios y con pausas, ruido, eco, poco volumen o banda de teléfono. Otros son de personas, de dos corpus abiertos que traen su texto: MLS (audiolibros de LibriVox) y FLEURS. También acepta grabaciones propias.
- Los reconoce con el mismo código que SOMA, compilado para Linux (`make voz-host`).
- Cuenta palabras cambiadas, omitidas e inventadas, y compara dos versiones por grupos.

Ni los audios ni los modelos se guardan en el repositorio. Cómo se usa y los resultados, en [DICTADO_MEDIDAS.md](DICTADO_MEDIDAS.md).

**En el portátil**, `voz mide` repite el último dictado (`/voz/dictado.wav`) tres veces, enseña cuánto tarda cada paso (descomprimir, lanzar, cargar, codificador, decodificador) y lo guarda en `/voz/medida_dictado.txt`.

El programa de voz admite además opciones sueltas para probar cada pieza: `-L lista` (muchos audios con el modelo cargado una vez), `-D` (tiempos), `-C`, `-V`, `-G`, `-M`, `-K`, `-F`.

## Pruebas

- `tests/test_banco_dictado_1644.py`: que el banco cuente bien (números en letra, normalización y los tres tipos de error).
