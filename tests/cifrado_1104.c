/* SOMA_1104_CIFRADO_RAPIDO: lee ordenes en hexadecimal y contesta: "x k u" -> X25519; "r n e alg h firma" -> RSA PKCS#1; "c curva pub h r s" -> no hay API directa de P-384: va por la cadena;
 * "p pub h r s" -> ECDSA P-256; "k k" -> k*G en P-256; "t msg cv host" -> cadena y saludo de TLS 1.3 con la raiz de "a cert". La usa tests/test_cifrado_1104.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "tlscrypto.h"
#include "x509.h"
static uint8_t *hx(char *s, uint32_t *n) { uint32_t l = (uint32_t)strlen(s) / 2; uint8_t *b = malloc(l + 1); for (uint32_t i = 0; i < l; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); b[i] = (uint8_t)v; } *n = l; return b; }
static void sal(const uint8_t *b, int n) { for (int i = 0; i < n; i++) printf("%02x", b[i]); printf("\n"); }
int main(void)
{
    static char l[200000];
    while (fgets(l, sizeof l, stdin)) {
        char *v[8]; int c = 0; for (char *q = strtok(l, " \n"); q && c < 8; q = strtok(0, " \n")) v[c++] = q;
        if (!c) continue;
        uint8_t *b[8]; uint32_t n[8]; for (int i = 1; i < c; i++) b[i] = hx(v[i], &n[i]);
        uint8_t o[64];
        if (*v[0] == 'x') { x25519(o, b[1], b[2]); sal(o, 32); }
        else if (*v[0] == 'r') printf("%d\n", x509_ssh_rsa(b[1], n[1], b[2], n[2], b[3][0], b[4], b[5], n[5]));
        else if (*v[0] == 'p') printf("%d\n", x509_ssh_p256(b[1], n[1], b[2], b[3], n[3], b[4], n[4]));
        else if (*v[0] == 'k') { if (x509_p256_mul(b[1], 0, o)) sal(o, 64); else printf("no\n"); }
        else if (*v[0] == 'a') { x509_clear_anchors(); printf("%d\n", x509_add_anchor(b[1], n[1])); }
        else if (*v[0] == 't') { struct x509_key k; uint8_t th[32] = { 0 }; int e = x509_verify_tls_chain(b[1], n[1], "prueba.es", 1790000000, &k); printf("%d %d\n", e, e ? -1 : x509_verify_tls_cv(&k, b[2], n[2], th)); }
        for (int i = 1; i < c; i++) free(b[i]);
        fflush(stdout);
    }
    return 0;
}
