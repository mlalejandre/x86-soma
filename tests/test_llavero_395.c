/* SOMA_395_LLAVERO: las funciones puras del llavero (src/core/llavero.c con LLV_HOST_TEST). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "llavero.h"
#include "sesion.h"
/* los ganchos y el acceso en crudo son del VFS del nucleo: aqui no se usan */
int (*vfs_llv_ruta)(const char *name); int (*vfs_llv_lee)(const uint8_t *in, uint32_t n, uint8_t *out);
int (*vfs_llv_escribe)(const uint8_t *in, uint32_t n, uint8_t *out);

int main(void)
{
    /* que va en el llavero */
    CHECK(llv_ruta_cifrada("/etc/llm.conf")); CHECK(llv_ruta_cifrada("/etc/correo.conf"));
    CHECK(llv_ruta_cifrada("/etc/secreto/youtube.conf")); CHECK(llv_ruta_cifrada("etc/secreto/a/b.txt")); CHECK(llv_ruta_cifrada("//etc/./llm.conf"));
    CHECK(!llv_ruta_cifrada("/etc/wifi.conf"));                       /* secreto del sistema: la red conecta antes del desbloqueo */
    /* SOMA_585_CAJA_FUERTE */
    CHECK(llv_ruta_cifrada("/usuario/Caja fuerte/nota.txt")); CHECK(llv_ruta_cifrada("/usuario/caja FUERTE/a/b.pdf"));
    CHECK(llv_ruta_cifrada("/usuario/./Caja fuerte/x")); CHECK(llv_ruta_cifrada("/usuario/Documentos/../Caja fuerte/x"));
    CHECK(!llv_ruta_cifrada("/usuario/Caja fuerte")); CHECK(!llv_ruta_cifrada("/usuario/Caja fuerte/")); CHECK(!llv_ruta_cifrada("/usuario/Caja fuertes/x"));
    CHECK(!llv_ruta_cifrada("/usuario/Documentos/Caja fuerte/x"));
    CHECK(llv_caja_donde("/usuario/Caja fuerte") == 1 && llv_caja_donde("/usuario/Caja fuerte/x") == 2 && llv_caja_donde("/usuario/Docs") == 0);
    CHECK(llv_toca_caja("/usuario/caja fuerte") && !llv_toca_caja("/usuario"));
    CHECK(!llv_ruta_cifrada("/etc/secreto/sesion.conf")); CHECK(!llv_ruta_cifrada("/etc/secreto/llavero.key")); CHECK(!llv_ruta_cifrada("/etc/secreto"));
    CHECK(!llv_ruta_cifrada("/etc/ui.conf")); CHECK(!llv_ruta_cifrada("/usuario/llm.conf")); CHECK(!llv_ruta_cifrada("/etc/secretos.txt")); CHECK(!llv_ruta_cifrada(0));

    uint8_t mk[16], mk2[16], n1[12], n2[12];
    for (int i = 0; i < 16; i++) { mk[i] = (uint8_t)(i * 7 + 1); mk2[i] = mk[i]; } mk2[5] ^= 0x10;
    for (int i = 0; i < 12; i++) { n1[i] = (uint8_t)i; n2[i] = (uint8_t)(i + 100); }
    const char *txt = "proveedor=anthropic\nclave=sk-ant-SECRETA\n";
    uint32_t n = (uint32_t)strlen(txt);
    uint8_t c1[256], c2[256], o[256];
    uint32_t e1 = llv_cifra(mk, n1, (const uint8_t *)txt, n, c1), e2 = llv_cifra(mk, n2, (const uint8_t *)txt, n, c2);
    CHECK_EQ_INT((int)e1, (int)(n + LLV_EXTRA));
    CHECK(llv_es_cifrado(c1, e1)); CHECK(!llv_es_cifrado((const uint8_t *)txt, n)); CHECK(!llv_es_cifrado(c1, 10));
    CHECK(memmem(c1, e1, "SECRETA", 7) == 0);                         /* no queda nada en claro */
    CHECK(memcmp(c1, c2, e1) != 0);                                    /* nonce distinto, cifrado distinto */
    CHECK_EQ_INT(llv_descifra(mk, c1, e1, o), (int)n); CHECK(!memcmp(o, txt, n));
    CHECK_EQ_INT(llv_descifra(mk, c2, e2, o), (int)n); CHECK(!memcmp(o, txt, n));
    CHECK_EQ_INT(llv_descifra(mk2, c1, e1, o), -1);                    /* otra clave */
    { uint8_t t[256]; memcpy(t, c1, e1); t[LLV_CAB + 14] ^= 1; CHECK_EQ_INT(llv_descifra(mk, t, e1, o), -1); }   /* un bit cambiado */
    { uint8_t t[256]; memcpy(t, c1, e1); t[e1 - 1] ^= 1; CHECK_EQ_INT(llv_descifra(mk, t, e1, o), -1); }         /* la etiqueta */
    CHECK_EQ_INT(llv_descifra(mk, c1, e1 - 1, o), -1);                 /* cortado */
    CHECK_EQ_INT(llv_descifra(mk, (const uint8_t *)txt, n, o), -1);
    { uint32_t e = llv_cifra(mk, n1, (const uint8_t *)"", 0, c1); CHECK_EQ_INT((int)e, (int)LLV_EXTRA); CHECK_EQ_INT(llv_descifra(mk, c1, e, o), 0); }

    /* la clave maestra envuelta con la clave de la contrasena (de sesion.c) */
    uint8_t sal[16], k[32], k2[32], env[LLV_ENV_LEN], m[16];
    for (int i = 0; i < 16; i++) sal[i] = (uint8_t)i;
    char l[SESION_LINEA_MAX];
    CHECK_EQ_INT(sesion_crea_k(l, sizeof l, "soma1234", sal, SESION_ITER, k), 0);
    CHECK_EQ_INT(sesion_desbloquea(l, "soma1234", k2), 2); CHECK(!memcmp(k, k2, 32));
    llv_envuelve(k, mk, n1, env);
    CHECK(memmem(env, sizeof env, mk, 16) == 0);
    CHECK_EQ_INT(llv_desenvuelve(k, env, sizeof env, m), 1); CHECK(!memcmp(m, mk, 16));
    k2[0] ^= 1; CHECK_EQ_INT(llv_desenvuelve(k2, env, sizeof env, m), 0);
    { uint8_t t[LLV_ENV_LEN]; memcpy(t, env, sizeof t); t[30] ^= 4; CHECK_EQ_INT(llv_desenvuelve(k, t, sizeof t, m), 0); }
    CHECK_EQ_INT(llv_desenvuelve(k, env, sizeof env - 1, m), 0);
    /* cambiar la contrasena: otra K envuelve la MISMA clave maestra; los archivos no cambian */
    { char l2[SESION_LINEA_MAX]; uint8_t s2[16], kn[32], env2[LLV_ENV_LEN]; memcpy(s2, sal, 16); s2[3] = 99;
      CHECK_EQ_INT(sesion_crea_k(l2, sizeof l2, "otra clave", s2, SESION_ITER, kn), 0);
      llv_envuelve(kn, mk, n2, env2); CHECK_EQ_INT(llv_desenvuelve(kn, env2, sizeof env2, m), 1); CHECK(!memcmp(m, mk, 16));
      CHECK_EQ_INT(llv_desenvuelve(k, env2, sizeof env2, m), 0);       /* la vieja ya no abre la nueva */
      uint32_t e = llv_cifra(mk, n1, (const uint8_t *)txt, n, c1); CHECK_EQ_INT(llv_descifra(m, c1, e, o), (int)n); }
    TEST_MAIN_END("llavero_395");
}
