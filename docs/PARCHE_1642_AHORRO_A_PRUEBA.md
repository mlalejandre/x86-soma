# Parche 1642: lo que solo se puede juzgar en el T480s

<!-- SOMA_1642_AHORRO_A_PRUEBA -->

Va encima del 1641. QEMU no tiene medidor de consumo, ni sueño profundo, ni una WiFi 8265. Estas mejoras están escritas, pero **apagadas**: con este parche SOMA se comporta igual que con el 1641 hasta que tú enciendas algo.

## Qué hacer en el portátil

1. Actualiza el pendrive con la imagen nueva. Trae un archivo más, `ENERGIA.TXT`.
2. Arranca, conéctate a tu WiFi y deja el escritorio quieto, sin ventanas que se muevan.
3. Quita el cargador y escribe `ahorro mide` en la Terminal. Tarda unos 4 minutos. No toques nada, ni el ratón.
4. Mándame `ENERGIA.TXT`.

La orden mide el consumo tal cual, con cada mejora por separado, con todas a la vez y otra vez tal cual. La diferencia entre la primera medida y la última es el error. Al acabar deja todo como estaba. `ahorro para` la interrumpe.

Con esos números decido cuáles se quedan encendidas.

## Las mejoras

| Nombre | Qué hace | Qué puede salir mal |
|---|---|---|
| `pcid` | Pasar de un programa al núcleo no vacía la caché de traducciones | Un programa vería memoria vieja y fallaría |
| `sueno8`, `sueno10` | Los núcleos duermen hasta C8 o C10; hoy, hasta C6 | Algo tarda hasta 1 ms más en responder |
| `enlaces` | Los enlaces PCIe se apagan sin tráfico (ASPM L1), si los dos extremos lo admiten | Una tarjeta deja de contestar |
| `nvme` | El disco interno, si SOMA no lo usa, se duerme | Ninguno conocido: despierta solo si lo pides |
| `wifi` | La tarjeta avisa al llegar algo, en vez de mirarla 125 veces por segundo | La WiFi va a tirones |

Cada una se prueba con `ahorro <nombre> on` y se quita con `off`. No se guarda nada: si algo va mal, reinicia.

`ahorro reparto N` cambia desde cuántos puntos se reparte un dibujo entre los núcleos. `ahorro mide` compara, para varios tamaños, el tiempo y la energía con un núcleo y con todos. El dibujo sale igual de las dos maneras.

`soma.pcid=on` en el arranque enciende PCID desde el principio.

## Lo que está probado y lo que no

- **PCID**: probado en Bochs, que sí lo emula. Arranca hasta el escritorio, pasa las pruebas de aislamiento y se enciende y apaga en marcha.
- **Enlaces y sueño del disco**: la lógica, contra aparatos simulados (`tests/test_ahorro_pci_1642.c`). En QEMU, un NVMe dormido despierta y se lee bien.
- **WiFi**: el controlador entero, contra una tarjeta simulada (`tests/test_iwl_avisa_1642.c`). Sin tráfico pasa de 125 despertares por segundo a 19, y cada trama espera 2 ms como mucho, no 7. Si la tarjeta deja de avisar, vuelve sola a mirarla como antes. Falta verlo con la tarjeta de verdad.
- **C8 y C10**: **sin probar**. Siguen el manual de Intel y lo que hace Linux.

## Lo que no he hecho

- **Vídeo por la gráfica (NV12)**: ya lo hace tu 1625 con el plano de vídeo. No he tocado nada.
- **Decodificar vídeo con la gráfica**: necesita su firmware y probar con la tarjeta delante. A ciegas no sería serio.
- **Las consolas con SSE2**: lo he medido con `make banco-emu` y no compensa. Un cuadro de Super Nintendo cuesta lo mismo, unos 3,6 ms.

## Pruebas

- `tests/test_ahorro_pci_1642.c`: los enlaces PCIe y el sueño del disco, contra aparatos simulados.
- `tests/test_iwl_avisa_1642.c`: la WiFi encendida, apagada, con una tarjeta que nunca avisa y con una que deja de avisar.
- `tests/test_kpti_940.py`: vigila que PCID nunca deje memoria vieja a la vista de un programa.
- `tests/prueba_ahorro_1642.py`, en QEMU: de serie todo está apagado, el NVMe despierta bien y `ahorro mide` lo deja todo como estaba.
