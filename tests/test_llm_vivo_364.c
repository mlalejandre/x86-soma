/* SOMA_364_CHAT_VIVO: el decodificador del streaming (src/agent/llm_vivo.c): HTTP chunked partido en cualquier sitio, eventos SSE
 * de OpenAI/llama-server, Claude y Gemini, razonamiento aparte y dentro de <think>, respuestas JSON normales y errores. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "llm_vivo.h"

static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static char T[8192], P[8192], L[4096];
static struct lv_res R;
static int dec(int fmt, const char *raw, uint32_t len, int cab, int fin)
{
    memset(&R, 0, sizeof R); R.txt = T; R.tcap = sizeof T; R.pen = P; R.pcap = sizeof P; R.lin = L; R.lcap = sizeof L;
    return lv_sse(fmt, raw, len, cab, fin, &R);
}
/* el cuerpo en chunked con trozos de `k` bytes */
static uint32_t chunked(char *o, const char *cab, const char *body, uint32_t k)
{
    uint32_t p = (uint32_t)sprintf(o, "%s", cab), bl = (uint32_t)strlen(body);
    for (uint32_t i = 0; i < bl; i += k) { uint32_t c = bl - i < k ? bl - i : k; p += (uint32_t)sprintf(o + p, "%x\r\n", c); memcpy(o + p, body + i, c); p += c; o[p++] = '\r'; o[p++] = '\n'; }
    p += (uint32_t)sprintf(o + p, "0\r\n\r\n");
    return p;
}

int main(void)
{
    const char *CAB = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nTransfer-Encoding: chunked\r\n\r\n";
    const char *OA =
        "data: {\"choices\":[{\"index\":0,\"delta\":{\"role\":\"assistant\",\"content\":null}}]}\n\n"
        "data: {\"choices\":[{\"index\":0,\"delta\":{\"reasoning_content\":\"Pienso \\u00e1\"}}]}\n\n"
        "data: {\"choices\":[{\"index\":0,\"delta\":{\"reasoning_content\":\" mucho\"}}]}\n\n"
        "data: {\"choices\":[{\"index\":0,\"delta\":{\"content\":\"Hola, \"}}]}\n\n"
        "data: {\"choices\":[{\"index\":0,\"delta\":{\"content\":\"mundo \\\"\\n\\ud83d\\ude00\"}}]}\n\n"
        "data: [DONE]\n\n";
    static char raw[65536];
    for (uint32_t k = 1; k <= 64; k = k * 2 + 1) {
        uint32_t len = chunked(raw, CAB, OA, k);
        int ok = 1;
        for (uint32_t cut = 0; cut <= len; cut += 7) {          /* cualquier punto de corte: nunca basura, siempre un prefijo */
            int r = dec(LV_OPENAI, raw, cut, 1, 0);
            if (r > 0 && (strncmp(T, "Hola, mundo \"\n\xF0\x9F\x98\x80", R.tn) || strncmp(P, "Pienso \xC3\xA1 mucho", R.pn))) { ok = 0; printf("  corte %u: [%s] [%s]\n", cut, T, P); break; }
        }
        CK(ok, "openai chunked de %u: prefijos correctos en cualquier corte", k);
        CK(dec(LV_OPENAI, raw, len, 1, 1) == 1 && !strcmp(T, "Hola, mundo \"\n\xF0\x9F\x98\x80") && !strcmp(P, "Pienso \xC3\xA1 mucho") && R.eventos == 5, "openai completo (chunk %u): [%s] [%s] %d", k, T, P, R.eventos);
    }
    /* sin chunked y sin cabeceras (el cuerpo final, ya descodificado por el cliente HTTP) */
    CK(dec(LV_OPENAI, OA, (uint32_t)strlen(OA), 0, 1) == 1 && !strcmp(T, "Hola, mundo \"\n\xF0\x9F\x98\x80"), "openai sin cabeceras");
    /* <think> dentro del texto */
    const char *TH = "data: {\"choices\":[{\"delta\":{\"content\":\"<think>\\nprimero esto\"}}]}\n"
                     "data: {\"choices\":[{\"delta\":{\"content\":\" y luego</think>\\n\\nLa respuesta\"}}]}\n";
    CK(dec(LV_OPENAI, TH, (uint32_t)strlen(TH), 0, 1) == 1 && !strcmp(T, "La respuesta") && !strcmp(P, "\nprimero esto y luego"), "think: [%s] [%s]", T, P);
    { uint32_t k = (uint32_t)(strchr(TH, '\n') - TH) + 1;
      CK(dec(LV_OPENAI, TH, k, 0, 0) == 1 && R.tn == 0 && !strcmp(P, "\nprimero esto"), "think a medias: todo al razonamiento [%s] [%s]", T, P); }
    /* Claude */
    const char *CL = "event: message_start\ndata: {\"type\":\"message_start\",\"message\":{\"content\":[]}}\n\n"
                     "event: content_block_delta\ndata: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"thinking_delta\",\"thinking\":\"Hmm\"}}\n\n"
                     "event: content_block_delta\ndata: {\"type\":\"content_block_delta\",\"index\":1,\"delta\":{\"type\":\"text_delta\",\"text\":\"Buenas\"}}\n\n"
                     "event: content_block_delta\ndata: {\"type\":\"content_block_delta\",\"index\":1,\"delta\":{\"type\":\"text_delta\",\"text\":\" tardes\"}}\n\n"
                     "event: message_stop\ndata: {\"type\":\"message_stop\"}\n\n";
    CK(dec(LV_CLAUDE, CL, (uint32_t)strlen(CL), 0, 1) == 1 && !strcmp(T, "Buenas tardes") && !strcmp(P, "Hmm"), "claude: [%s] [%s]", T, P);
    /* Gemini (con partes de pensamiento) */
    const char *GE = "data: {\"candidates\": [{\"content\": {\"parts\": [{\"text\": \"Analizo\",\"thought\": true}],\"role\": \"model\"}}]}\r\n\r\n"
                     "data: {\"candidates\": [{\"content\": {\"parts\": [{\"text\": \"Uno\"},{\"text\": \" y dos\"}],\"role\": \"model\"}}]}\r\n\r\n";
    CK(dec(LV_GEMINI, GE, (uint32_t)strlen(GE), 0, 1) == 1 && !strcmp(T, "Uno y dos") && !strcmp(P, "Analizo"), "gemini: [%s] [%s]", T, P);
    /* el servidor no hizo streaming: JSON normal */
    const char *JS = "HTTP/1.1 200 OK\r\nContent-Length: 20\r\n\r\n  {\"choices\":[]}";
    CK(dec(LV_OPENAI, JS, (uint32_t)strlen(JS), 1, 1) == 0, "json normal: 0");
    CK(dec(LV_OPENAI, "HTTP/1.1 200 OK\r\nX: y\r\n", 23, 1, 0) == -1, "sin cuerpo aun: -1");
    /* error dentro del streaming */
    const char *ER = "data: {\"error\":{\"message\":\"cuota agotada\",\"type\":\"x\"}}\n\n";
    CK(dec(LV_OPENAI, ER, (uint32_t)strlen(ER), 0, 1) == 1 && !strcmp(R.err, "cuota agotada") && R.tn == 0, "error: [%s]", R.err);
    /* el motor local: texto acumulado */
    { char t2[64], p2[64]; struct lv_res q; memset(&q, 0, sizeof q); q.txt = t2; q.tcap = sizeof t2; q.pen = p2; q.pcap = sizeof p2;
      lv_think("<think>a b</think> Hola", 23, &q); CK(!strcmp(t2, "Hola") && !strcmp(p2, "a b"), "local think: [%s] [%s]", t2, p2);
      memset(&q, 0, sizeof q); q.txt = t2; q.tcap = sizeof t2; q.pen = p2; q.pcap = sizeof p2; t2[0] = p2[0] = 0;
      lv_think("<thi", 4, &q); CK(q.tn == 0 && q.pn == 0, "local: '<thi' aun no se ensena");
      memset(&q, 0, sizeof q); q.txt = t2; q.tcap = sizeof t2; q.pen = p2; q.pcap = sizeof p2;
      lv_think("Sin pensar", 10, &q); CK(!strcmp(t2, "Sin pensar") && q.pn == 0, "local sin think"); }
    /* cuerpo con "stream":true */
    { char b[64] = "{\"model\":\"x\",\"messages\":[]}"; uint32_t l = (uint32_t)strlen(b);
      CK(lv_pide_stream(b, &l, sizeof b) == 0 && !strcmp(b, "{\"stream\":true,\"model\":\"x\",\"messages\":[]}") && l == strlen(b), "pide stream: %s", b);
      char c2[20] = "{\"a\":1}"; uint32_t l2 = 7; CK(lv_pide_stream(c2, &l2, sizeof c2) != 0, "sin sitio: no se toca"); }
    /* bufer de salida pequeno: se corta sin desbordar */
    { char t3[8]; struct lv_res q; memset(&q, 0, sizeof q); q.txt = t3; q.tcap = sizeof t3; q.lin = L; q.lcap = sizeof L;
      CK(lv_sse(LV_OPENAI, OA, (uint32_t)strlen(OA), 0, 1, &q) == 1 && strlen(t3) == 7 && q.pn == 0, "salida pequena: [%s]", t3); }
    printf("test_llm_vivo_364: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
