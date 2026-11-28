# Parche 371: VPN WireGuard

## La aplicación

Icono **VPN** (escudo con candado, en la columna del sistema). Arriba, el estado; debajo, los perfiles.

- **+ Pegar o importar .conf**: se pega el archivo `.conf` que da el proveedor o el router (Mullvad, Proton, IVPN, AirVPN, Fritz!Box,
  OpenWrt, pfSense, wg-easy…) con **Pegar del portapapeles** o Ctrl+V, o se lee con **Leer archivo** escribiendo su ruta. Debajo se
  ve al momento lo que se ha entendido (servidor, tu dirección, si va todo el tráfico, si lleva clave compartida) o el error en
  claro («Falta Endpoint en [Peer]», «PublicKey no es una clave válida», «Endpoint IPv6: SOMA todavía no tiene IPv6»…).
  Abrir un `.conf` de WireGuard en el **gestor de archivos** abre esta pantalla con el nombre del archivo; la copia temporal que
  hace el gestor (lleva la clave privada) se vacía al leerla.
- **+ Crear a mano**: nombre, servidor (`dirección:puerto`; sin puerto, 51820), clave pública del servidor, tu dirección en la VPN,
  DNS, qué va por la VPN (AllowedIPs, por defecto `0.0.0.0/0`) y clave compartida opcional. SOMA crea una **clave nueva** y enseña
  su parte pública con **Copiar**, para darla de alta como Peer en el servidor. Keepalive de 25 s.
- **Conectar / Desconectar** en cada perfil; **Guardar y conectar** conecta al momento. **Editar** conserva la clave; **×** borra
  (pregunta una vez).
- Estado: **Desconectada**, **Conectando…** (azul), **Conectada a …** (verde) con tu dirección en la VPN, el servidor, si va
  todo el tráfico, el DNS, el último saludo («hace 17 s») y lo enviado y recibido; **el servidor no contesta** (ámbar) si se
  pierde. Si el servidor no responde en 16 s, se apaga y se explica qué revisar.

## Qué hace la VPN

- Con la VPN encendida, todo lo que va a una dirección de AllowedIPs sale **cifrado hacia el servidor** con la dirección del túnel
  como origen: navegador, correo, IA, noticias, `curl`, `ping`… sin que cada aplicación tenga que saber nada.
- **La red de casa sigue directa** (la impresora, el SSH a tus equipos, el router) aunque AllowedIPs sea `0.0.0.0/0`; solo va por
  el túnel si AllowedIPs la nombra con su máscara o más (p. ej. `192.168.1.0/24` para entrar en la red de la oficina). El propio
  servidor de la VPN, la difusión y la multidifusión, siempre directos.
- Con **DNS** en el perfil, las consultas van a ese DNS por el túnel (sin fugas de nombres y con los nombres internos de la red
  remota).
- Si el servidor deja de contestar, el tráfico del túnel **no se escapa por fuera**: se para (estado ámbar) hasta que vuelve o se
  desconecta.
- TCP anuncia y usa un MSS de 1380 por el túnel (MTU 1420, o el `MTU` del perfil), así no hacen falta fragmentos.
- Los perfiles viven en `/etc/vpn_perfiles.conf` (como `/etc/wireguard/*.conf`: con la clave privada).

## Protocolo

WireGuard v1 completo para el lado cliente, escrito para SOMA (`src/net/wg_core.c`, puro):

- Saludo **Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s** con TAI64N (siempre creciente), mac1, clave compartida opcional; respuesta
  comprobada (mac1 y AEAD vacío) antes de aceptar nada.
- Transporte ChaCha20-Poly1305 con contador de 64 bits, relleno a 16, keepalive; **ventana de 1024 contra repeticiones** que solo se
  mueve después de autenticar; encaminamiento por clave (el origen de lo recibido tiene que estar en AllowedIPs).
- Temporizadores: renovar claves a los 120 s, reintentar el saludo cada 5 s, sesión inútil a los 180 s (la anterior sigue valiendo
  para los paquetes en vuelo), keepalive persistente y pasivo (10 s).
- Primitivas nuevas en `src/core/wgcrypto.c`: ChaCha20, Poly1305, AEAD (RFC 8439), BLAKE2s (RFC 7693), HMAC-BLAKE2s y la KDF;
  X25519 ya existía (TLS).
- En la pila: `ip_send` → `vpn_envia` (cifra y manda por UDP); `udp_input` → `vpn_udp_entrada` (descifra al vuelo y mete el paquete
  en `ip_entrada_tunel`, con las mismas comprobaciones que `ip_input`); `udp`/`tcp` calculan la suma con la dirección de origen
  correcta (`vpn_origen`); el hilo de red llama a `vpn_tick` (saludos, keepalive, caducidad). El túnel va en el núcleo: los mensajes
  que se leen son de tamaño fijo (148, 92 o cabecera de 16 + AEAD) y nada se usa antes de autenticar; se ha probado con 200 000
  paquetes de basura bajo ASan.

## Orden `vpn`

`vpn` (estado y perfiles) · `vpn conecta [perfil]` (espera al saludo y dice cómo ha ido) · `vpn desconecta` · `vpn importa
<archivo.conf> [nombre]` · `vpn clave <perfil>` (la pública de SOMA, para el servidor) · `vpn ventana`. El agente no la usa.

## Pruebas

- `tests/test_vpn_371.py` (en `make test`): ChaCha20-Poly1305 y Poly1305 contra OpenSSL, BLAKE2s y HMAC-BLAKE2s contra hashlib;
  `tests/test_vpn_371.c` (67: .conf de proveedor y de router, errores, base64, la decisión de ruta, perfiles, transporte en
  desorden, repetido, manipulado, viejo, caducado, temporizadores, basura); y, si hay wireguard-go y se es root, **contra
  wireguard-go de verdad**: saludo, 3 pings y 3 UDP de ida y vuelta por el túnel, con y sin clave compartida; con la clave
  compartida mala o la del servidor mala, no hay saludo.
- `tests/test_vpnapp_371.c` (en `make test`, 52): la aplicación pintada de verdad con el túnel simulado: pegar, guardar y conectar,
  estados, a mano (clave que se enseña = clave que se guarda), errores, editar, borrar, importar desde el gestor y la orden `vpn`.
- `tests/prueba_vpn_371.py` (QEMU + wireguard-go, root): SOMA arrancado se conecta, hace ping al otro lado, baja por HTTP un archivo
  de 165 KB, resuelve un nombre que solo existe en el DNS del túnel, enseña el estado y la clave y, al desconectar, deja de usar el
  túnel (10 de 10).

## Límites

Solo IPv4 (las direcciones IPv6 del `.conf` se ignoran; un Endpoint IPv6 se rechaza con un aviso). Un servidor por perfil (el primer
`[Peer]`). Sin mensajes cookie (con el servidor bajo carga, el saludo se reintenta a los 5 s). Una VPN a la vez.
