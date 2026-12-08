/* SOMA_613_SMB: cliente de prueba (anfitrion) del src/net/smb2_proto.c real, por sockets de verdad.
 *   smb_cli_613 PUERTO USUARIO CLAVE RECURSO ORDEN [args]
 *   ordenes: lista <carpeta> | lee <archivo> | escribe <archivo> <texto> | md   (md: vectores de MD4/MD5/HMAC-MD5 y NTLMv2) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include "smb2_proto.h"
#include "smb_md.h"
static int g_fd;
static int tx(void *c, const uint8_t *d, uint32_t n) { (void)c; while (n) { ssize_t k = send(g_fd, d, n, 0); if (k <= 0) return -1; d += k; n -= (uint32_t)k; } return 0; }
static int rx(void *c, uint8_t *d, uint32_t max, uint32_t ms) { (void)c; struct timeval t = { ms / 1000, (ms % 1000) * 1000 }; setsockopt(g_fd, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); ssize_t k = recv(g_fd, d, max, 0); return k < 0 ? 0 : k == 0 ? -1 : (int)k; }
static void azar(uint8_t *o, uint32_t n) { for (uint32_t i = 0; i < n; i++) o[i] = (uint8_t)rand(); }
static uint64_t ahora(void) { return ((uint64_t)time(0) + 11644473600ULL) * 10000000ULL; }
static void hex(const uint8_t *b, int n) { for (int i = 0; i < n; i++) printf("%02x", b[i]); printf("\n"); }
static struct smb2 S;
int main(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "md")) {
        uint8_t h[16];
        md4("", 0, h); hex(h, 16); md4("abc", 3, h); hex(h, 16); md4("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, h); hex(h, 16);
        md5("", 0, h); hex(h, 16); md5("abc", 3, h); hex(h, 16); md5("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, h); hex(h, 16);
        hmac_md5((const uint8_t *)"Jefe", 4, "what do ya want for nothing?", 28, h); hex(h, 16);
        /* MS-NLMP 4.2.4.1.1: NTOWFv2("User", "Password", "Domain") = 0c868a403bfd7a93a3001ef22ef02e3f */
        smb2_ntlmv2_hash("User", "Password", "Domain", h); hex(h, 16);
        return 0;
    }
    if (argc < 6) return 2;
    srand((unsigned)time(0));
    g_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { 0 }; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)atoi(argv[1])); a.sin_addr.s_addr = htonl(0x7F000001);
    if (connect(g_fd, (struct sockaddr *)&a, sizeof a)) { printf("ERROR conectar\n"); return 1; }
    S.io.tx = tx; S.io.rx = rx; S.io.azar = azar; S.io.ahora_ft = ahora;
    if (smb2_sesion(&S, argv[2], argv[3], "")) { printf("ERROR sesion: %s\n", S.err); return 1; }
    printf("sesion: dialecto %04x firmar %d\n", S.dialecto, S.firmar);
    if (smb2_arbol(&S, "127.0.0.1", argv[4])) { printf("ERROR arbol: %s\n", S.err); return 1; }
    const char *o = argv[5];
    struct smb2_fid f;
    if (!strcmp(o, "lista")) {
        if (smb2_abre(&S, argc > 6 ? argv[6] : "", 1, 0, &f)) { printf("ERROR abre: %s\n", S.err); return 1; }
        static struct smb2_ent e[200]; int prim = 1, tot = 0;
        for (;;) { int n = smb2_lista(&S, &f, prim, e, 200); prim = 0; if (n == -2) continue; if (n < 0) { printf("ERROR lista: %s\n", S.err); return 1; } if (!n) break;
                   for (int i = 0; i < n; i++) printf("%s %s %llu\n", e[i].atrib & 0x10 ? "D" : "F", e[i].nombre, (unsigned long long)e[i].tam);
                   tot += n; }
        smb2_cierra(&S, &f); printf("total %d\n", tot);
    } else if (!strcmp(o, "lee")) {
        if (smb2_abre(&S, argv[6], 0, 0, &f)) { printf("ERROR abre: %s\n", S.err); return 1; }
        static uint8_t b[70000]; uint64_t off = 0; FILE *out = fopen(argv[7], "wb");
        for (;;) { int n = smb2_lee(&S, &f, off, b, 65536); if (n < 0) { printf("ERROR lee: %s\n", S.err); return 1; } if (!n) break; fwrite(b, 1, (size_t)n, out); off += (uint64_t)n; if (off >= f.tam) break; }
        fclose(out); smb2_cierra(&S, &f); printf("leidos %llu de %llu\n", (unsigned long long)off, (unsigned long long)f.tam);
    } else if (!strcmp(o, "escribe")) {
        FILE *in = fopen(argv[7], "rb"); static uint8_t b[1 << 22]; size_t n = fread(b, 1, sizeof b, in); fclose(in);
        if (smb2_abre(&S, argv[6], 0, 1, &f)) { printf("ERROR abre: %s\n", S.err); return 1; }
        size_t off = 0; while (off < n) { int k = smb2_escribe(&S, &f, off, b + off, (uint32_t)(n - off)); if (k <= 0) { printf("ERROR escribe: %s\n", S.err); return 1; } off += (size_t)k; }
        smb2_cierra(&S, &f); printf("escritos %zu\n", off);
    }
    smb2_adios(&S);
    close(g_fd);
    return 0;
}
