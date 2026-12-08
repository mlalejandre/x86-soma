# Parche 619 — Lector de huellas: detección y pantalla de bloqueo preparada

<!-- SOMA_619_HUELLA -->

Quinta de las tareas finales, en su parte segura: SOMA reconoce el lector, lo enseña en Ajustes y la pantalla de bloqueo ya sabe
desbloquear con el dedo. Falta el controlador del protocolo, que vendrá aparte y se probará con el portátil delante.

## Por qué en dos partes

El lector del T480s es un Synaptics «Prometheus» (USB **06cb:009a**). No da la imagen de la huella como los lectores sencillos:

- se empareja con el equipo mediante un intercambio cifrado, parecido a TLS, con certificados y claves propias;
- necesita un firmware propietario de Lenovo (va en su instalador de Windows, así que SOMA no lo puede llevar);
- guarda y compara las huellas dentro del chip.

No hay documentación pública: solo un controlador comunitario hecho por ingeniería inversa (python-validity). Mandarle órdenes
equivocadas puede dejarlo sin firmware o desemparejado hasta un restablecimiento de fábrica. Por eso este parche **no le manda
nada**: solo lee lo que cualquier dispositivo USB enseña al conectarse.

## Qué hay ya

- **Reconocerlo**: tabla de lectores conocidos (el 06cb:009a del T480s y otros de ThinkPad de 2016 a 2021) con lo que le falta a
  cada uno. Se mira en la lista de dispositivos USB que ya tiene el controlador xHCI.
- **Ajustes > Privacidad > Lector de huellas**: qué lector hay y en qué estado está:
  - *detectado, SOMA aún no sabe hablar con él*;
  - *listo, sin huellas guardadas*;
  - *listo: desbloquea la pantalla con el dedo*.
- **Orden `huella`**: lo mismo, más los equipos que llevan ese lector y si la pantalla de bloqueo dejaría usar el dedo ahora.
- **El sitio del controlador**: `struct huella_controlador` (cuántas huellas hay, empezar a esperar un dedo, mirar el resultado y
  parar) y `huella_registra()`. El controlador del 06cb:009a se enchufará ahí, en un proceso aislado.
- **Pantalla de bloqueo**: cuando haya controlador y huellas, ofrece «Pon el dedo en el lector o escribe tu contraseña», con un
  dibujo de huella junto al campo; si coincide, desbloquea. Si no coincide, lo dice y vuelve a esperar.

## Política de seguridad (la de los móviles)

- **Nunca tras encender**: la primera vez, contraseña. La huella no puede abrir el llavero, que se cifra con la contraseña; así
  el llavero ya está abierto cuando se usa el dedo.
- **Tras 5 intentos fallidos seguidos**, contraseña.
- **Si hace más de 48 horas** de la última contraseña, contraseña.
- **Solo para desbloquear**: nunca para cambiar o quitar la contraseña.

## Pruebas

- `tests/test_huella_619.c` (en `make test`): lectores conocidos y desconocidos, y toda la política (arranque, 48 h, reloj hacia
  atrás, 4 y 5 fallos, la contraseña lo rearma).
- `tests/prueba_huella_619.py` (QEMU):
  - sin lector, lo dice;
  - con un lector de mentira con los descriptores del T480s (`tests/huella_falsa.py`, por usbredir), lo reconoce, dice qué le
    falta y en qué equipos va, y no se le manda ninguna orden propia;
  - por la pantalla de verdad: se pone una contraseña, se bloquea, una mala se rechaza y la buena desbloquea;
  - tras la buena, la política ya dejaría el dedo, y sin controlador nunca se desbloquea con la huella.

## Siguiente paso

El controlador del 06cb:009a, en un proceso aislado y con el portátil delante. El emparejamiento y la carga del firmware se harían
solo con una orden explícita, y el firmware lo aportaría la persona.
