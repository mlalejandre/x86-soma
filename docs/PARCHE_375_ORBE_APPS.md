# Parche 375: el orbe abre (y cierra) las aplicaciones nuevas

El modelo del LCM que traduce las frases a órdenes se entrenó antes de la Calculadora, la VPN, el terminal SSH, la Mega Drive, la
hoja de cálculo, el procesador de textos y las noticias: «abre la calculadora» no llegaba a ninguna orden. Ahora una regla propia
(`lcm_app_nueva`, en `src/agent/lcm_soma.inc`, paso 4c, antes del modelo) las reconoce:

| Frase                                                        | Orden                 |
|--------------------------------------------------------------|-----------------------|
| «abre la calculadora», «¿me abres la calculadora?», «quiero usar la calculadora» | `calculadora` |
| «abre la VPN» · «conecta / activa la VPN» · «desconecta / apaga la VPN»          | `vpn ventana` · `vpn conecta` · `vpn desconecta` |
| «abre el terminal SSH», «abre ssh»                           | `ssh ventana`         |
| «abre la Mega Drive», «quiero jugar a la Mega Drive», «abre el emulador de la Sega» | `megadrive ventana` |
| «abre la hoja de cálculo», «abre excel»                      | `hoja ventana`        |
| «abre el procesador de textos», «abre el word»               | `textos ventana`      |
| «pon / abre las noticias»                                    | `noticias`            |
| «cierra la calculadora / la Mega Drive / la hoja / el procesador / la VPN» | `cerrar …`  |

Solo se aceptan frases cortas en las que **todas** las palabras son de abrir, conectar o cerrar, relleno («la», «app», «me»,
«puedes»…) o el nombre de la aplicación. Lo demás sigue su camino de siempre: «crea una calculadora», «programa una calculadora»,
«¿qué es una VPN?», «hazme una hoja de cálculo con mis gastos», «abre el procesador de textos y escribe una carta», «calcula 2+2».

Además:
- `cerrar` conoce las ventanas nuevas («cierra la calculadora», «cierra el word», «cierra la agenda» → Calendario…) y el modelo
  del LCM las acepta como nombre de aplicación.
- Conectar la VPN desde el orbe dice cómo ha ido (conectada, «no hay perfiles…», el error del túnel) en vez de «Hecho.».
- Frases sin concordancia de género: antes «Listo, la calculadora abierto», «Calculadora, cerrado».

Prueba nueva `test_lcm_375` (56 comprobaciones: 27 frases que abren o cierran, 23 que no, y el camino entero del orbe).
Comprobado en QEMU: «abre la calculadora», «conecta la vpn», «abre la hoja de cálculo», «cierra la calculadora» y «abre el
procesador de textos» desde el agente.
