/* SOMA_496_COLA: la cola de peticiones a SOMA (src/agent/cola.c), en el anfitrion. */
#include <stdio.h>
#include <string.h>
#include "cola.h"

static int fallos, n;
#define CK(c) do { n++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static struct cola C;

int main(void)
{
    char b[4096];
    cola_inicia(&C);
    CK(cola_siguiente(&C, 1) < 0 && cola_marcha(&C) < 0 && cola_pendientes(&C) == 0);
    /* lo normal: se pide un dibujo; mientras, unas noticias y un resumen -> en cola, por orden */
    int a = cola_mete(&C, "dibuja un faro al atardecer", 100);
    CK(a == 0 && C.t[a].id == 1 && C.t[a].est == CT_ESPERA);
    CK(cola_siguiente(&C, 1) == 0);
    cola_estado(&C, a, CT_MARCHA, 200);
    CK(cola_marcha(&C) == 0 && C.t[0].ini_ms == 200);
    int b1 = cola_mete(&C, "busca las noticias actuales sobre criptomonedas", 300);
    int b2 = cola_mete(&C, "hazme un resumen de la reuni\303\263n", 400);
    CK(b1 == 1 && b2 == 2 && cola_pendientes(&C) == 2);
    CK(cola_siguiente(&C, 1) < 0);                                   /* un carril ocupado */
    CK(cola_siguiente(&C, 2) == 1);                                  /* con dos carriles, la primera en espera */
    /* pausar la que esta en marcha: queda pausada con sus pasos, y se reanuda ANTES que las que esperaban */
    cola_paso(&C, a, "paint nuevo faro.png");
    cola_paso(&C, a, "paint capa cielo degradado naranja");
    cola_estado(&C, a, CT_PAUSANDO, 500);
    CK(cola_marcha(&C) == 0);
    cola_estado(&C, a, CT_PAUSADA, 600);
    CK(C.t[a].pausas == 1 && C.t[a].npasos == 2 && cola_marcha(&C) < 0);
    CK(cola_siguiente(&C, 1) == 0);                                  /* la pausada va antes que las que esperaban detras */
    cola_delante(&C, 2);                                             /* "hazla ya": la del resumen pasa delante de todas las pendientes */
    CK(!strcmp(C.t[0].txt, "hazme un resumen de la reuni\303\263n") && C.t[1].est == CT_PAUSADA);
    CK(cola_siguiente(&C, 1) == 0);
    {   /* pausar y hacer esta: la nueva pasa DELANTE de la que esta en marcha (que despues queda pausada) */
        struct cola D; cola_inicia(&D);
        int m = cola_mete(&D, "dibuja un gato", 1); cola_estado(&D, m, CT_MARCHA, 1);
        cola_mete(&D, "algo que esperaba", 2);
        int nw = cola_mete(&D, "que hora es", 3); cola_delante(&D, nw);
        CK(!strcmp(D.t[0].txt, "que hora es") && D.t[1].est == CT_MARCHA);
        cola_estado(&D, 1, CT_PAUSADA, 4);
        CK(cola_siguiente(&D, 1) == 0);
        cola_estado(&D, 0, CT_MARCHA, 5); cola_fin(&D, 0, 1, "las 12", 6);
        CK(cola_siguiente(&D, 1) == 1 && D.t[1].est == CT_PAUSADA);       /* despues, la pausada */
        cola_estado(&D, 1, CT_MARCHA, 7); cola_fin(&D, 1, 1, "gato", 8);
        CK(cola_siguiente(&D, 1) == 2);                                   /* y por ultimo la que esperaba */
    }
    /* el texto de la mision al reanudar lleva lo hecho */
    int L = cola_mision(&C, 1, b, sizeof b);
    CK(L > 0 && strstr(b, "dibuja un faro") && strstr(b, "Se reanuda") && strstr(b, "paint capa cielo") && strstr(b, "no los repitas"));
    L = cola_mision(&C, 2, b, sizeof b);
    CK(!strcmp(b, "busca las noticias actuales sobre criptomonedas"));          /* sin pausas: tal cual */
    /* terminar: se guarda la respuesta; la cortada se nota */
    cola_estado(&C, 0, CT_MARCHA, 700);
    cola_fin(&C, 0, 1, "Resumen: se acordo el presupuesto.", 800);
    CK(C.t[0].est == CT_HECHA && !C.t[0].vista && !strcmp(C.t[0].resp, "Resumen: se acordo el presupuesto.") && C.t[0].fin_ms == 800);
    { static char largo[5000]; memset(largo, 'x', sizeof largo - 1); cola_fin(&C, 0, 1, largo, 900); }
    CK(strlen(C.t[0].resp) < COLA_RESP && strstr(C.t[0].resp, " ...") != 0);
    cola_fin(&C, 0, 0, "", 900);
    CK(C.t[0].est == CT_ERROR && C.t[0].resp[0]);
    /* los pasos no desbordan: se olvidan los mas antiguos */
    for (int i = 0; i < 40; i++) { char o[80]; snprintf(o, sizeof o, "orden numero %02d con unos cuantos argumentos de relleno", i); cola_paso(&C, 1, o); }
    CK(strlen(C.t[1].hecho) < COLA_HECHO && strstr(C.t[1].hecho, "orden numero 39") && !strstr(C.t[1].hecho, "orden numero 00") && C.t[1].npasos == 42);
    { char o[300]; memset(o, 'y', sizeof o - 1); o[sizeof o - 1] = 0; cola_paso(&C, 1, o); }
    CK(strstr(C.t[1].hecho, "yyy...\n") != 0);
    /* quitar y llenar: las terminadas ya vistas dejan sitio; sin terminadas, llena */
    cola_quita(&C, 0);
    CK(C.n == 2 && C.t[0].est == CT_PAUSADA);
    for (int i = 0; i < COLA_MAX - 2; i++) CK(cola_mete(&C, "otra", 1000) >= 0);
    CK(C.n == COLA_MAX && cola_mete(&C, "no cabe", 1000) < 0);
    cola_estado(&C, 3, CT_MARCHA, 1); cola_fin(&C, 3, 1, "ok", 2); C.t[3].vista = 1;
    CK(cola_mete(&C, "ahora si", 1000) == COLA_MAX - 1 && !strcmp(C.t[COLA_MAX - 1].txt, "ahora si"));
    /* ids unicos y crecientes */
    { int ok = 1; for (int i = 1; i < C.n; i++) if (C.t[i].id == C.t[i - 1].id) ok = 0; CK(ok); }
    CK(cola_busca(&C, C.t[2].id) == 2 && cola_busca(&C, 9999) < 0);
    /* heuristicas */
    CK(cola_larga("dibuja un gato") && cola_larga("Comp\303\263n una melod\303\255a en do mayor") && cola_larga("hazme un informe sobre el clima"));
    CK(!cola_larga("que hora es") && !cola_larga("busca las noticias de hoy"));
    CK(cola_dibujo("dibuja un gato") && cola_dibujo("P\303\255ntame un barco") && !cola_dibujo("como se dibuja un gato") && !cola_dibujo("haz un grafico de ventas"));
    CK(cola_recomienda_pausa("dibuja un gato", 1000, "busca las noticias de hoy"));
    CK(!cola_recomienda_pausa("que tiempo hace", 1000, "busca las noticias de hoy"));
    CK(cola_recomienda_pausa("que tiempo hace", 60000, "busca las noticias de hoy"));      /* lleva mucho: tambien */
    CK(!cola_recomienda_pausa("dibuja un gato", 1000, "comp\303\263n una partitura"));       /* otra larga: mejor en cola */
    /* carriles */
    CK(cola_carriles(0, 0) == 1 && cola_carriles(1, 0) == 1 && cola_carriles(4, 0) == 4 && cola_carriles(8, 0) == COLA_CARRILES_MAX && cola_carriles(1, 1) == 3);
    CK(cola_ranuras_props("{\"default_generation_settings\":{},\"total_slots\": 4,\"chat_template\":\"x\"}") == 4 && cola_ranuras_props("{}") == 0);
    /* texto corto (sin partir caracteres) */
    { char o[32]; cola_corto("ma\303\261ana por la ma\303\261ana tambi\303\251n", o, sizeof o, 10); CK(!strcmp(o, "ma\303\261ana por\342\200\246")); }
    { char o[8]; cola_corto("\303\241\303\251\303\255\303\263\303\272", o, sizeof o, 50); CK(strlen(o) < 8 && !strcmp(o + strlen(o) - 3, "\342\200\246")); }
    { char o[64]; cola_corto("corto", o, sizeof o, 60); CK(!strcmp(o, "corto")); }
    /* listado y orden */
    cola_lista(&C, 2, 1, b, sizeof b);
    CK(strstr(b, "Cola de peticiones a SOMA") && strstr(b, "[en pausa]") && strstr(b, "Carriles del modelo de IA: 2") && strstr(b, "1 misi\303\263n a la vez"));
    cola_inicia(&cola_sis);
    cola_cmd("", b, sizeof b); CK(strstr(b, "vac\303\255a") != 0);
    cola_mete(&cola_sis, "algo", 1);
    cola_cmd("quita 7", b, sizeof b); CK(strstr(b, "No hay") && !cola_pide_quitar);
    cola_cmd("quita 1", b, sizeof b); CK(strstr(b, "Quitada") && cola_pide_quitar == 1);
    cola_cmd("vacia", b, sizeof b); CK(cola_pide_quitar == 0xFFFFFFFFu);
    printf("test_cola_496: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
