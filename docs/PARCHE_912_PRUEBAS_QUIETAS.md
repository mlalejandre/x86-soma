# Parche 912 — Las pruebas que fallaban a ratos

<!-- SOMA_912_PRUEBAS_QUIETAS -->

Segundo de la lista de mejoras. Tres pruebas se veían fallar y pasar sin cambiar nada cuando la máquina estaba cargada; en GitHub
podían dar rojos falsos.

## exec-elf («los dos procesos no se turnan») y media GUI («huecos de audio»)

Son escenarios de `tools/fault_check.py` (`make fault-check`) en QEMU sin KVM, que dependen del reloj de la máquina:

- **exec-elf** lanza dos `ticker` con dos órdenes por la consola serie y pide que el segundo empiece antes de que el primero acabe
  (500 ms). Con la máquina cargada, la segunda orden puede tardar más en llegar y los dos se ejecutan bien, pero uno tras otro.
- **media GUI** (y media, vídeo) cuenta los huecos de audio del reproductor: con el anfitrión ocupado, QEMU no da a tiempo
  al reproductor y el audio se queda sin datos un momento.

Ya había una repetición única para la captura de audio de QEMU 8.2. Ahora la misma repetición vale para estos fallos de reloj
(`de_reloj`): si **todos** los fallos de un escenario son de reloj, se repite una vez; si vuelve a fallar, falla. Un fallo de
verdad (la cuenta de fotogramas, el audio alimentado, la imagen, un panic, que no haya dos procesos) nunca se repite.

## test_vplay_252 en paralelo

La prueba compila unas 270 fuentes de terceros y genera sus vídeos con ffmpeg en `build/tests/vplay252/`, y reutiliza lo que ya
existe. Dos pasadas a la vez (por ejemplo `make test-rapido` y `tools/github_check.py`, o una prueba cortada a medias) hacían que
una viera los `.o`, el ejecutable o los `.mp4` a medio escribir de la otra y fallara al enlazar o al leer el vídeo. Ahora:

- **una pasada cada vez**: un cerrojo (`flock`) sobre `build/tests/vplay252/.cerrojo`; la segunda espera a la primera y luego
  reutiliza lo que esta dejó;
- **nada a medias**: cada `.o`, el ejecutable y cada vídeo se escriben con otro nombre y se renombran al acabar
  (`os.replace`), así un archivo a medias de una prueba cortada nunca parece hecho.

La prueba es determinista (reloj simulado): sola tarda unos 8 s con la caché.

## Pruebas

- `tests/test_pruebas_quietas_912.py` (en `make test`): `de_reloj` reconoce los mensajes que da cada escenario (sacados del
  propio `fault_check.py`, para que cambiar uno no deje la repetición sin efecto) y no reconoce los fallos de verdad; la
  repetición usa `de_reloj`; `test_vplay_252` tiene el cerrojo y escribe aparte.
- Dos `test_vplay_252` a la vez, borrando antes los vídeos: los dos `OK`, sin archivos temporales sueltos.
- `make fault-check` completo en verde.
