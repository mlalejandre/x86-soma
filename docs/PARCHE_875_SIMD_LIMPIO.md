# Parche 875 — Los hilos de cálculo empiezan con los registros SIMD limpios

<!-- SOMA_875_SIMD_LIMPIO -->

Un núcleo secundario ejecuta, uno tras otro, hilos de cálculo de procesos distintos (la IA, el vídeo, la voz, los emuladores) y,
desde el 871, los hilos principales con núcleo propio. Al empezar cada hilo, `smp_user_job` hacía `fninit`, cargaba MXCSR y, solo
si el procesador tenía AVX2, `vzeroall`. **Sin AVX2, los registros xmm0–xmm15 quedaban como los dejó el hilo anterior**, y ese
hilo podía ser de otro proceso: unos datos que un proceso no debe ver.

## La prueba lo vio

`sbx test` tiene una operación nueva del servicio hostil (`SBX_EVIL_XMM_RESTOS`): un hilo llena xmm0–xmm15 con un patrón y
termina, y otro hilo, en el mismo núcleo, copia sus registros sin tocarlos antes. Con QEMU y su CPU por defecto (sin AVX2), antes
del parche los **16 de 16** registros traían el patrón. Ahora, 0.

## El arreglo

Cada hilo empieza con el estado SIMD inicial entero, cargado desde una imagen limpia (`smp_simd_inicial`): FCW 0x037F, MXCSR
0x1F80, los registros a cero y la cabecera XSAVE a cero.
- Con XSAVE, `xrstor` con los componentes de XCR0: deja cada uno en su estado inicial, la mitad alta de los ymm incluida.
- Sin XSAVE, `fxrstor`: x87, MMX y xmm a cero.

El núcleo 0 ya lo hacía bien: cada proceso guarda y recupera su propio estado al cambiar de hilo (`arch_thread_switch`) y empieza
con una imagen limpia.

## Pruebas

- `sbx test` (`tools/sbx_check.py`, en `make ci-nucleo` y en GitHub): «un hilo de cálculo no ve lo que el anterior dejó en sus
  registros SIMD», con la CPU por defecto (`fxrstor`/`xrstor` sin AVX) y con `--cpu max` (`xrstor` con AVX2).
- `tests/prueba_ia_329.py` (llama.cpp calcula con AVX2 en los hilos): 14 de 14, con los mismos números.
- `make test`, `make ci-nucleo` y `github_check.py`.
