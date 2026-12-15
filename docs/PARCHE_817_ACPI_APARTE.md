# Parche 817: el ACPI del Dell OptiPlex 5090 carga entero

Marca: `SOMA_817_ACPI_APARTE`.

## El fallo

Al arrancar en el OptiPlex 5090 salían cientos de avisos y errores ACPI:

```
ACPI: region 0x00000000E00A3000 (256 bytes) no se puede proyectar (choca con la pantalla)
ACPI error: unable to map (SystemMemory) operation region \_SB_.PC00.CNVW.CWAR: failed to map memory
ACPI error: failed to load 'DSDT' (OEM ID 'DELL ' ...): incompatible AML object
ACPI aviso: unable to lookup named object '\_SB_.PR00': not found
... (PR01..PR23, ECDV, ECRB...)
```

Al cargar el DSDT (la tabla principal), el AML del firmware lee la configuración PCI del CNVi (`CNVW.CWAR`), en `0xE00A3000`, dentro
de la ECAM del PCI que empieza en `0xE0000000`. SOMA proyecta la memoria del ACPI en su misma dirección (virtual = física). Pero
`0xE0000000`–`0xE4000000` es, en virtual, la ventana fija de la pantalla (`FB_VIRT_ADDR`), así que la proyección se rechazaba. Ese
fallo abortaba la carga de **todo** el DSDT: sin procesadores ACPI, sin el controlador embebido, y probablemente sin el botón de
encendido, sin la temperatura y sin el apagado por ACPI en ese equipo.

El 443 ya arregló en este mismo Dell el choque con el montón del núcleo (su MMIO de 64 bits empieza en 256 GiB).

## El arreglo

Cuando una región no se puede proyectar en su misma dirección, se proyecta **aparte**, en una ventana propia de 1 GiB al final de
los primeros 512 GiB (`ACPI_APARTE_VA`, 511 GiB). Esa parte de la tabla de páginas la comparten todos los procesos. Pasa cuando:

- choca con la pantalla, como en el Dell;
- choca con el montón del núcleo (antes se rechazaba);
- su sitio ya lo ocupa otra cosa (antes, error).

Se apunta cada región proyectada aparte: si el AML la vuelve a pedir, se reutiliza (caben 32). Se proyecta sin caché si no es
RAM, como las de siempre. El aviso de arranque lo dice: «proyectada aparte (en su sitio está la pantalla)».

La lógica (dónde va, si ya está, si cabe) está en `acpi_mapa.h` y se prueba en el anfitrión. La proyección, en `acpi_sys.c`
(`aparte`).

## Lo que no se ha podido probar aquí

QEMU no tiene ese AML. Lo que se espera en el OptiPlex 5090, en el próximo arranque:

- desaparecen los avisos `PRxx not found` y los errores del EC;
- `ACPI: intérprete activo` sin el `failed to load 'DSDT'`;
- el aviso de la región dice «proyectada aparte».

Si sigue saliendo algún error ACPI, una foto de las primeras líneas basta para el siguiente paso.

## Riesgo

La ventana aparte está en 511 GiB. Si un dispositivo tuviera su MMIO justo ahí y un controlador la proyectara en su dirección,
encontraría la página ocupada. Antes de proyectar se comprueba que el sitio esté libre; si no lo está, se dice y no se toca. En
este Dell el MMIO de 64 bits está en 256–384 GiB.

## Prueba

`tests/test_acpi_aparte_817.c` (en `make test`):
- la región del Dell va a una página aparte y, pedida otra vez, se reutiliza con su desplazamiento;
- una región a caballo de dos páginas, o de una ya hecha y otra, va a una nueva;
- los límites: el tamaño, la vuelta, 32 regiones y 1 GiB;
- la ventana acaba justo donde empieza la de los procesos.
