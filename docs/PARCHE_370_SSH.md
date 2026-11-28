# Parche 370: cliente SSH para la red local

## La aplicación

Icono **SSH** (pantalla con «>_», en la columna de la red). Desde la lista de equipos:

- **+ Equipo nuevo**: nombre, dirección (IP o nombre), puerto y usuario. La contraseña se escribe solo para esa vez; **no se guarda**.
- **Buscar en mi red**: pregunta por ARP a toda la red local (una /24) y prueba el puerto 22 de los que contestan (y la puerta de
  enlace). Enseña lo que dice cada uno (`SSH-2.0-OpenSSH_9.6…`, `dropbear…`); **Añadir** rellena el formulario.
- **Conectar**: la primera vez se enseña la **huella** del equipo (`SHA256:…`, la misma que da `ssh-keygen -lf
  /etc/ssh/ssh_host_*_key.pub` en el equipo) y hay que pulsar **Confiar y conectar** (Intro no vale). Se guarda en
  `/etc/ssh_conocidos`. Si otro día la huella es distinta, **no se entra** y se avisa en rojo: puede ser una reinstalación o alguien
  suplantándolo.
- **Instalar clave**: entra con la contraseña una vez y añade la **clave de SOMA** a `~/.ssh/authorized_keys`. Desde entonces se
  entra sin contraseña. **Mi clave** enseña la parte pública para copiarla a mano.
- La terminal es un xterm completo: colores de 16, 256 y 24 bits, negrita/subrayado/inverso, pantalla alternativa (vim, nano,
  htop, less, mc), zona de desplazamiento (tmux, man), líneas de caja dibujadas, caracteres anchos, título de la ventana, modos de
  cursor y pegado entre corchetes. Las flechas, Inicio/Fin, RePág/AvPág, Supr y Esc llegan como en un xterm; **Ctrl+letra** llega
  como carácter de control (Ctrl+C interrumpe, Ctrl+D sale, Ctrl+B para tmux).
- **Copiar**: arrastrar para elegir y Ctrl+C (o el botón derecho). Sin nada elegido, Ctrl+C va al equipo. **Pegar**: Ctrl+V,
  botón derecho o el botón. Rueda: historial (en vim o less mueve el texto). **−/+**: tamaño de letra. Al cambiar el tamaño de la
  ventana, el equipo se entera (`stty size`).

## Seguridad

- Todo el SSH (nombre, TCP, intercambio de claves, cifrado, entrar, el canal) corre en **`sshtun.elf`, un proceso aislado de
  ring 3** por conexión, con solo red, dormir y la hora. El núcleo le pasa lo tecleado y recibe lo que muestra la terminal por dos
  anillos (`src/core/ssh_abi.h`), como el túnel TLS. Si un servidor hostil rompe el SSH, cae ese proceso.
- La huella se comprueba **dentro** del proceso contra la conocida antes de mandar ninguna contraseña.
- La clave de SOMA (32 bytes) vive en `/etc/ssh_clave_soma` y viaja al proceso solo para firmar. La contraseña se borra de la memoria
  en cuanto se manda.
- Protocolo: `curve25519-sha256` con **strict KEX** (`kex-strict-c-v00@openssh.com`, contra Terrapin/CVE-2023-48795); claves de
  servidor `ssh-ed25519`, `ecdsa-sha2-nistp256`, `rsa-sha2-512` y `rsa-sha2-256` (RSA de 2048 bits o más; nunca `ssh-rsa` con
  SHA-1); cifrado `aes128-gcm@openssh.com` o `aes128-ctr` + `hmac-sha2-256` (para Dropbear). SSH-1 se rechaza.
- La orden `ssh` no es de las que puede usar el agente: ejecutar cosas en otros equipos lo decide la persona.

## La orden `ssh`

```
ssh                                 equipos guardados (y si su huella está confirmada)
ssh <equipo|usuario@ip[:puerto]> <orden>   la orden en ese equipo, con la clave de SOMA; su salida y el código de salida
ssh buscar                          equipos con SSH en la red local
ssh clave                           la parte pública de la clave de SOMA
ssh ventana [equipo]                abre la aplicación (y conecta)
```

Solo funciona con equipos cuya huella ya se confirmó en la aplicación, y nunca pide contraseña: hay que instalar la clave de SOMA.

## Piezas

| | |
|---|---|
| `src/core/ed25519.c` | Firmas Ed25519 (de TweetNaCl, dominio público) con la comprobación S < L del RFC 8032 |
| `src/core/x509.c` | `x509_ssh_rsa` y `x509_ssh_p256`: las firmas de servidor de SSH con el RSA y el P-256 que ya había |
| `src/net/ssh_proto.c` | El cliente SSH-2 entero, sin dependencias, con E/S por funciones |
| `src/user/sshtun.c` | El proceso aislado |
| `src/apps/ssh_tun.c` | Lanzarlo y mover los anillos sin bloquear |
| `src/apps/vt_core.c` | El emulador de terminal |
| `src/apps/ssh_app.c` | La aplicación, los equipos, las huellas, la clave, buscar en la red y la orden `ssh` |
| `src/net/net.c` | `arp_barrido`: anota quién contesta a un barrido ARP sin meterlo en la caché (las defensas de SOMA_191 siguen igual) |

## Pruebas

- `tests/test_ssh_370.py` contra **OpenSSH 9.6 de verdad** (cinco `sshd` con configuraciones distintas). Comprueba las claves
  Ed25519, ECDSA y RSA con la huella idéntica a `ssh-keygen`; GCM y CTR con strict KEX; contraseña, contraseña mala,
  keyboard-interactive y la clave de SOMA en `authorized_keys`, y «solo clave» sin tenerla. Además ejecuta órdenes con su código
  de salida, abre una terminal con pty y `stty size` tras cambiar de tamaño, y saca 3 MB con renegociaciones de claves
  (`RekeyLimit`), tanto en CTR como en GCM. Ed25519 se compara contra OpenSSL. Un servidor falso que manda basura y paquetes rotos
  produce 32 errores ordenados, sin fallos de ASan.
- `tests/test_vt_370.c`: 41 comprobaciones del emulador más fuzz. Además se reprodujeron sesiones reales grabadas de vim, nano
  y tmux.
- `tests/test_sshapp_370.c`: la aplicación pintada con la fuente real y el túnel simulado: buscar en la red, añadir, huella nueva
  y confirmada, contraseña mala y buena, terminal, teclas, copiar y pegar, historial, huella cambiada, instalar la clave y la orden
  `ssh`.
