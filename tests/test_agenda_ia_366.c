/* SOMA_366_AGENDA_IA: respuestas del modelo -> ficha de contacto y cita del calendario (src/apps/agenda_ia.c) */
#include <stdio.h>
#include <string.h>
#include "agenda_ia.h"
static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    struct ct_contacto c;
    /* la frase del ejemplo: "mi tia Ana Garcia vive en Cacabelos en el numero 12 de la calle Melancolia, nacio el 22 de noviembre de 1970" */
    const char *R1 = "nombre: Ana\napellidos: Garc\303\255a\ncalle: Calle Melancol\303\255a 12\nciudad: Cacabelos\nnacimiento: 1970-11-22\n"
                     "grupo: Familia\nrelacion: t\303\255a\nemail: no\n";
    memset(&c, 0, sizeof c);
    int k = aia_contacto(R1, &c);
    CK(k >= 7, "campos: %d", k);
    CK(!strcmp(c.nombre, "Ana") && !strcmp(c.apellidos, "Garc\303\255a"), "nombre [%s] [%s]", c.nombre, c.apellidos);
    CK(!strcmp(c.calle, "Calle Melancol\303\255a 12") && !strcmp(c.ciudad, "Cacabelos"), "direccion [%s] [%s]", c.calle, c.ciudad);
    CK(c.nac_y == 1970 && c.nac_m == 11 && c.nac_d == 22, "nacimiento %d-%d-%d", c.nac_y, c.nac_m, c.nac_d);
    CK(!strcmp(c.grupo, "Familia") && !strcmp(c.nota, "T\303\255a"), "grupo [%s] nota [%s]", c.grupo, c.nota);
    CK(!c.email[0][0], "'email: no' no pone nada");
    /* con vinetas, negritas, sinonimos y nombre completo en un campo */
    const char *R2 = "- **Nombre**: Luis P\303\251rez Gil\n- **Correo electr\303\263nico**: luis@ejemplo.es\n- **Tel\303\251fono m\303\263vil**: 600 11 22 33\n"
                     "- Localidad: Ponferrada\n- C\303\263digo postal: 24400\n- Parentesco: primo\n- Notas: le gusta el f\303\272tbol\n- Fecha de nacimiento: --05-03\n";
    memset(&c, 0, sizeof c); k = aia_contacto(R2, &c);
    CK(!strcmp(c.nombre, "Luis") && !strcmp(c.apellidos, "P\303\251rez Gil"), "nombre partido [%s] [%s]", c.nombre, c.apellidos);
    CK(!strcmp(c.email[0], "luis@ejemplo.es") && strstr(c.tel[0], "600") && c.t_tel[0] == CT_T_MOVIL, "email y movil [%s] [%s] %d", c.email[0], c.tel[0], c.t_tel[0]);
    CK(!strcmp(c.ciudad, "Ponferrada") && !strcmp(c.cp, "24400"), "ciudad y cp");
    CK(!strcmp(c.grupo, "Familia") && !strcmp(c.nota, "Primo; le gusta el f\303\272tbol"), "relacion + nota: [%s]", c.nota);
    CK(c.nac_y == 0 && c.nac_m == 5 && c.nac_d == 3, "cumple sin ano");
    /* el modelo no entendio nada */
    memset(&c, 0, sizeof c); CK(aia_contacto("Lo siento, no puedo ayudar con eso.", &c) == 0, "nada util");
    memset(&c, 0, sizeof c); CK(aia_contacto("nacimiento: 99-99-9999\nemail: noesunemail\n", &c) == 0, "valores no validos: nada");
    /* completar con las reglas */
    {   struct ct_contacto a, r; memset(&a, 0, sizeof a); memset(&r, 0, sizeof r);
        strcpy(a.nombre, "Ana"); strcpy(a.tel[0], "600 11 22 33"); a.t_tel[0] = CT_T_MOVIL;
        CK(ct_parsea_texto("Ana, email ana@x.es, movil 600112233, fijo 987 45 45 45", &r) == 0, "reglas");
        aia_completa_contacto(&a, &r);
        int tels = 0; for (int i = 0; i < CT_NTEL; i++) if (a.tel[i][0]) tels++;
        CK(!strcmp(a.email[0], "ana@x.es") && tels == 2, "completa: email y solo el fijo nuevo (tels %d)", tels); }
    /* citas */
    char pr[600];
    aia_prompt_cita(pr, sizeof pr, "el jueves dentista", 2026, 11, 28, 0, 7, 5);
    CK(strstr(pr, "s\303\241bado 2026-11-28") && strstr(pr, "00:07") && strstr(pr, "el jueves dentista"), "prompt: %s", pr);
    struct ag_ev e;
    const char *C1 = "titulo: Dentista\nfecha: 2026-12-03\nhora: 17:30\nduracion: 45\nlugar: Calle Ancha 3\naviso: 1 hora\nrepite: no\ncategoria: Salud\n";
    CK(aia_cita(C1, &e) == 0, "cita");
    { int y, mo, d, h, mi; ag_desde_min(e.ini, &y, &mo, &d, &h, &mi);
      CK(y == 2026 && mo == 12 && d == 3 && h == 17 && mi == 30 && !e.todo_dia, "fecha y hora %d-%d-%d %d:%d", y, mo, d, h, mi); }
    CK(e.dur == 45 && !strcmp(e.lugar, "Calle Ancha 3") && e.antes == 60 && e.rep == AG_REP_NO && e.cat == AG_CAT_SALUD && !strcmp(e.titulo, "Dentista"), "resto de la cita (antes %d cat %d)", e.antes, e.cat);
    const char *C2 = "* **titulo**: Cumplea\303\261os de Marta\n* **fecha**: 2027-03-14\n* todo_el_dia: s\303\255\n* repite: anual\n";
    CK(aia_cita(C2, &e) == 0 && e.todo_dia && e.rep == AG_REP_ANO && e.antes == -1, "todo el dia y anual");
    CK(aia_cita("titulo: Algo\nhora: 10:00\n", &e) == -1, "sin fecha: no");
    CK(aia_cita("fecha: 2027-01-01\n", &e) == -1, "sin titulo: no");
    CK(aia_cita("titulo: X\nfecha: 2027-02-30\n", &e) == -1, "fecha imposible: no");
    CK(aia_cita("titulo: Gimnasio\nfecha: 01/12/2026\nhora: 7h\nrepite: laborables\n", &e) == 0 && e.rep == AG_REP_LAB, "fecha d/m/a y 7h");
    { int y, mo, d, h, mi; ag_desde_min(e.ini, &y, &mo, &d, &h, &mi); CK(y == 2026 && mo == 12 && d == 1 && h == 7 && mi == 0, "dma: %d-%d-%d %d", y, mo, d, h); }
    printf("test_agenda_ia_366: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
