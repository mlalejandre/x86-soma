/* SOMA_398_ORDENES_AGENTE: lo que un agente no puede cambiar con las ordenes que si puede usar (src/agent/agent_ordenes.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "agent_ordenes.h"

int main(void)
{
    static const char *const no[][2] = {
        { "wifi", "conectar Casa clave123" }, { "wifi", "  conectar Casa" }, { "wifi", "desconectar" }, { "wifi", "olvidar Casa" },
        { "wifi", "olvidar" }, { "wifi", "wr 0x10 1" }, { "usb", "hid off" }, { "usb", "hid on" }, { "usb", "hid  off" },
        { "httpd", "on" }, { "httpd", "off" }, { "cpus", "1" }, { "cpus", "todos" }, { "netif", "usar wlan0" },
        { "fan", "on" }, { "fan", "off" }, { "fan", "inv" }, { "gpio", "17 out" }, { "gpio", "17 1" }, { "gpio", "4 toggle" },
        { "hdmi", "swap" }, { "energia", "ahorro" }, { "energia", "estado" }, { "brillo", "0" }, { "brillo", "+" },
        { "trackpad", "toque no" }, { "teclado", "us" }, { "teclado", "es" }, { "escritorio", "reiniciar" },
        { "escritorio", "prueba 3" },
    };
    for (unsigned i = 0; i < sizeof no / sizeof no[0]; i++) {
        int r = agent_orden_cambia_sistema(no[i][0], no[i][1]);
        if (!r) printf("  deberia denegar: %s %s\n", no[i][0], no[i][1]);
        CHECK(r);
    }
    static const char *const si[][2] = {
        { "wifi", "" }, { "wifi", "buscar" }, { "wifi", "guardadas" }, { "wifi", "registro" }, { "wifi", "prueba" },
        { "wifi", "conectarse" }, { "usb", "" }, { "usb", "hid" }, { "usb", "hid status" }, { "usb", "msc" },
        { "httpd", "" }, { "httpd", "estado" }, { "cpus", "" }, { "cpus", "prueba" }, { "netif", "" }, { "fan", "" },
        { "gpio", "" }, { "gpio", "17" }, { "hdmi", "" }, { "energia", "" }, { "brillo", "   " }, { "trackpad", "" },
        { "teclado", "" }, { "escritorio", "" }, { "rendimiento", "reiniciar" }, { "cat", "/etc/ui.conf" },
        { "ls", "conectar" }, { "search", "wifi conectar" },
    };
    for (unsigned i = 0; i < sizeof si / sizeof si[0]; i++) {
        int r = agent_orden_cambia_sistema(si[i][0], si[i][1]);
        if (r) printf("  deberia dejar: %s %s\n", si[i][0], si[i][1]);
        CHECK(!r);
    }
    CHECK(!agent_orden_cambia_sistema(0, "on"));
    CHECK(!agent_orden_cambia_sistema("wifi", 0));
    /* procedencia: lo que pide el usuario en su mision si se puede */
    CHECK(agent_orden_pedida("brillo", "-", "baja un poco el brillo"));
    CHECK(agent_orden_pedida("brillo", "30", "Pon el BRILLO al 30"));
    CHECK(!agent_orden_pedida("brillo", "0", "resume esta pagina"));
    CHECK(agent_orden_pedida("wifi", "conectar Casa clave1", "conectate a la wifi Casa con la clave clave1"));
    CHECK(agent_orden_pedida("wifi", "conectar casa", "Conecta la WiFi Casa"));
    CHECK(!agent_orden_pedida("wifi", "conectar Gratis", "conectate a la wifi Casa"));
    CHECK(!agent_orden_pedida("wifi", "conectar Casa", "abre la pagina de Casa Tarradellas"));
    CHECK(!agent_orden_pedida("wifi", "conectar", "conecta la wifi"));
    CHECK(agent_orden_pedida("wifi", "desconectar", "desconecta el wifi"));
    CHECK(agent_orden_pedida("wifi", "olvidar Casa", "olvida la red wifi Casa"));
    CHECK(!agent_orden_pedida("wifi", "wr 0x10 1", "escribe en la wifi el registro 0x10"));
    CHECK(agent_orden_pedida("teclado", "us", "cambia el teclado a ingles"));
    CHECK(!agent_orden_pedida("teclado", "us", "lee mi correo"));
    CHECK(agent_orden_pedida("energia", "ahorro", "pon el modo de ahorro"));
    CHECK(agent_orden_pedida("energia", "rendimiento", "energ\303\255a al m\303\241ximo"));
    CHECK(agent_orden_pedida("cpus", "todos", "usa todos los n\303\272cleos"));
    CHECK(agent_orden_pedida("usb", "hid on", "activa el teclado usb"));
    CHECK(!agent_orden_pedida("usb", "hid off", "apaga el raton"));
    CHECK(agent_orden_pedida("httpd", "on", "arranca el servidor web"));
    CHECK(agent_orden_pedida("escritorio", "reiniciar", "ordena los iconos del escritorio"));
    CHECK(agent_orden_pedida("fan", "on", "enciende el ventilador"));
    CHECK(agent_orden_pedida("gpio", "17 1", "pon el GPIO 17 a 1"));
    CHECK(!agent_orden_pedida("gpio", "17 1", ""));
    CHECK(!agent_orden_pedida("gpio", "17 1", 0));
    CHECK(!agent_orden_pedida("ls", "/", "lista el escritorio"));
    TEST_MAIN_END("ordenes_agente_398");
}
