# Parche 608 — Bluetooth (5): auriculares y altavoces (A2DP)

<!-- SOMA_608_BLUETOOTH_AUDIO -->

Sugerencia 6 de la valoración: el Bluetooth ya manejaba ratones y teclados de bajo consumo, y ahora también **suena por unos
auriculares o un altavoz Bluetooth**. Es el perfil A2DP, con el códec obligatorio SBC.

## Cómo se usa

- **En Ajustes > Bluetooth**: Buscar, elegir los auriculares y pulsar *Emparejar*. Desde ese momento todo el sonido del sistema
  va a los auriculares, también lo que ya estaba sonando. Aparece el aviso «Sonido por Bluetooth: …». Si se apagan, vuelve a los
  altavoces.
- Si unos auriculares vinculados se encienden con el Bluetooth de SOMA encendido, se conectan solos. También se puede pulsar
  *Conectar* en su fila, o escribir `bluetooth conecta <n>`.
- Orden `bluetooth audio`: el estado, la configuración SBC, los paquetes enviados y lo que se haya perdido. `audio info` dice qué
  salida se está usando.

## Cómo funciona

- **Proceso aislado `btsvc`** (todo lo que llega por radio se analiza ahí, en `src/user/bt_clasico.inc`):
  - Bluetooth clásico (BR/EDR):
    - conexión ACL;
    - emparejamiento seguro simple sin código (Just Works). Los auriculares antiguos que piden PIN reciben «0000»;
    - la clave de enlace se guarda con las otras en `/etc/secreto/bluetooth.conf`;
    - el enlace se cifra.
  - Solo se aceptan conexiones entrantes de auriculares ya vinculados. El adaptador acepta llamadas, pero no aparece en las
    búsquedas de otros.
  - L2CAP básico con su configuración. Los créditos ACL del adaptador se respetan: nunca se mandan más paquetes de los que
    admite.
  - AVDTP:
    - como iniciador: DISCOVER, GET_CAPABILITIES, SET_CONFIGURATION, OPEN, START y SUSPEND;
    - también contesta a lo que pidan los auriculares, que al reconectar a veces montan ellos el audio.
  - Se elige 44,1 kHz (si no, 48 kHz), estéreo conjunto, 16 bloques, 8 subbandas y bitpool 53. Es la «alta calidad» de A2DP.
  - Tras 3 s sin sonido se hace una pausa (SUSPEND), que ahorra batería a los auriculares.
- **Codificador SBC propio** (`src/core/sbc_enc.c`), en punto fijo, sin memoria dinámica ni coma flotante.
  - Los 80 coeficientes del prototipo (tabla 12.24 de A2DP) se han contrastado con lo que produce libsbc.
  - Contra el decodificador de ffmpeg da la misma relación señal/ruido que libsbc en todas las configuraciones probadas (de
    34 a 54 dB según el bitpool), y libsbc acepta el CRC de cada trama.
- **En el núcleo**, los auriculares son otra salida de sonido:
  - para `audio.c` son un «hardware» cuyo DMA lee al ritmo del reloj;
  - lo que lee pasa al proceso por un anillo nuevo de la región compartida; el proceso lo remuestrea si hace falta y lo
    codifica;
  - `audio_cambia_hw` cambia de salida sin cortar el flujo (la FIFO sigue y el reloj de audio no salta);
  - el sistema puede sonar por Bluetooth aunque no tenga tarjeta de sonido.

## Lo que aún no

- El volumen de los auriculares: AVRCP con volumen absoluto. Por ahora se usa el de los propios auriculares.
- El micrófono de los auriculares: HFP/HSP.
- Otros códecs (AAC, aptX, LDAC).
- El retardo que anuncian los auriculares no se descuenta en el vídeo: puede ir unos 150-200 ms por delante del sonido.

## Comprobado

- `tests/test_sbc_608.py` (anfitrión, en `make test`): 6 configuraciones contra ffmpeg y libsbc.
- `tests/test_audio.c`: nueva prueba de cambio de salida en mitad de un flujo. Lo de la FIFO sale por la nueva salida en
  orden, la vieja se para y el reloj no retrocede.
- `tests/prueba_bluetooth_audio_608.py`: QEMU sin tarjeta de sonido, con el Intel 8265 de mentira y unos auriculares clásicos
  de mentira (`tests/bt_auriculares.py`). Se comprueba, de 17 en 17 puntos:
  - que se emparejan sin código y cifran;
  - que el audio se configura en SBC a 44,1 kHz, estéreo conjunto y bitpool 53;
  - que un tono de 1000 Hz llega como 1000 Hz y dura 2,09 s, decodificado con ffmpeg;
  - que los paquetes RTP y las tramas SBC son correctos y que no se pasa de créditos ni del tamaño de ACL;
  - que entra en pausa a los 3 s;
  - que los auriculares se apagan y se encienden, piden ellos la conexión y SOMA la acepta con la clave guardada, vuelve a
    montar el audio y un tono de 440 Hz llega bien;
  - que olvidarlos los quita.
- Siguen pasando las pruebas de Bluetooth 589, 590, 591 y 597. x86_64 y aarch64 compilan sin avisos.

Necesita `make`.
