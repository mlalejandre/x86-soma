/* SOMA_373_MATEMATICO: pruebas del agente "el matematico" en el anfitrion.
 *   - que preguntas van al matematico y cuales no;
 *   - calculo directo de frases ("cuanto es 2 mas 2", "integral de x^2 entre 0 y 3") sin modelo;
 *   - orquestacion: aqui el "modelo" lo hace la prueba (respuestas JSON escritas como las daria un LLM que plantea el problema y pide
 *     cada operacion al motor). {Rn} en la respuesta guionizada = el resultado exacto del calculo n tal como lo ve el modelo en su
 *     prompt (asi se comprueba tambien que el resultado le llega). El resultado final se compara con el valor exacto conocido. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mate.h"
#include "matematico.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(unsigned long n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static int verbose;
void kprint(const char *s) { if (verbose) fputs(s, stdout); }

/* ---------------------------------------------------------------- el "modelo" guionizado */
static const char *const *guion; static int gpos, gn, llamadas;
static char ultimo_prompt[16000];
static char todos_prompts[200000];
static void resultado_n(const char *prompt, int n, char *o, uint32_t cap, int aprox)
{
    char clave[16]; snprintf(clave, sizeof clave, "[%d] calc ", n);
    const char *p = strstr(prompt, clave); o[0] = 0;
    if (!p) return;
    p = strstr(p, "  ->  "); if (!p) return; p += 6;
    const char *fin = strchr(p, '\n'); if (!fin) fin = p + strlen(p);
    const char *nota = strstr(p, "  ("); if (nota && nota < fin) fin = nota;
    char linea[1200]; size_t k = (size_t)(fin - p); if (k >= sizeof linea) k = sizeof linea - 1; memcpy(linea, p, k); linea[k] = 0;
    if (!aprox) {                                                   /* R: lo exacto (hasta el "≈") */
        char *ap = strstr(linea, " \xE2\x89\x88 "); if (ap) *ap = 0;
        snprintf(o, cap, "%s", linea); return;
    }
    /* A: el decimal (tras el ultimo "≈" o "=") */
    char *ap = 0, *q = linea;
    for (;;) { char *a1 = strstr(q, " \xE2\x89\x88 "), *a2 = strstr(q, " = "); char *m = a1 && (!a2 || a1 < a2) ? a1 : a2; if (!m) break; ap = m; q = m + 1; }
    if (!ap) { snprintf(o, cap, "%s", linea); return; }
    ap += (ap[1] == '=') ? 3 : 5;
    snprintf(o, cap, "%s", ap);
}
int llm_chat_json(const char *prompt, char *reply, uint32_t max, uint32_t ms)
{
    (void)ms; llamadas++;
    snprintf(ultimo_prompt, sizeof ultimo_prompt, "%s", prompt);
    if (strlen(todos_prompts) + strlen(prompt) + 2 < sizeof todos_prompts) strcat(todos_prompts, prompt);
    if (!guion || gpos >= gn) return 0;
    const char *g = guion[gpos++];
    /* {Rn} / {An}: resultado exacto / aproximado del calculo n */
    uint32_t k = 0;
    for (const char *s = g; *s && k + 1 < max;) {
        if ((s[0] == '{') && (s[1] == 'R' || s[1] == 'A') && s[2] >= '1' && s[2] <= '9') {
            int n = 0; const char *t = s + 2; while (*t >= '0' && *t <= '9') n = n * 10 + (*t++ - '0');
            if (*t == '}') { char v[800]; resultado_n(prompt, n, v, sizeof v, s[1] == 'A'); for (char *q = v; *q && k + 1 < max; q++) reply[k++] = *q; s = t + 1; continue; }
        }
        reply[k++] = *s++;
    }
    reply[k] = 0;
    return 1;
}
/* extractor JSON minimo (cadenas con escapes) */
int llm_json_get(const char *json, const char *key, char *out, uint32_t max)
{
    char q[80]; snprintf(q, sizeof q, "\"%s\"", key);
    const char *p = strstr(json, q); out[0] = 0;
    if (!p) return 0;
    p += strlen(q); while (*p == ' ' || *p == ':') p++;
    if (*p != '"') return 0;
    p++; uint32_t k = 0;
    while (*p && *p != '"' && k + 1 < max) {
        if (*p == '\\' && p[1]) { p++; char c = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p; out[k++] = c; p++; continue; }
        out[k++] = *p++;
    }
    out[k] = 0;
    return 1;
}

static int fallos, n;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static char out[16000];
static void detecta(const char *frase, int esp)
{
    int r = matematico_should_handle(frase); ++n;
    if (r != esp) { ++fallos; printf("FALLO deteccion: '%s' -> %d (esperaba %d)\n", frase, r, esp); }
}
static void directo(const char *frase, const char *esp)
{
    guion = 0; gn = gpos = 0; llamadas = 0;
    int ok = matematico_run(frase, out, sizeof out); ++n;
    if (!ok || !strstr(out, esp) || llamadas) { ++fallos; printf("FALLO directo: '%s' -> '%s' (esperaba '%s', llamadas al modelo %d)\n", frase, out, esp, llamadas); }
}
static int ok_esperado = 1;
static void problema(const char *nombre, const char *mision, const char *const *g, int ng, const char *const *esperado, int ne)
{
    guion = g; gn = ng; gpos = 0; llamadas = 0; todos_prompts[0] = 0;
    int ok = matematico_run(mision, out, sizeof out);
    int bien = ok == ok_esperado;
    for (int i = 0; i < ne; i++) if (!strstr(out, esperado[i])) { bien = 0; printf("   falta '%s'\n", esperado[i]); }
    ++n;
    if (!bien) { ++fallos; printf("FALLO problema %s:\n%s\n--- ultimo prompt ---\n%.1500s\n", nombre, out, ultimo_prompt); }
    else if (verbose) printf("== %s\n%s\n\n", nombre, out);
}
#define G(...) (const char *const[]){ __VA_ARGS__ }
#define NG(...) (int)(sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(const char *))

int main(int argc, char **argv)
{
    verbose = argc > 1;
    /* ---- quien atiende */
    detecta("cuanto es 2+2", 1); detecta("2+2", 1); detecta("¿Cuánto es 37 por 48?", 1); detecta("calcula la raiz cuadrada de 2", 1);
    detecta("deriva x^3*sin(x)", 1); detecta("resuelve x^2-5x+6=0", 1); detecta("integral de x^2 entre 0 y 3", 1);
    detecta("Si un tren va a 80 km/h durante 2,5 horas, ¿qué distancia recorre?", 1);
    detecta("Una camisa cuesta 80 euros y tiene un 15% de descuento, ¿cuánto pago?", 1);
    detecta("calcula el area de un circulo de radio 3", 1); detecta("es primo 1000003", 1); detecta("el 20% de 150", 1);
    detecta("halla el maximo de f(x)=x^3-6x^2+9x+1 en [0,4]", 1); detecta("resuelve el sistema x+y=10, x-y=2", 1);
    detecta("¿qué es una derivada?", 0); detecta("explícame las integrales", 0); detecta("recuérdame mañana a las 5 la reunión", 0);
    detecta("abre el correo", 0); detecta("pon una alarma a las 7:30", 0); detecta("cuánto cuesta un iphone 15", 0);
    detecta("hazme una hoja de cálculo con los gastos de 2025", 0); detecta("escribe un programa en python que sume 2 y 3", 0);
    detecta("hola, ¿qué tal?", 0); detecta("noticias de hoy", 0); detecta("busca en internet la poblacion de Madrid en 2020", 0);
    /* SOMA_464_PROBLEMAS: enunciados de fisica con un solo numero, y "resuelve este problema" */
    detecta("Se deja caer una piedra desde una altura de 20 m. ¿Cuánto tarda en llegar al suelo?", 1);
    detecta("se lanza un proyectil a 30 m/s, que altura maxima alcanza", 1);
    detecta("resuelve este problema: un grifo llena un deposito en 3 horas", 1);
    detecta("¿cuánto tarda el tren de las 8 en llegar a Madrid?", 0); detecta("pon la gravedad de la película a 2", 0);
    /* ---- calculo directo, sin modelo */
    directo("cuánto es 2 más 2", "= 4"); directo("2+2", "= 4"); directo("raíz cuadrada de 144", "= 12"); directo("el 15% de 80", "= 12");
    directo("derivada de x^3", "3*x^2"); directo("integral de x^2 entre 0 y 3", "= 9"); directo("límite de sin(x)/x cuando x tiende a 0", "= 1");
    directo("es primo 97", "verdadero"); directo("máximo común divisor de 84 y 36", "= 12"); directo("3 elevado a 4", "= 81");
    directo("10 entre 4", "5/2"); directo("factorial de 20", "2432902008176640000"); directo("resuelve x^2 - 5x + 6 = 0", "[x = 2, x = 3]");
    directo("2,5 por 4", "= 10"); directo("¿Cuánto es 37 por 48?", "= 1776"); directo("calcula 2^64", "18446744073709551616");
    directo("cuanto es 1/3 + 1/6", "1/2"); directo("seno de pi/6", "1/2"); directo("logaritmo de 1000", "= 3"); directo("integra x*e^x", "x*e^x - e^x + C");
    directo("límite de (1+1/x)^x cuando x tiende a infinito", "= e");
    directo("mínimo común múltiplo de 12, 18 y 30", "= 180");
    /* ---- problemas con el modelo (guionizado) */
    problema("tren", "Si un tren va a 80 km/h durante 2,5 horas, ¿qué distancia recorre?",
        G("{\"thought\":\"distancia = velocidad * tiempo\",\"action\":\"calc\",\"cmd\":\"80*2.5\"}",
          "{\"thought\":\"listo\",\"action\":\"final\",\"verdict\":\"Distancia = velocidad x tiempo = 80 km/h x 2.5 h = {R1} km.\"}"), 2,
        G("= 80 km/h x 2.5 h = 200 km", "80*2.5  ->  200"), 2);
    problema("descuento", "Una camisa cuesta 80 euros y tiene un 15% de descuento. ¿Cuánto pago?",
        G("{\"thought\":\"precio por 0.85\",\"action\":\"calc\",\"cmd\":\"80*(1-15%)\"}",
          "{\"thought\":\"final\",\"action\":\"final\",\"verdict\":\"Pagas el 85% del precio: {R1} euros.\"}"), 2,
        G("68 euros"), 1);
    problema("interes compuesto", "Invierto 10000 euros al 3,5% de interes compuesto anual durante 10 anos. ¿Cuanto tengo al final?",
        G("{\"action\":\"calc\",\"cmd\":\"c := 10000*(1+3.5/100)^10\"}",
          "{\"action\":\"calc\",\"cmd\":\"redondea(c, 2)\"}",
          "{\"action\":\"final\",\"verdict\":\"Capital final = 10000 * 1.035^10 = {A2} euros (redondeado al centimo).\"}"), 3,
        G("14105.99 euros"), 1);
    problema("hipoteca", "Hipoteca de 150000 euros a 25 anos al 3% anual. ¿Cuota mensual?",
        G("{\"action\":\"calc\",\"cmd\":\"PAGO(0.03/12, 25*12, -150000)\"}",
          "{\"action\":\"calc\",\"cmd\":\"redondea(ans, 2)\"}",
          "{\"action\":\"final\",\"verdict\":\"La cuota mensual es de {A2} euros (formula PAGO de la hoja, 300 cuotas).\"}"), 3,
        G("711.32 euros"), 1);
    problema("rectangulo", "Un rectangulo tiene area 24 y perimetro 20. ¿Cuanto miden sus lados?",
        G("{\"action\":\"calc\",\"cmd\":\"resuelve([x*y = 24, 2x + 2y = 20], [x, y])\"}",
          "{\"action\":\"final\",\"verdict\":\"Los lados miden 4 y 6 (soluciones del motor: {R1}).\"}"), 2,
        G("x = 4, y = 6", "x = 6, y = 4", "miden 4 y 6"), 3);
    problema("pitagoras", "Los catetos de un triangulo rectangulo miden 5 y 12. ¿Cuanto mide la hipotenusa?",
        G("{\"action\":\"calc\",\"cmd\":\"sqrt(5^2 + 12^2)\"}", "{\"action\":\"final\",\"verdict\":\"La hipotenusa mide {R1}.\"}"), 2,
        G("mide 13"), 1);
    problema("maximo", "Halla el maximo absoluto de f(x) = x^3 - 6x^2 + 9x + 1 en [0, 4].",
        G("{\"action\":\"calc\",\"cmd\":\"f(x) := x^3 - 6x^2 + 9x + 1\"}",
          "{\"action\":\"calc\",\"cmd\":\"resuelve(deriva(f(x), x) = 0, x)\"}",
          "{\"action\":\"calc\",\"cmd\":\"[f(0), f(1), f(3), f(4)]\"}",
          "{\"action\":\"calc\",\"cmd\":\"max(f(0), f(1), f(3), f(4))\"}",
          "{\"action\":\"final\",\"verdict\":\"Puntos criticos: {R2}. Valores en 0, 1, 3 y 4: {R3}. El maximo absoluto es {R4} (en x = 1 y en x = 4).\"}"), 5,
        G("[x = 1, x = 3]", "[1, 5, 1, 5]", "maximo absoluto es 5"), 3);
    problema("area", "Area bajo y = x^2 + 1 entre x = 0 y x = 2",
        G("{\"action\":\"calc\",\"cmd\":\"integra(x^2 + 1, x, 0, 2)\"}", "{\"action\":\"final\",\"verdict\":\"El area es {R1} = {A1} unidades cuadradas.\"}"), 2,
        G("14/3 = 4.66666666666667"), 1);
    problema("carbono 14", "El carbono 14 tiene un periodo de semidesintegracion de 5730 anos. ¿Que fraccion queda tras 2000 anos?",
        G("{\"action\":\"calc\",\"cmd\":\"edo(y' = -k*y, y(0) = 1)\"}",
          "{\"action\":\"calc\",\"cmd\":\"k := ln(2)/5730\"}",
          "{\"action\":\"calc\",\"cmd\":\"e^(-k*2000)\"}",
          "{\"action\":\"final\",\"verdict\":\"y = e^(-k t) con k = ln 2 / 5730. Tras 2000 anos queda {A3} (un 78.5 %).\"}"), 4,
        G("y = e^(-k*x)", "0.785"), 2);
    problema("ases", "Sacando 2 cartas de una baraja de 52, ¿probabilidad de que las dos sean ases?",
        G("{\"action\":\"calc\",\"cmd\":\"comb(4, 2)/comb(52, 2)\"}", "{\"action\":\"final\",\"verdict\":\"P = C(4,2)/C(52,2) = {R1}, es decir {A1}.\"}"), 2,
        G("1/221", "0.00452488687782805"), 2);
    problema("caida libre", "Se deja caer una piedra desde 45 m (g = 9.8). ¿Cuanto tarda en llegar al suelo?",
        G("{\"action\":\"calc\",\"cmd\":\"t := sqrt(2*45/9.8)\"}", "{\"action\":\"final\",\"verdict\":\"t = sqrt(2h/g) = {A1} s, unos 3.03 s.\"}"), 2,
        G("3.03045763365663 s"), 1);
    problema("sistema", "Resuelve: x + y + z = 6, 2x - y + z = 3, x + 2y - z = 2",
        G("{\"action\":\"calc\",\"cmd\":\"resuelve([x + y + z = 6, 2x - y + z = 3, x + 2y - z = 2])\"}", "{\"action\":\"final\",\"verdict\":\"Solucion unica: {R1}.\"}"), 2,
        G("[x = 1, y = 2, z = 3]"), 1);
    problema("autobuses", "Tres autobuses salen a la vez cada 12, 18 y 30 minutos. ¿Cuando vuelven a coincidir?",
        G("{\"action\":\"calc\",\"cmd\":\"mcm(12, 18, 30)\"}", "{\"action\":\"final\",\"verdict\":\"Vuelven a coincidir a los {R1} minutos (3 horas).\"}"), 2,
        G("180 minutos"), 1);
    problema("tangente", "Recta tangente a y = x^2 en x = 3",
        G("{\"action\":\"calc\",\"cmd\":\"m := sustituye(deriva(x^2, x), x, 3)\"}",
          "{\"action\":\"calc\",\"cmd\":\"expande(9 + m*(x - 3))\"}",
          "{\"action\":\"final\",\"verdict\":\"Pendiente {R1}; la tangente es y = {R2}.\"}"), 3,
        G("y = 6*x - 9"), 1);
    problema("velocidad", "Pasa 72 km/h a m/s",
        G("{\"action\":\"calc\",\"cmd\":\"72*1000/3600\"}", "{\"action\":\"final\",\"verdict\":\"72 km/h = {R1} m/s.\"}"), 2,
        G("= 20 m/s"), 1);
    problema("media y desviacion", "Notas: 3, 7, 8 y 10. Media y desviacion tipica (muestral).",
        G("{\"action\":\"calc\",\"cmd\":\"(3 + 7 + 8 + 10)/4\"}", "{\"action\":\"calc\",\"cmd\":\"DESVEST(3, 7, 8, 10)\"}",
          "{\"action\":\"final\",\"verdict\":\"Media = {R1}; desviacion tipica muestral = {R2}.\"}"), 3,
        G("Media = 7", "2.94392028877595"), 2);
    problema("caja", "Con una chapa cuadrada de 20 cm se hace una caja cortando un cuadrado de lado x en cada esquina. ¿Que x da el volumen maximo y cuanto vale?",
        G("{\"action\":\"calc\",\"cmd\":\"V(x) := x*(20 - 2x)^2\"}",
          "{\"action\":\"calc\",\"cmd\":\"resuelve(deriva(V(x), x) = 0, x)\"}",
          "{\"action\":\"calc\",\"cmd\":\"V(10/3)\"}",
          "{\"action\":\"final\",\"verdict\":\"V'(x) = 0 da {R2}; x = 10 deja la caja sin base, asi que x = 10/3 cm y el volumen maximo es {R3} cm3.\"}"), 4,
        G("[x = 10/3, x = 10]", "16000/27"), 2);
    problema("monedas", "Lanzo 10 monedas. ¿Probabilidad de exactamente 3 caras?",
        G("{\"action\":\"calc\",\"cmd\":\"comb(10, 3)/2^10\"}", "{\"action\":\"final\",\"verdict\":\"P = C(10,3)/2^10 = {R1} (= {A1}).\"}"), 2,
        G("15/128 = 0.1171875"), 1);
    problema("tiro vertical", "Lanzo una pelota hacia arriba a 20 m/s desde 5 m de altura (g = 9.8). ¿Cuando llega al suelo?",
        G("{\"action\":\"calc\",\"cmd\":\"resuelve(5 + 20t - 4.9t^2 = 0, t)\"}",
          "{\"action\":\"final\",\"verdict\":\"Altura 5 + 20t - 4.9t^2 = 0: soluciones {A1}; la positiva: llega al suelo a los 4.318 s.\"}"), 2,
        G("t = 4.3179503677981", "4.318 s"), 2);
    problema("deposito", "Un deposito de 100 L de agua recibe 2 L/min de salmuera con 0.5 kg/L y pierde 2 L/min. ¿Sal a los 30 min?",
        G("{\"action\":\"calc\",\"cmd\":\"edo(Q' = 1 - Q/50, Q(0) = 0)\"}",
          "{\"action\":\"calc\",\"cmd\":\"edo(Q' = 1 - Q/50, Q(0) = 0, x = 30)\"}",
          "{\"action\":\"final\",\"verdict\":\"Q' = 1 - Q/50 con Q(0) = 0 da {R1}; a los 30 minutos hay {A2} kg de sal.\"}"), 3,
        G("Q = 50 - 50*e^(-x/50)", "22.5594181952987 kg"), 2);
    problema("serie telescopica", "Suma de 1/(n(n+2)) desde n = 1 hasta infinito",
        G("{\"action\":\"calc\",\"cmd\":\"sumatorio(1/(n(n+2)), n, 1, inf)\"}", "{\"action\":\"final\",\"verdict\":\"Es telescopica y suma {R1}.\"}"), 2,
        G("suma 3/4"), 1);
    problema("autovalores", "Autovalores de la matriz [[4,1],[2,3]]",
        G("{\"action\":\"calc\",\"cmd\":\"autovalores([[4,1],[2,3]])\"}", "{\"action\":\"final\",\"verdict\":\"Los autovalores son {R1}.\"}"), 2,
        G("[2, 5]"), 1);
    /* el modelo intenta contestar de memoria: el verificador le obliga a calcular */
    problema("de memoria", "¿Cuanto es 123456789 por 987654321?",
        G("{\"action\":\"final\",\"verdict\":\"Es 121932631112635269.\"}",
          "{\"action\":\"calc\",\"cmd\":\"123456789*987654321\"}",
          "{\"action\":\"final\",\"verdict\":\"Es {R1}.\"}"), 3,
        G("121932631112635269"), 1);
    /* cifra inventada en la respuesta: se devuelve al modelo */
    problema("cifra inventada", "Invierto 10000 euros al 3,5% compuesto 10 anos.",
        G("{\"action\":\"calc\",\"cmd\":\"10000*1.035^10\"}",
          "{\"action\":\"final\",\"verdict\":\"Tendras 14106.12 euros.\"}",
          "{\"action\":\"calc\",\"cmd\":\"redondea(10000*1.035^10, 2)\"}",
          "{\"action\":\"final\",\"verdict\":\"Tendras {A2} euros.\"}"), 4,
        G("Tendras 14105.99 euros"), 1);
    CK(strstr(todos_prompts, "14106.12") && strstr(todos_prompts, "VERIFICADOR"), "el verificador avisa al modelo de la cifra inventada");
    /* expresion mal escrita: el motor da el error y el modelo la corrige */
    problema("error y correccion", "Calcula la integral de 1/(1+x^2) entre 0 y 1 con un problema raro de nombres",
        G("{\"action\":\"calc\",\"cmd\":\"integra(1/(1+x^2), x, 0, 1\"}",
          "{\"action\":\"calc\",\"cmd\":\"integra(1/(1+x^2), x, 0, 1)\"}",
          "{\"action\":\"final\",\"verdict\":\"La integral vale {R2} (aprox {A2}).\"}"), 3,
        G("pi/4 (aprox 0.785398163397448)"), 1);
    /* sin modelo: los calculos que haya quedan dichos */
    ok_esperado = 0;
    problema("sin modelo", "Un problema largo de un tanque que se llena con dos grifos de 3 y 5 horas", G("{\"action\":\"calc\",\"cmd\":\"1/(1/3 + 1/5)\"}"), 1,
        G("1/(1/3 + 1/5)  ->  15/8"), 1);
    ok_esperado = 1;
    printf("el matematico: %d/%d bien\n", n - fallos, n);
    return fallos ? 1 : 0;
}
