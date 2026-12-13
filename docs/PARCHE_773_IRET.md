# Parche 773: una vuelta a ring 3 que falla ya no detiene el sistema

Marca: `SOMA_773_IRET`. Por la issue #1 (un equipo real, hace unos días): al arrancar, en la etapa 13/13 (escritorio),
«KERNEL PANIC: [Vector 13] General Protection Fault, código 0x18», RIP `0x10035B`, hilo 20 «svc».

## Qué era

`0x10035B` es el `iretq` del final de `isr_common_stub` (boot.s): la vuelta de una interrupción. El hilo «svc» es el de un servicio
aislado en ring 3 (sandbox.c), y los registros del informe son de ese proceso (direcciones `0x80...`, su ventana de memoria). La CPU
se negó a volver a ring 3 porque el segmento de pila del marco no valía (el código 0x18 es el selector de datos de usuario). Un
fallo así lo podía arreglar el proceso, no el sistema: se trataba como un fallo del núcleo y se detenía todo.

Se ha reproducido en QEMU exactamente igual (mismo vector, mismo código, mismo RIP): con gdb, parando en ese `iretq` cuando vuelve a
ring 3 y poniendo 0x18 en el SS del marco.

## Lo que cambia

- Si ese `iretq` falla con #GP, #NP o #SS y volvía a un proceso de usuario, se termina ese proceso (como cualquier otro fallo suyo:
  «[USER] proceso terminado por excepción de CPU») y el sistema sigue. Si el servicio era necesario, el que lo pidió recibe un
  error y lo puede volver a pedir.
- Antes, se escribe el marco que falló («[IRET] la vuelta de una interrupción falló: ... CS ... RFLAGS ... RSP ... SS ...»), también
  si acaba en pánico, para saber la próxima vez qué valor traía.

No se sabe aún por qué el marco traía un SS malo en ese equipo; con esto deja de tumbar el sistema y, si vuelve a pasar, el
INFORME.TXT dirá qué había. Si el usuario de la issue puede mandar el INFORME.TXT de su pendrive, se puede ir a la causa.

## Cómo está hecho

- `boot.s`: la etiqueta `isr_vuelta_iretq` en ese `iretq`.
- `idt.c`: antes del resto de fallos de ring 0, si `tf->rip` es esa etiqueta, se lee el marco en `tf->rsp` y, si su CS es de
  ring 3, `smp_user_fault` (un hilo de usuario de otro núcleo) o `usermode_on_fault` (el proceso de este). `usermode.c`
  (protegido) no se toca.

## Pruebas

- `tests/test_iret_773.py` (en `make test`).
- `tests/prueba_iret_773.py` (a mano, QEMU y gdb): provoca el fallo con `exec /bin/sysfuzz.elf` en marcha y comprueba que se
  cuenta el marco, se termina el proceso y el sistema sigue. Sin el parche, la misma prueba da el pánico de la issue.
