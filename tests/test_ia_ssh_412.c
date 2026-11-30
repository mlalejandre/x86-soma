/* SOMA_412_IA_SSH: la orden que SOMA manda al servidor por SSH y la lectura de lo que contesta (src/agent/ia_ssh.c).
 *   ./test_ia_ssh_412                 pruebas
 *   ./test_ia_ssh_412 --orden N       escribe la orden para N bytes (la ejecuta de verdad tests/test_ia_ssh_412.py)
 *   ./test_ia_ssh_412 --lee           lee la salida del servidor por la entrada y escribe "ok clave servicio nohup linger" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ia_ssh.h"

static int fallos, n;
#define CK(c) do { n++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--orden")) {
        char o[IA_SSH_ORDEN_MAX]; if (ia_ssh_orden(o, sizeof o, (uint32_t)strtoul(argv[2], 0, 10)) < 0) return 1;
        fputs(o, stdout); return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--lee")) {
        static char b[16384]; size_t k = fread(b, 1, sizeof b - 1, stdin); b[k] = 0;
        struct ia_ssh_res r; int ok = ia_ssh_lee(b, &r);
        printf("%d %s %d %d %d\n", ok, r.clave[0] ? r.clave : "-", r.servicio, r.nohup, r.linger); return 0;
    }
    char o[IA_SSH_ORDEN_MAX];
    /* la orden: cabe en ssht_req.exec con cualquier tamano razonable, va entera entre comillas simples y lee exactamente N bytes */
    for (uint32_t t = 1; t <= 99999999u; t = t * 10u + 7u) {
        int k = ia_ssh_orden(o, sizeof o, t);
        CK(k > 0 && k < (int)IA_SSH_ORDEN_MAX && (size_t)k == strlen(o));
        char num[32]; snprintf(num, sizeof num, "head -c %u ", t); CK(strstr(o, num) != 0);
        snprintf(num, sizeof num, "= %u ]", t); CK(strstr(o, num) != 0);
        int comillas = 0; for (const char *p = o; *p; p++) comillas += *p == '\'';
        CK(comillas == 2 && !strncmp(o, "sh -c '", 7) && o[k - 1] == '\'');
    }
    CK(ia_ssh_orden(o, 100, 31000) < 0);                                     /* no cabe: lo dice */
    CK(strstr(o, "pkill -f \"[s]oma") == 0);                                 /* el patron suelto se mataba a si mismo */
    ia_ssh_orden(o, sizeof o, 31000);
    CK(strstr(o, "^[^ ]*python[0-9.]* [^ ]*soma_lanzador[.]py") != 0);
    CK(strstr(o, "--actualizar-servicio") != 0 && strstr(o, "SOMA_CLAVE=") != 0);
    /* leer lo que contesta */
    struct ia_ssh_res r;
    CK(ia_ssh_lee("SOMA_SUBIDO\nSOMA_SERVICIO\nSOMA_LINGER\nSOMA_CLAVE=abcdefghjkmnpqrs\n", &r) == 1);
    CK(r.subido && r.servicio && !r.nohup && r.linger && !strcmp(r.clave, "abcdefghjkmnpqrs"));
    CK(ia_ssh_lee("motd del servidor\r\nSOMA_SUBIDO\r\nSOMA_NOHUP\r\nSOMA_CLAVE=23456789abcdefgh\r\n", &r) == 1 && r.nohup && !strcmp(r.clave, "23456789abcdefgh"));
    CK(ia_ssh_lee("SOMA_SUBIDO\nSOMA_CLAVE=\n", &r) == 0 && !r.clave[0]);                 /* sin clave */
    CK(ia_ssh_lee("SOMA_SUBIDO\nSOMA_CLAVE=Con Mayus1\n", &r) == 0 && !r.clave[0]);       /* caracteres que no da el lanzador */
    CK(ia_ssh_lee("SOMA_SUBIDO\nSOMA_CLAVE=abc\n", &r) == 0);                             /* corta */
    CK(ia_ssh_lee("SOMA_CLAVE=abcdefghjkmnpqrs\n", &r) == 0);                             /* sin subir no vale */
    CK(ia_ssh_lee("SOMA_SIN_PYTHON\n", &r) == 0 && r.sin_python);
    CK(ia_ssh_lee("", &r) == 0 && ia_ssh_lee(0, &r) == 0);
    /* mensajes: caben en Ajustes (220) y dicen lo importante */
    char m[400];
    static const char *const sal[] = { "SOMA_SUBIDO\nSOMA_SERVICIO\nSOMA_LINGER\nSOMA_CLAVE=abcdefghjkmnpqrs\n",
                                       "SOMA_SUBIDO\nSOMA_SERVICIO\nSOMA_CLAVE=abcdefghjkmnpqrs\n",
                                       "SOMA_SUBIDO\nSOMA_NOHUP\nSOMA_CLAVE=abcdefghjkmnpqrs\n",
                                       "SOMA_SUBIDO\nSOMA_CLAVE=\n", "SOMA_SUBIDA_MAL\n", "SOMA_SIN_PYTHON\n" };
    static const char *const esp[] = { "instalado como servicio", "enable-linger", "nohup", "no dio su clave", "No se pudo subir", "python3" };
    for (unsigned i = 0; i < sizeof sal / sizeof sal[0]; i++)
        for (int resp = 0; resp < 2; resp++) {
            ia_ssh_lee(sal[i], &r); ia_ssh_mensaje(&r, "192.168.1.200", resp, m, sizeof m);
            CK(strstr(m, esp[i]) != 0); CK(strlen(m) < 220);
            if (!strstr(m, esp[i]) || strlen(m) >= 220) fprintf(stderr, "  %u/%d (%zu): %s\n", i, resp, strlen(m), m);
        }
    ia_ssh_lee(sal[0], &r); ia_ssh_mensaje(&r, "192.168.1.200", 0, m, sizeof m); CK(strstr(m, "cortafuegos") != 0);
    char corto[20]; ia_ssh_mensaje(&r, "192.168.1.200", 1, corto, sizeof corto); CK(strlen(corto) == 19);
    printf("[ia_ssh_412] %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
