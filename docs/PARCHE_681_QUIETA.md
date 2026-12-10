# Parche 681 — La Terminal en reposo casi no gasta procesador

<!-- SOMA_681_QUIETA -->

Medido en QEMU con `escritorio latencia` (cuántas veces se recompone el escritorio entero y cuánto tarda), con una Terminal abierta
y sin tocar nada:

| | Antes | Ahora |
|---|---|---|
| Recomposiciones enteras por minuto en reposo | ~160 (cada una ~13-20 ms) | 15 (una cada 4 s) |
| Procesador del escritorio en reposo | ~3,5 % | ~0,5 % |

**1. El cursor deja de parpadear tras 10 s sin teclear** (se queda fijo, como en GNOME Terminal). Cada parpadeo cambiaba la
«versión» de la Terminal (547) y el escritorio se recomponía entero dos veces por segundo, para siempre. Al pulsar cualquier tecla
vuelve a parpadear (`term_cursor_vivo`). Y **sin foco no parpadea** (`term_ui_foco`): con otra ventana delante el cursor ni se
dibuja, pero hacía repintar igual.

**2. El latido de seguridad, más espaciado en reposo** (`gui_latido.c`). Con todo quieto, el latido solo repinta la barra
(545), pero cada segundo hacía uno completo «por si acaso». Ahora es cada segundo mientras algo cambia y cada 4 s cuando nada
ha cambiado en 10 s. Lo que avisa de sus cambios (la Terminal y todas las aplicaciones con versión) se sigue viendo al momento.

Para un portátil, la Terminal abierta y quieta ya no impide al procesador descansar.
