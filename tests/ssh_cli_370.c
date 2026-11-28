/* SOMA_370_SSH: el cliente SSH de SOMA (src/net/ssh_proto.c) en el anfitrion, con sockets de verdad (lo usa tests/test_ssh_370.py).
 *   ssh_cli HOST PUERTO USUARIO CLAVE|- SEMILLA_HEX|- [ORDEN]      sin ORDEN: terminal; manda lo que llega por stdin y saca la salida
 * Escribe en stderr: HUELLA <tipo> <huella>, CIFRADO gcm|ctr, ESTRICTO 0|1, ENTRA ok|pide|fallo, SALIDA <n>. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "ssh_proto.h"

void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static int fd = -1;
static int tx(void *c, const uint8_t *d, uint32_t n) { (void)c; while (n) { ssize_t k = send(fd, d, n, MSG_NOSIGNAL); if (k <= 0) return -1; d += k; n -= (uint32_t)k; } return 0; }
static int rx(void *c, uint8_t *d, uint32_t max, uint32_t ms) { (void)c; struct pollfd p = { fd, POLLIN, 0 }; int r = poll(&p, 1, (int)ms); if (r == 0) return 0; if (r < 0) return -2; ssize_t k = recv(fd, d, max, 0); return k > 0 ? (int)k : k == 0 ? -1 : -2; }
static uint64_t ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }
static void azar(uint8_t *d, size_t n) { FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(d, 1, n, f) != n) abort(); fclose(f); }
static void hx(const char *s, uint8_t *o) { for (int i = 0; i < 32; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } }

int main(int argc, char **argv)
{
    if (argc < 6) { fprintf(stderr, "uso\n"); return 2; }
    fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { 0 }; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)atoi(argv[2])); inet_pton(AF_INET, argv[1], &a.sin_addr);
    if (connect(fd, (struct sockaddr *)&a, sizeof a)) { perror("connect"); return 2; }
    static struct ssh s; struct ssh_io io = { 0, tx, rx, ahora, azar };
    if (ssh_conecta(&s, &io, 10000)) { fprintf(stderr, "ERROR %s\n", s.err); return 3; }
    fprintf(stderr, "HUELLA %s %s\nCIFRADO %s\nESTRICTO %d\nVERSION %s\n", s.hk_tipo, s.huella, s.gcm ? "gcm" : "ctr", s.estricto, s.v_s);
    uint8_t sem[32]; int hay_sem = strcmp(argv[5], "-") != 0; if (hay_sem) hx(argv[5], sem);
    const char *clave = strcmp(argv[4], "-") ? argv[4] : 0;
    int r = ssh_entra(&s, argv[3], hay_sem ? sem : 0, 0, 10000);
    if (r == SSH_AUTH_PIDE_CLAVE) { fprintf(stderr, "ENTRA pide\n"); if (!clave) return 4; r = ssh_entra(&s, argv[3], 0, clave, 10000); }
    if (r != SSH_AUTH_OK) { fprintf(stderr, "ENTRA fallo %s\n", s.err); return 4; }
    fprintf(stderr, "ENTRA ok\n");
    if (s.banner) fprintf(stderr, "BANNER %s\n", s.banner);
    const char *orden = argc > 6 ? argv[6] : 0;
    if (ssh_sesion(&s, "xterm-256color", orden ? 0 : 100, 30, orden, 10000)) { fprintf(stderr, "SESION %s\n", s.err); return 5; }
    uint8_t buf[70000];
    int stdin_abierto = !orden;
    if (!orden) fcntl(0, F_SETFL, O_NONBLOCK);
    uint64_t t0 = ahora(); int tam_hecho = 0;
    for (;;) {
        if (stdin_abierto) { uint8_t b[4096]; ssize_t k = read(0, b, sizeof b); if (k > 0) { uint32_t off = 0; while (off < (uint32_t)k) { int e = ssh_envia(&s, b + off, (uint32_t)k - off, 1000); if (e < 0) return 6; off += (uint32_t)e; if (!e) { int g = ssh_lee(&s, buf, sizeof buf, 50); if (g > 0) fwrite(buf, 1, (size_t)g, stdout); } } } else if (k == 0) stdin_abierto = 0; }
        if (!orden && !tam_hecho && ahora() - t0 > 300) { ssh_tamano(&s, 132, 40); tam_hecho = 1; }
        int g = ssh_lee(&s, buf, sizeof buf, 50);
        if (g > 0) { fwrite(buf, 1, (size_t)g, stdout); fflush(stdout); }
        else if (g == -1) break;
        else if (g == -2) { fprintf(stderr, "LEE %s\n", s.err); return 7; }
        if (ahora() - t0 > 60000) { fprintf(stderr, "PLAZO\n"); return 8; }
    }
    fprintf(stderr, "SALIDA %d\nBYTES %llu\n", s.salida, (unsigned long long)s.bytes_rx);
    ssh_cierra(&s); ssh_libera(&s); close(fd);
    return 0;
}
