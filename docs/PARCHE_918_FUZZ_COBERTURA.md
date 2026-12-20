# Parche 918 — Qué se prueba al azar de lo que llega de fuera

<!-- SOMA_918_FUZZ_COBERTURA -->

Segundo de la parte B de la lista de mejoras: «pruebas con datos al azar de lo que llega de fuera al núcleo: descriptores USB,
mensajes RNDIS/CDC de un dispositivo y el lector exFAT; mirar antes la cobertura». Mirada la cobertura, **casi todo estaba ya**;
este parche cierra los dos huecos que quedaban y deja el mapa escrito.

## El mapa (todo con ASan y UBSan)

| Lo que llega de fuera | Dónde se lee | Prueba al azar |
|---|---|---|
| Descriptores y mensajes USB del controlador | `xhci_proto.c` | `make fuzz-xhci` (`tests/test_xhci.c`) |
| Descriptores HID (teclados, ratones, mandos) | `hid_proto.c` | `make fuzz-hid` |
| Descriptores de pantallas táctiles | `tactil.c` (`tactil_mapa`, `tactil_informe`) | `test_tactil_637` (20 000 descriptores de la Melfas estropeados, con informes) |
| Gestos de la pantalla táctil | `tactil.c` (`tactil_gesto_*`) | **nuevo**: `test_tactil_910`, 200 000 fotogramas al azar |
| Memorias USB (Bulk-Only, SCSI) | `msc_proto.c` | `make fuzz-msc` |
| Discos NVMe | `nvme_proto.c` | `make fuzz-nvme` |
| Red por USB: RNDIS, CDC-NCM, CDC-ECM, la MAC | `usbnet_proto.c` | `test_usbnet_171` (300 000 entradas, con las cabeceras de cada formato para pasar de la primera comprobación) |
| El aviso de enlace de RNDIS (908) | `rndis_indicate_link` | **nuevo**: en `test_usbnet_171` |
| exFAT, NTFS, ext4 (pendrives y discos ajenos) | `exfat.c`, `ntfs.c`, `ext4.c` | `make fuzz-archivos` (`fuzz_discos_571`, 100 000 imágenes estropeadas por formato) |
| FAT | `fat.c` | `make fuzz-fat` |
| Comprimidos (ZIP, TAR, GZ, XZ, BZ2, 7z, RAR) | el Compresor (ring 3) | `make fuzz-archivos` |
| ROM y partidas de las consolas | los emuladores (ring 3) | `make fuzz-archivos` y `make fuzz-partidas` (917) |
| Páginas web, JavaScript, vídeo (Matroska) | `websvc`, `vplay` (ring 3) | `make fuzz-web`, `make fuzz-js`, `fuzz_mkv_583` |

Lo que no tiene prueba al azar propia es la parte de los drivers que habla con el hardware (`xhci.c` recorriendo la configuración
de un dispositivo, los hubs): se apoya en `xhci_proto.c`, que sí la tiene, y separar más trozos puros sería un trabajo aparte.

## Qué cambia

- `test_usbnet_171`: el aviso de enlace de RNDIS del 908 (`rndis_indicate_link`) entra en las 300 000 entradas al azar, una de
  cada ocho con la cabecera de un aviso para que pase de la primera comprobación.
- `test_tactil_910`: 200 000 fotogramas al azar (de 0 a 10 dedos, identificadores repetidos, posiciones cualesquiera, tiempos que
  a veces van hacia atrás) con y sin zona de desplazamiento: ningún evento sale de la pantalla ni de la cola, y al soltar los
  dedos y esperar, ningún gesto se queda activo (la inercia y la pulsación larga se acaban).

Ninguna de las dos encontró nada.
