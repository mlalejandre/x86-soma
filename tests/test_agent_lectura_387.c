/* SOMA_387_LECTURA: lo que un agente no puede leer (src/agent/agent_lectura.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "agent_lectura.h"

int main(void)
{
    /* secretos de siempre */
    CHECK(agent_nombre_secreto("/etc/wifi.conf"));
    CHECK(agent_nombre_secreto("/etc/history.txt"));
    CHECK(agent_nombre_secreto("/etc/llm.conf"));
    CHECK(agent_nombre_secreto("/etc/secreto/youtube.conf"));
    CHECK(agent_nombre_secreto("/etc/secreto/a/b/c.txt"));
    /* nuevo: la cuenta de correo (contrasena en base64) */
    CHECK(agent_nombre_secreto("/etc/correo.conf"));
    /* lo que se saltaba el filtro: sin barra inicial (el VFS encuentra el archivo igual) y rutas con // . .. */
    CHECK(agent_nombre_secreto("etc/secreto/youtube.conf"));
    CHECK(agent_nombre_secreto("etc/correo.conf"));
    CHECK(agent_nombre_secreto("etc/wifi.conf"));
    CHECK(agent_nombre_secreto("//etc//wifi.conf"));
    CHECK(agent_nombre_secreto("/etc/./llm.conf"));
    CHECK(agent_nombre_secreto("/tmp/../etc/correo.conf"));
    CHECK(agent_nombre_secreto("/etc/secreto"));
    /* una ruta que no se puede normalizar (demasiado larga) se trata como secreta */
    {
        char largo[600]; memset(largo, 'a', sizeof largo - 1); largo[0] = '/'; largo[sizeof largo - 1] = 0;
        CHECK(agent_nombre_secreto(largo));
    }
    /* lo que se puede leer */
    CHECK(!agent_nombre_secreto("/etc/ui.conf"));
    CHECK(!agent_nombre_secreto("/etc/correo.conf.bak"));
    CHECK(!agent_nombre_secreto("/etc/secretos.txt"));
    CHECK(!agent_nombre_secreto("/usuario/Documentos/wifi.conf"));
    CHECK(!agent_nombre_secreto("/workspace/etc/wifi.conf"));
    CHECK(!agent_nombre_secreto("/correo/c1.txt"));
    CHECK(!agent_nombre_secreto(""));
    CHECK(!agent_nombre_secreto(0));

    /* ordenes de disco en crudo */
    CHECK(agent_orden_disco_cruda("blk", "read vda 0"));
    CHECK(agent_orden_disco_cruda("blk", "  read vda 4096"));
    CHECK(agent_orden_disco_cruda("blk", "readx vda 0"));            /* cmd_blk compara solo las 4 primeras letras */
    CHECK(agent_orden_disco_cruda("blk", "copy vda 0 usb0 0 8"));
    CHECK(agent_orden_disco_cruda("blk", "test"));
    CHECK(agent_orden_disco_cruda("ahci", "read 0"));
    CHECK(agent_orden_disco_cruda("ahci", "test"));
    CHECK(agent_orden_disco_cruda("nvme", "read 2048"));
    CHECK(agent_orden_disco_cruda("nvme", "test"));
    CHECK(agent_orden_disco_cruda("fat", "ls usb0"));
    CHECK(agent_orden_disco_cruda("fat", "cat usb0 /INFORME.TXT"));
    CHECK(agent_orden_disco_cruda("fat", "get usb0 /x /tmp/x"));
    CHECK(agent_orden_disco_cruda("fat", "\tcat usb0 /x"));
    /* sin suborden: la lista de discos y su estado */
    CHECK(!agent_orden_disco_cruda("blk", ""));
    CHECK(!agent_orden_disco_cruda("blk", "   "));
    CHECK(!agent_orden_disco_cruda("blk", 0));
    CHECK(!agent_orden_disco_cruda("ahci", ""));
    CHECK(!agent_orden_disco_cruda("nvme", 0));
    CHECK(!agent_orden_disco_cruda("fat", ""));
    /* otras ordenes y subordenes que no tocan el disco en crudo */
    CHECK(!agent_orden_disco_cruda("blk", "lista"));
    CHECK(!agent_orden_disco_cruda("ahci", "info"));
    CHECK(!agent_orden_disco_cruda("cat", "read"));
    CHECK(!agent_orden_disco_cruda("usb", "msc"));
    CHECK(!agent_orden_disco_cruda("blkx", "read vda 0"));
    CHECK(!agent_orden_disco_cruda(0, "read"));

    /* SOMA_394_BLOQUEO: lo que un agente no puede escribir ni borrar */
    CHECK(agent_no_modifica("/etc/secreto/sesion.conf"));
    CHECK(agent_no_modifica("etc/secreto/sesion.conf"));
    CHECK(agent_no_modifica("/etc/llm.conf"));
    CHECK(agent_no_modifica("/etc/wifi.conf"));
    CHECK(agent_no_modifica("/etc/bloqueo.conf"));
    CHECK(agent_no_modifica("/etc//bloqueo.conf"));
    CHECK(!agent_no_modifica("/workspace/bloqueo.conf"));
    CHECK(!agent_no_modifica("/etc/ui.conf"));
    CHECK(!agent_no_modifica(0));
    TEST_MAIN_END("agent_lectura_387");
}
