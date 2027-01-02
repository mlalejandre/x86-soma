# Medidas del dictado

Parches 1644 a 1649, noche del 2 de enero de 2027. Modelo «Preciso» (`ggml-small-q5_1.bin`).

**Nada de esto está medido en el T480s ni con la voz del autor.** Los errores son de grabaciones sintéticas y de personas leyendo; los tiempos, de una máquina de Linux con un solo hilo, y sirven para comparar versiones entre sí, no como cifras del portátil. Para medir allí: `voz mide`.

## Aciertos, antes y después

Porcentaje de palabras mal (cambiadas, omitidas o inventadas) y, aparte, de palabras omitidas. «Graves» son los audios con más del 30 % de error.

| Grupo | Audios | Error antes | Error ahora | Omitidas antes | Omitidas ahora | Graves antes | Graves ahora |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Todo** | 180 | 13,3 % | 6,5 % | 7,9 % | 0,6 % | 12 | 5 |
| Personas, 5 a 12 s | 13 | 2,8 % | 2,8 % | 0,0 % | 0,0 % | 0 | 0 |
| Personas, 12 a 30 s | 37 | 8,6 % | 6,4 % | 2,9 % | 0,6 % | 1 | 0 |
| Personas, más de 30 s | 12 | 28,8 % | 6,4 % | 24,8 % | 0,6 % | 4 | 0 |
| Sintética, 2 a 4 s | 17 | 9,5 % | 9,5 % | 0,0 % | 0,0 % | 3 | 3 |
| Sintética, 5 a 12 s | 19 | 12,7 % | 6,8 % | 6,8 % | 0,8 % | 2 | 1 |
| Sintética, 12 a 30 s | 16 | 4,3 % | 4,3 % | 0,1 % | 0,1 % | 0 | 0 |
| Sintética, más de 30 s | 10 | 14,6 % | 6,3 % | 9,2 % | 0,6 % | 1 | 0 |
| Sintética con pausas de 1 a 3 s | 7 | 8,6 % | 8,6 % | 2,0 % | 2,0 % | 1 | 1 |
| Sintética con poco volumen | 7 | 4,9 % | 4,9 % | 1,2 % | 1,2 % | 0 | 0 |
| Sintética con ruido suave | 7 | 6,5 % | 6,5 % | 0,4 % | 0,4 % | 0 | 0 |
| Sintética con ruido fuerte | 7 | 8,6 % | 7,3 % | 1,2 % | 0,4 % | 0 | 0 |
| Sintética con eco | 7 | 8,6 % | 8,6 % | 0,0 % | 0,0 % | 0 | 0 |
| Sintética con banda de teléfono | 7 | 9,8 % | 9,8 % | 2,0 % | 2,0 % | 0 | 0 |
| Sintética con micrófono de portátil simulado | 7 | 11,0 % | 11,0 % | 2,0 % | 1,6 % | 0 | 0 |
| Sintética con el final cortado | 7 | 5,7 % | 5,7 % | 0,4 % | 0,4 % | 0 | 0 |

- De 180 audios, 22 mejoran, uno empeora en una palabra y 151 dan exactamente el mismo texto.
- Casi toda la mejora está en los dictados de más de 30 segundos.
- Sin voz (silencio, ventilador, ventilador que oscila, zumbido de la red, teclado): no se escribe nada en ninguno de los cinco.

## Sospechosos, uno a uno

Cada prueba cambia una sola cosa. Las 50 locuciones de referencia son de personas, de 5 a 30 segundos: 7,7 % de error con lo de antes.

| Sospechoso | Prueba | Error | Conclusión |
|---|---|---|---|
| Cortes a los 30 s | partir en las pausas, trozos de 26 s (22 audios largos) | 22,2 % → 6,3 % | **Era esto.** Encendido |
| | trozos de 14 s, audios largos | 6,2 % | Igual que con 26 s |
| | trozos de 14 s, audios de 12 a 30 s | 8,6 % → 9,1 % | Empeora: se queda en 26 s |
| Filtros 245 y 249 | quitar solo la frase sospechosa | un dictado entero recuperado | Encendido |
| Recorte de silencios | sin recortar | 7,7 % → 7,5 % | Tres palabras de diferencia entre 1 555, y tarda más: se deja |
| Ventana recortada (`audio_ctx`) | ventana completa | 7,7 % → 7,7 % | Inocente, y la completa tarda más: se deja |
| Búsqueda en haz de 5 | un solo camino | 7,7 % → 7,9 % | Se deja el haz |
| Recorte de silencios, otra vez | más margen alrededor de la voz | 7,7 % → 7,9 % | No ayuda |
| Marcas de tiempo | decodificar con ellas | 7,7 % → 7,5 % | Dos palabras de diferencia: se deja |
| Modelo comprimido | sin comprimir (466 MB) | 7,7 % → 7,3 % | Seis palabras de diferencia entre 1 555. Solo informativo: el modelo no se toca |
| Micrófono: paso de 48 a 16 kHz | filtro bueno en vez de promediar de tres en tres | 7,4 % → 7,3 % | Sin diferencia (30 textos sintéticos). No se toca |
| Soltar Alt antes de tiempo | quitar los últimos 120 ms de voz | sin diferencia clara | No hace falta seguir grabando al soltar |

## Defectos de la captura (1650)

Veinte grabaciones (16 de personas y 4 sintéticas) estropeadas a propósito, para saber cuáles hacen daño y a qué se parecen sus errores.

| Defecto | Error | Omitidas |
|---|---:|---:|
| Ninguno | 4,8 % | 0,6 % |
| Saturada al doble (0,6 % de muestras en el tope) | 4,8 % | 0,6 % |
| Saturada al cuádruple (6,5 %) | 5,5 % | 0,6 % |
| Saturada diez veces (23 %) | 8,0 % | 0,8 % |
| Muy baja, con pocos bits | 5,3 % | 0,6 % |
| Cortes de 5 ms cada 85 ms | 5,0 % | 0,6 % |
| Cortes de 5 ms cada 30 ms | 6,1 % | 1,1 % |
| Falta un trozo de 650 ms | 13,9 % | 6,7 % |
| Faltan seis trozos de 150 ms | 19,1 % | 4,8 % |
| Faltan tres trozos de 650 ms | 31,5 % | 20,8 % |

## Tiempos

Milisegundos entre soltar Alt y tener el texto, mediana de dos medidas, un solo hilo. En Linux el modelo se carga en 0,1 s porque ya está en memoria; en el T480s eran 2 s, que ahora caen mientras se habla.

| Audio | Antes | Modelo ya cargado (1645 a 1647) | Además, empezando en la pausa (1648) |
|---|---:|---:|---:|
| 2,7 s | 3 050 | 2 250 | 720 |
| 5,8 s | 5 650 | 4 190 | 1 930 |
| 7 s | 6 900 | 4 950 | 2 310 a 4 990 |
| 20 s | 15 700 | 12 330 | 13 190 |
| 38 s | 38 800 | 18 020 | 18 230 |

- Empezar en la pausa solo ayuda si se calla más de 0,3 s antes de soltar. Los dos audios largos acaban sin esa pausa: la diferencia entre columnas es ruido de la medida.
- En el de 38 s, al soltar solo queda por reconocer el último trozo.
- Memoria del programa: de 974 a 560 MiB. En SOMA cada página cuesta tiempo (se reserva, se borra y se devuelve); en Linux, no. Por eso esta mejora, y la de calentar el modelo, aquí no se ven y habrá que medirlas en el portátil.
- El coste fijo de 0,85 s que se sospechaba encaja con eso: la primera pasada pide 132 MB para el haz. Ahora se piden al calentar. Falta confirmarlo en el T480s.

## El banco

Todo queda en una carpeta fuera del repositorio (por defecto `../banco_dictado`).

```
make voz-host ARCH=x86_64
mkdir -p ../banco_dictado/voz_raiz/modelos
cp ggml-small-q5_1.bin ../banco_dictado/voz_raiz/modelos/
python3 tools/banco_dictado.py audios --piper CARPETA_DE_VOCES
python3 tools/banco_dictado.py reales --mls CARPETA --fleurs CARPETA
python3 tools/banco_dictado.py propias --dir CARPETA
python3 tools/banco_dictado.py mide ahora
python3 tools/banco_dictado.py mide antes --op "-S 0 -W"
python3 tools/banco_dictado.py compara antes ahora
python3 tools/banco_dictado.py fallos ahora -n 10
```

- **Modelos:** `ggerganov/whisper.cpp` en Hugging Face.
- **Voces sintéticas:** Piper (`rhasspy/piper-voices`), seis voces: tres de España, dos de México y una de Argentina. Necesita `pip install piper-tts numpy` y `ffmpeg`.
- **Personas:** MLS en español (`facebook/multilingual_librispeech`, parte `test`: 20 lectores de LibriVox, con sus tres archivos de texto y los FLAC en la misma carpeta) y FLEURS `es_419` (`test.tsv` al lado de la carpeta con los audios descomprimidos). Son lectores, no gente dictando.
- **Propias:** `x.wav` con `x.txt` al lado. Forman un grupo aparte.

Se comparan las palabras sin mayúsculas, signos ni acentos y con los números en letra. Las voces sintéticas cambian un poco cada vez que se crean: para comparar dos versiones hay que usar los mismos audios.
