# SOMA_1129_MARCOS - un marco avisa cada vez que carga

Una prueba del 1119 fallaba una vez de cada cuatro en la batería: pulsar un enlace que abre en un `<iframe>` y esperar a su `load`. No era la prueba.

- El aviso `load` del marco salía **antes de tiempo**, con el documento viejo, si algo miraba el marco entre la pulsación y la carga; y cuando llegaba el nuevo ya no salía. Ahora sale uno por cada carga, cuando está la nueva.
- Un enlace o un `location` de **dentro** del marco también avisan a la página de fuera. Hay formularios y pasarelas de pago que esperan eso.
- `marco.src = marco.src` (lo que hacen muchas webs para parar un vídeo o recargar un anuncio) vuelve a cargarlo. No hacía nada.
- `marco.contentWindow.location.reload()` recarga. No hacía nada.

## Pruebas

Bloque 1129 de `tests/test_motor_web_959.py`: la secuencia de avisos de seis cargas seguidas, la misma que da Chrome. El bloque 1119, repetido seis veces: las seis bien.

Queda: mientras un marco del mismo sitio aún no ha cargado nada, `contentDocument` es `null`; en Chrome es un documento en blanco.

No se ha tocado ningún archivo protegido.
