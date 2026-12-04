# Parche 487 · Primeros pasos y consejos en lenguaje de todos

Lo que una persona sin experiencia encontraba raro en el asistente de primeros pasos y en los consejos de la pantalla.

## Qué arregla

| Dónde | Antes | Ahora |
|---|---|---|
| Paso de la IA, botón principal | Decía «Saltar» aunque hubieras escrito la dirección del servidor: si lo pulsabas, **se saltaba la IA** sin probarla | Hace lo que toca en cada momento: **Siguiente** (tras elegir dónde está el modelo) → **Probar** (la dirección) → **Elegir** (el modelo) → **Siguiente** (cuando funciona) o **Saltar** (si no) |
| Paso de la IA, opciones | «LAN · En mi red local · Un servidor llama.cpp»; «La dirección de tu servidor de modelos (llama.cpp u otro compatible con OpenAI)» | «Red · En otro ordenador · De tu casa u oficina»; «La dirección del ordenador que tiene el modelo (te la da quien lo instaló)» |
| Paso de la IA, resultado | «Funciona. Intro para seguir.» y debajo «Funciona (responde en 2029 ms).» | «¡Funciona!» y debajo «Responde en 2029 ms.» |
| Memoria | «Motor de embeddings», «Compatible con /v1/embeddings», resumen «embeddings: Automático» | «Búsqueda por significado», «Su dirección (compatible con OpenAI)», «búsqueda: Automático» |
| Detalles | «UTC (Linux, Mac)», «La voz del orbe (si hay voces en /voces)» | «Hora universal (UTC)», «SOMA lee lo que contesta (si hay voces instaladas)» |
| Zona horaria | «Espana (Madrid)», «Mexico», «Peru»... | «España (Madrid)», «México», «Perú»... (los nombres vienen de `src/core/zona.c`, protegido: las tildes se ponen al mostrarlos) |
| Red | «Cable · IP 10.0.2.15» | «Cable · conectado (10.0.2.15)» |
| Bienvenida | «...volver aquí cuando quieras con la orden primeros_pasos.» | «...con la tecla Windows: escribe «primeros pasos».» |
| Contraseña | «Se puede poner luego: bloqueo contrasena» | «Puedes ponerla más tarde desde aquí mismo» |
| Consejo de los botones de la ventana | Etiqueta «– ? ×» y «? la maximiza»: la fuente no tiene el cuadrado □ | Etiqueta «Botones» y «En el título: – aparta la ventana (sigue en la barra), el cuadrado la maximiza y × la cierra.» (también en el recorrido de 2 minutos) |
| Consejos de la tecla Windows (con el panel del 484) | «se abre Inicio» | «se abre el panel de SOMA... Al cerrarlo, todo vuelve a su sitio.» |

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU: «primeros pasos» en el panel abre el asistente; paso de la IA: clic en «En otro ordenador» → **Probar** → **Elegir** → «¡Funciona!» → **Siguiente** llega a Memoria (antes ese botón se saltaba la IA) | PASS |
| QEMU: Detalles y Listo dicen «España (Madrid)», «Hora universal (UTC)», «búsqueda: Automático», «Cable · conectado (10.0.2.15)» | PASS |
| `tests/test_ayuda_maquina_294.c` (con dos comprobaciones nuevas: con el panel, el consejo habla del panel; sin el cuadrado que la fuente no tiene) y `test_ayuda_294` | PASS (49/49, 59/59) |
| `tests/test_primeros_400..403` (la lógica del asistente) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_487_hz_primeros.py --revertir` y `make`.
