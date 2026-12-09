/* SOMA_394_BLOQUEO: la contrasena de la sesion (src/core/sesion.c). Vectores de PBKDF2-HMAC-SHA256 (RFC 7914 y hashlib). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "sesion.h"

static void hex(const uint8_t *b, int n, char *o) { for (int i = 0; i < n; i++) snprintf(o + 2 * i, 3, "%02x", b[i]); }

int main(void)
{
    uint8_t d[32]; char h[65];
    sesion_pbkdf2_sha256("passwd", 6, (const uint8_t *)"salt", 4, 1, d); hex(d, 32, h);
    CHECK(!strcmp(h, "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"));
    sesion_pbkdf2_sha256("Password", 8, (const uint8_t *)"NaCl", 4, 80000, d); hex(d, 32, h);
    CHECK(!strcmp(h, "4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56"));

    uint8_t sal[16]; for (int i = 0; i < 16; i++) sal[i] = (uint8_t)i;
    char l[SESION_LINEA_MAX];
    CHECK_EQ_INT(sesion_crea(l, sizeof l, "soma1234", sal, SESION_ITER), 0);
    CHECK(!strcmp(l, "soma-sesion v2 20000 000102030405060708090a0b0c0d0e0f 1670aea77cc81caddd6eaf0e0c9f7083c6311fd141a378d1dc53f56da1691bc8\n"));   /* SOMA_395: v2 */
    { uint8_t k[32]; char kh[65];                                                    /* SOMA_395: la clave del llavero */
      CHECK_EQ_INT(sesion_desbloquea(l, "soma1234", k), 2); hex(k, 32, kh); CHECK(!strcmp(kh, "3ab87fb380182b8223e766ce9ccb5a866d7d0f1016227813212a42bd9f9571f4"));
      CHECK_EQ_INT(sesion_desbloquea(l, "soma1235", k), 0); CHECK(k[0] == 0 && k[31] == 0);
      /* el archivo v1 del 394 sigue sirviendo para entrar (y dice que hay que rehacerlo) */
      const char *v1 = "soma-sesion v1 20000 000102030405060708090a0b0c0d0e0f 0cb43ec2885193ad8060153b47cedc90aa001e213d21c91f2445f2ee26d71f3e\n";
      CHECK(sesion_linea_valida(v1)); CHECK_EQ_INT(sesion_desbloquea(v1, "soma1234", k), 1); CHECK(sesion_verifica(v1, "soma1234"));
      CHECK_EQ_INT(sesion_desbloquea(v1, "otra", k), 0);
      /* el verificador del archivo no es la clave */
      CHECK(strstr(l, kh) == 0); }
    CHECK(strlen(l) < SESION_LINEA_MAX - 20);
    CHECK(sesion_linea_valida(l));
    CHECK(sesion_verifica(l, "soma1234"));
    CHECK(!sesion_verifica(l, "soma1235"));
    CHECK(!sesion_verifica(l, "soma123"));
    CHECK(!sesion_verifica(l, ""));
    CHECK(!sesion_verifica(l, 0));
    { char c[SESION_LINEA_MAX]; strcpy(c, l); c[strlen(c) - 1] = 0; CHECK(sesion_verifica(c, "soma1234")); }   /* sin \n */
    /* el archivo estropeado no es una contrasena puesta (ni deja entrar con cualquier cosa) */
    { char c[SESION_LINEA_MAX]; strcpy(c, l); c[20] = 'x'; CHECK(!sesion_linea_valida(c)); CHECK(!sesion_verifica(c, "soma1234")); }
    { char c[SESION_LINEA_MAX]; strcpy(c, l); c[strlen(c) - 3] = 0; CHECK(!sesion_linea_valida(c)); }
    { char c[SESION_LINEA_MAX + 8]; strcpy(c, l); strcpy(c + strlen(c) - 1, "ff\n"); CHECK(!sesion_linea_valida(c)); }
    CHECK(!sesion_linea_valida("soma-sesion v2 999 000102030405060708090a0b0c0d0e0f 0cb43ec2885193ad8060153b47cedc90aa001e213d21c91f2445f2ee26d71f3e"));
    CHECK(!sesion_linea_valida("")); CHECK(!sesion_linea_valida(0)); CHECK(!sesion_linea_valida("soma-sesion v2 20000 a b")); CHECK(!sesion_linea_valida("soma-sesion v3 20000 000102030405060708090a0b0c0d0e0f 0cb43ec2885193ad8060153b47cedc90aa001e213d21c91f2445f2ee26d71f3e"));
    /* sal distinta, resultado distinto */
    { char l2[SESION_LINEA_MAX]; uint8_t s2[16]; memcpy(s2, sal, 16); s2[0] ^= 1;
      CHECK_EQ_INT(sesion_crea(l2, sizeof l2, "soma1234", s2, SESION_ITER), 0); CHECK(strcmp(l, l2) != 0); CHECK(sesion_verifica(l2, "soma1234")); }
    /* contrasenas validas */
    CHECK(sesion_clave_valida("abcd")); CHECK(sesion_clave_valida("una frase larga con espacios"));
    CHECK(sesion_clave_valida("\303\261and\303\272"));                               /* UTF-8 (nandu con tilde) */
    CHECK(!sesion_clave_valida("abc")); CHECK(!sesion_clave_valida("")); CHECK(!sesion_clave_valida(0));
    CHECK(!sesion_clave_valida("abc\tdef")); CHECK(!sesion_clave_valida("abcd\n"));
    { char x[70]; memset(x, 'a', 65); x[65] = 0; CHECK(!sesion_clave_valida(x)); x[64] = 0; CHECK(sesion_clave_valida(x)); }
    CHECK_EQ_INT(sesion_crea(l, sizeof l, "abc", sal, SESION_ITER), -1);
    CHECK_EQ_INT(sesion_crea(l, 40, "soma1234", sal, SESION_ITER), -1);                /* no cabe */
    CHECK_EQ_INT(sesion_crea(l, sizeof l, "soma1234", sal, 10), -1);                   /* demasiado pocas iteraciones */
    /* espera tras fallos */
    CHECK_EQ_INT((int)sesion_espera_ms(0), 0); CHECK_EQ_INT((int)sesion_espera_ms(2), 0);
    CHECK_EQ_INT((int)sesion_espera_ms(3), 1000); CHECK_EQ_INT((int)sesion_espera_ms(4), 2000); CHECK_EQ_INT((int)sesion_espera_ms(7), 16000);
    CHECK_EQ_INT((int)sesion_espera_ms(8), 30000); CHECK_EQ_INT((int)sesion_espera_ms(1000), 30000);
    /* minutos de inactividad */
    CHECK_EQ_INT((int)sesion_minutos("minutos=5\n", 10), 5); CHECK_EQ_INT((int)sesion_minutos("x=1\nminutos=0\n", 10), 0);
    CHECK_EQ_INT((int)sesion_minutos("", 10), 10); CHECK_EQ_INT((int)sesion_minutos(0, 10), 10); CHECK_EQ_INT((int)sesion_minutos("minutos=99999", 10), 1440);
    CHECK_EQ_INT((int)sesion_minutos("xminutos=3", 10), 10); CHECK_EQ_INT((int)sesion_minutos("minutos=", 7), 7);
    TEST_MAIN_END("sesion_394");
}
