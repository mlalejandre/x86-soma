/* SOMA_365_CODER_VISUAL: el plan de prueba y el veredicto del probador (src/apps/coder_visual.c) */
#include <stdio.h>
#include <string.h>
#include "coder_visual.h"
static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    struct cv_paso p[CV_PASOS]; char v[200];
    const char *r1 = "Prueba:\n1. CLIC 40 120\n- TECLA 7+3\n* TECLA \"[INTRO]\"\nESPERA 500\nCLICK 900 900\nVERSE el visor muestra 10\n";
    int k = cv_plan(r1, 320, 240, p, CV_PASOS, v, sizeof v);
    CK(k == 5, "pasos: %d", k);
    CK(p[0].tipo == CV_CLIC && p[0].x == 40 && p[0].y == 120, "clic 1");
    CK(p[1].tipo == CV_TECLAS && !strcmp(p[1].teclas, "7+3"), "teclas: [%s]", p[1].teclas);
    CK(p[2].tipo == CV_TECLAS && p[2].nteclas == 1 && p[2].teclas[0] == '\n', "intro");
    CK(p[3].tipo == CV_ESPERA && p[3].x == 500, "espera");
    CK(p[4].tipo == CV_CLIC && p[4].x == 319 && p[4].y == 239, "clic fuera: se recorta a la ventana");
    CK(!strcmp(v, "el visor muestra 10"), "verse: [%s]", v);
    const char *r2 = "TECLA hola[ESPACIO]mundo[BORRAR]\nTECLA 'a b'\nESPERA 99999\nCLIC 5\nVERSE: el texto\n";
    k = cv_plan(r2, 100, 100, p, CV_PASOS, v, sizeof v);
    CK(k == 3 && p[0].nteclas == 11 && p[0].teclas[4] == ' ' && p[0].teclas[10] == 8, "teclas especiales (%d)", p[0].nteclas);
    CK(!strcmp(p[1].teclas, "a b"), "comillas simples: [%s]", p[1].teclas);
    CK(p[2].x == 3000, "espera maxima");
    CK(!strcmp(v, "el texto"), "verse con dos puntos: [%s]", v);
    /* mas de CV_PASOS: se corta */
    k = cv_plan("CLIC 1 1\nCLIC 2 2\nCLIC 3 3\nCLIC 4 4\nCLIC 5 5\nCLIC 6 6\nCLIC 7 7\nCLIC 8 8\n", 50, 50, p, CV_PASOS, v, sizeof v);
    CK(k == CV_PASOS, "maximo de pasos: %d", k);
    /* veredictos */
    char pr[300];
    CK(cv_veredicto("VEREDICTO: FUNCIONA\nTodo bien.", pr, sizeof pr) == 1 && !pr[0], "funciona");
    CK(cv_veredicto("**Veredicto:** FALLA\n- El boton = no hace nada\n- El visor queda vacio\n\n", pr, sizeof pr) == 0 && !strncmp(pr, "- El boton", 10) && pr[strlen(pr) - 1] == 'o', "falla: [%s]", pr);
    CK(cv_veredicto("VEREDICTO: NO FUNCIONA\nnada responde", pr, sizeof pr) == 0 && !strcmp(pr, "nada responde"), "no funciona");
    CK(cv_veredicto("La ventana funciona aunque se ve oscura", pr, sizeof pr) == 1, "sin linea VEREDICTO");
    CK(cv_veredicto("Hmm no se", pr, sizeof pr) == -1, "no se entiende");
    CK(cv_veredicto("VEREDICTO: FALLA", pr, sizeof pr) == 0 && pr[0], "falla sin detalles: [%s]", pr);
    /* prompts */
    char o[2000];
    cv_prompt_plan(o, sizeof o, "una calculadora", 320, 240); CK(strstr(o, "una calculadora") && strstr(o, "320 x 240"), "prompt plan");
    k = cv_plan(r1, 320, 240, p, CV_PASOS, v, sizeof v);
    cv_prompt_juicio(o, sizeof o, "una calculadora", p, k, v); CK(strstr(o, "clic en (40, 120)") && strstr(o, "teclear \"7+3\"") && strstr(o, "[INTRO]") && strstr(o, "muestra 10"), "prompt juicio");
    cv_mision_arreglo(o, sizeof o, "una calculadora", "- el = no hace nada", p, k); CK(strstr(o, "corrige el programa") && strstr(o, "el = no hace nada") && strstr(o, "Encargo original: una calculadora"), "mision de arreglo");
    char t[16]; cv_prompt_plan(t, sizeof t, "abcdefghijklmnopqrstuvwxyz", 1, 1); CK(strlen(t) == 15, "bufer pequeno");
    printf("test_coder_visual_365: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
