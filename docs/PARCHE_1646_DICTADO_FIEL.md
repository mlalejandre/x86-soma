# Parche 1646: los dictados largos ya no pierden frases

<!-- SOMA_1646_DICTADO_FIEL -->

El banco del 1644 encontró el fallo principal del dictado: **en grabaciones reales de más de 30 segundos se perdía una de cada cuatro palabras**, casi siempre frases enteras y sin avisar.

## Qué pasaba y qué se hace

**Dictados de más de 30 s.** Whisper trabaja con ventanas de 30 segundos. Se avanzaba de ventana en ventana a ciegas, cortando donde cayera, y con la ventana llena el modelo se saltaba trozos. Ahora un dictado de más de 29 s (sin contar lo que sobra de las pausas largas) se parte en trozos de 26 s como mucho, siempre en la pausa más larga que haya en su segunda mitad. Si no hay ninguna pausa, se corta por donde menos suena. Los dictados más cortos no cambian.

**Frases de subtítulos.** El filtro del 245 tiraba el dictado entero si aparecía algo como «gracias por ver», «suscríbete» o «www». «Gracias por ver el informe tan rápido…» no escribía nada. Ahora se quita solo la frase sospechosa, y solo si habla de subtítulos o es, palabra por palabra, una despedida de vídeo.

**«No se oye ninguna voz».** El detector daba por ruido una grabación con la señal desplazada o con mucho ruido de fondo. Ahora mide sin el desplazamiento y, si el sonido sube y baja como al hablar, lo reconoce entero. Un ventilador, el silencio o el teclado siguen sin escribir nada.

## Interruptores

`soma.dictado_trozos=off` y `soma.dictado_fiel=off`. Para comparar con un archivo: `voz -S 0 -W archivo.wav`.

## Pruebas

- `tests/test_voz_1646.cpp`: por dónde se corta, que el corte no dependa de lo que se diga después, las frases de subtítulos y el detector con ruido.
- El banco del dictado, antes y después: [DICTADO_MEDIDAS.md](DICTADO_MEDIDAS.md).
