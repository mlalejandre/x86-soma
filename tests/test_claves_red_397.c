/* SOMA_397_CLAVES_RED: las claves de SSH y de la VPN son secretos (el agente no las lee ni las cambia y van en el llavero) y el agente
 * no puede cambiar en el VFS las autoridades TLS de confianza, las huellas SSH conocidas ni sus propios destinos de red.
 * Compila src/core/llavero.c con LLV_HOST_TEST (como tests/test_llavero_395.c). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "agent_lectura.h"
#include "llavero.h"
int (*vfs_llv_ruta)(const char *name); int (*vfs_llv_lee)(const uint8_t *in, uint32_t n, uint8_t *out);
int (*vfs_llv_escribe)(const uint8_t *in, uint32_t n, uint8_t *out);

int main(void)
{
    /* el agente no puede leerlas (con cualquier forma de escribir la ruta) */
    static const char *const sec[] = { "/etc/ssh_clave_soma", "etc/ssh_clave_soma", "//etc/./ssh_clave_soma", "/tmp/../etc/ssh_clave_soma",
                                       "/etc/vpn_perfiles.conf", "etc/vpn_perfiles.conf", "/etc//vpn_perfiles.conf", 0 };
    for (int i = 0; sec[i]; i++) { CHECK(agent_nombre_secreto(sec[i])); CHECK(agent_no_modifica(sec[i])); CHECK(llv_ruta_cifrada(sec[i])); }
    /* ni cambiarlas en el VFS, aunque si leerlas */
    static const char *const fijo[] = { "/etc/tls_confianza.pem", "etc/tls_confianza.pem", "/etc/./tls_confianza.pem", "/etc/ssh_conocidos",
                                        "//etc/ssh_conocidos", "/etc/agente_red.conf", "/usuario/../etc/agente_red.conf", "/etc/bloqueo.conf", 0 };
    for (int i = 0; fijo[i]; i++) { CHECK(agent_no_modifica(fijo[i])); CHECK(!agent_nombre_secreto(fijo[i])); CHECK(!llv_ruta_cifrada(fijo[i])); }
    /* lo de antes sigue igual */
    CHECK(agent_nombre_secreto("/etc/llm.conf")); CHECK(llv_ruta_cifrada("/etc/llm.conf")); CHECK(llv_ruta_cifrada("/etc/correo.conf"));
    CHECK(agent_nombre_secreto("/etc/wifi.conf")); CHECK(!llv_ruta_cifrada("/etc/wifi.conf"));
    CHECK(!llv_ruta_cifrada(LLV_CLAVE_ARCHIVO));
    /* y lo que no es secreto ni esta fijado */
    static const char *const libre[] = { "/etc/ssh_equipos.conf", "/etc/ui.conf", "/usuario/ssh_clave_soma", "/etc/ssh_clave_soma.bak",
                                         "/etc/vpn_perfiles.conf2", "/etc/tls_confianza.pem.txt", "/workspace/agente_red.conf", 0 };
    for (int i = 0; libre[i]; i++) { CHECK(!agent_nombre_secreto(libre[i])); CHECK(!agent_no_modifica(libre[i])); CHECK(!llv_ruta_cifrada(libre[i])); }
    TEST_MAIN_END("claves_red_397");
}
