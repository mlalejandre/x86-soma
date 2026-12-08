# Parche 584 — Reposo con la pantalla apagada (tapa cerrada)

<!-- SOMA_584_REPOSO -->

Primera sugerencia de la valoración del sistema: **suspender a RAM**. Lo que se ha podido hacer y lo que no.

## Por qué todavía no hay S3

Suspender a RAM (S3) apaga casi todo el equipo y, al volver, el sistema operativo tiene que volver a encender cada dispositivo. En
el T480s el problema es la pantalla: la imagen la prepara el firmware al arrancar (SOMA dibuja en el *framebuffer* que deja) y al
despertar de S3 el firmware UEFI no lo vuelve a preparar; eso lo hace el controlador de la gráfica (i915 en Linux), que SOMA no
tiene. Suspender hoy sería despertar con la pantalla en negro. S3 queda pendiente de un controlador de la gráfica Intel (o, en
arranque BIOS, de volver a llamar a la BIOS de vídeo al despertar).

## Lo que hace este parche

- **Reposo con la pantalla apagada**, al cerrar la tapa o con la orden `reposo`:
  - el escritorio deja de dibujar y pasa a esperar hasta un segundo, o hasta que llegue una tecla o el ratón (el mismo aviso que
    usa la espera del escritorio desde el 560); el núcleo 0 pasa de unos 20 despertares por segundo del escritorio a 1;
  - la luz del panel se apaga (ya se hacía con la tapa) y la pantalla queda en negro sin capas encima;
  - el procesador pasa al perfil de ahorro (preferencia de energía de HWP) y vuelve al que hubiera;
  - un vídeo que se estuviera viendo se pausa; la música sigue sonando;
  - al volver, si hay contraseña, **se pide la contraseña** (como al volver de una suspensión en cualquier sistema).
- Termina al abrir la tapa, con una tecla o el ratón (con la tapa cerrada, el teclado no cuenta) o con `reposo fin`.
  `reposo estado` dice si está activo, cuántas veces y cuánto tiempo en total.
- `tools/perfil_reposo.py --escenarios vacio,reposo`: el escenario `reposo`.
- De paso, al salir de la pantalla completa del reproductor y del reposo se repone el fondo entero (el escritorio solo repone lo
  que cambia).

## Comprobado

- `tests/prueba_reposo_584.py` (nueva): en QEMU, `reposo` deja la pantalla en negro, `reposo estado` lo dice, una tecla (por el
  monitor de QEMU) lo termina y el escritorio vuelve igual que estaba. 5 de 5.
- `tools/perfil_reposo.py --escenarios vacio,reposo`: escritorio vacío 98 % en HLT y 30 despertares por segundo; en reposo, 100 %
  en HLT y 12 (el escritorio: de 20 a 1).
- La pantalla completa del reproductor sigue bien (`prueba_media_579.py avi webm`, 18 de 18); `make boot-smoke`; AArch64 compila.
- Necesita `make`.
