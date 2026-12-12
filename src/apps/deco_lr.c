/* SOMA_731_DECONSTRUCTOR: el procesador de la Game Boy (Sharp SM83, el "LR35902"), en las dos direcciones: de bytes a ensamblador y
 * de ensamblador a bytes. Una sola tabla de plantillas para las dos cosas, asi lo que se escribe es justo lo que se vuelve a leer.
 *
 * Sintaxis (la de RGBDS, en minusculas): "ld a, [hl+]", "jr nz, Etiqueta", "ldh [$FF80], a", "ld hl, sp+5", "add sp, -3",
 * "bit 7, [hl]", "rst $38". Los numeros: $hex, %binario o decimal; los operandos de salto o de 16 bits pueden ser etiquetas
 * (con +n o -n). Los codigos que no existen (D3, DB, DD, E3, E4, EB, EC, ED, F4, FC, FD) y STOP con algo que no sea 00 detras
 * no tienen instruccion: el desensamblador los deja como datos (db).
 *
 * Plantillas: %b un byte, %w dos (little endian), %r salto relativo (el destino), %h un byte de la pagina FF (se escribe $FFxx),
 * %s un byte con signo (+n o -n). Puro, sin memoria dinamica: se prueba en el anfitrion (tests/test_deco_731.c). */
#include "deco.h"

static const char *const P[256] = {
    "nop", "ld bc, %w", "ld [bc], a", "inc bc", "inc b", "dec b", "ld b, %b", "rlca",
    "ld [%w], sp", "add hl, bc", "ld a, [bc]", "dec bc", "inc c", "dec c", "ld c, %b", "rrca",
    "stop", "ld de, %w", "ld [de], a", "inc de", "inc d", "dec d", "ld d, %b", "rla",
    "jr %r", "add hl, de", "ld a, [de]", "dec de", "inc e", "dec e", "ld e, %b", "rra",
    "jr nz, %r", "ld hl, %w", "ld [hl+], a", "inc hl", "inc h", "dec h", "ld h, %b", "daa",
    "jr z, %r", "add hl, hl", "ld a, [hl+]", "dec hl", "inc l", "dec l", "ld l, %b", "cpl",
    "jr nc, %r", "ld sp, %w", "ld [hl-], a", "inc sp", "inc [hl]", "dec [hl]", "ld [hl], %b", "scf",
    "jr c, %r", "add hl, sp", "ld a, [hl-]", "dec sp", "inc a", "dec a", "ld a, %b", "ccf",
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                   /* 40-7F: ld r, r (y halt), se hacen abajo */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                   /* 80-BF: aritmetica con r */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    "ret nz", "pop bc", "jp nz, %w", "jp %w", "call nz, %w", "push bc", "add a, %b", "rst $00",
    "ret z", "ret", "jp z, %w", 0, "call z, %w", "call %w", "adc a, %b", "rst $08",
    "ret nc", "pop de", "jp nc, %w", 0, "call nc, %w", "push de", "sub a, %b", "rst $10",
    "ret c", "reti", "jp c, %w", 0, "call c, %w", 0, "sbc a, %b", "rst $18",
    "ldh [%h], a", "pop hl", "ldh [c], a", 0, 0, "push hl", "and a, %b", "rst $20",
    "add sp, %s", "jp hl", "ld [%w], a", 0, 0, 0, "xor a, %b", "rst $28",
    "ldh a, [%h]", "pop af", "ldh a, [c]", "di", 0, "push af", "or a, %b", "rst $30",
    "ld hl, sp%s", "ld sp, hl", "ld a, [%w]", "ei", 0, 0, "cp a, %b", "rst $38",
};
static const char *const R8[8] = { "b", "c", "d", "e", "h", "l", "[hl]", "a" };
static const char *const ALU[8] = { "add a, ", "adc a, ", "sub a, ", "sbc a, ", "and a, ", "xor a, ", "or a, ", "cp a, " };
static const char *const ROT[8] = { "rlc ", "rrc ", "rl ", "rr ", "sla ", "sra ", "swap ", "srl " };

static uint32_t sl(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void pon(char *o, uint32_t cap, uint32_t *k, const char *s) { while (*s && *k + 1 < cap) o[(*k)++] = *s++; if (cap) o[*k < cap ? *k : cap - 1] = 0; }
static void hex(char *o, uint32_t cap, uint32_t *k, uint32_t v, int dig)
{
    char t[12]; int n = 0; t[n++] = '$';
    for (int i = dig - 1; i >= 0; i--) t[n++] = "0123456789ABCDEF"[(v >> (i * 4)) & 15];
    t[n] = 0; pon(o, cap, k, t);
}
static void dec(char *o, uint32_t cap, uint32_t *k, int32_t v, int signo)
{
    char t[16]; int n = 0, neg = v < 0; uint32_t u = neg ? (uint32_t)-v : (uint32_t)v;
    char r[12]; int m = 0; do { r[m++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (neg) t[n++] = '-'; else if (signo) t[n++] = '+';
    while (m) t[n++] = r[--m];
    t[n] = 0; pon(o, cap, k, t);
}

/* la plantilla de un codigo (con CB delante si cb); en t (40 bytes). 0 si no hay instruccion */
static int plantilla(int cb, uint8_t op, char *t)
{
    uint32_t k = 0; t[0] = 0;
    if (cb) {
        int r = op & 7, y = (op >> 3) & 7;
        if (op < 0x40) { pon(t, 40, &k, ROT[y]); pon(t, 40, &k, R8[r]); }
        else { pon(t, 40, &k, op < 0x80 ? "bit " : op < 0xC0 ? "res " : "set "); char d[3] = { (char)('0' + y), 0, 0 }; pon(t, 40, &k, d); pon(t, 40, &k, ", "); pon(t, 40, &k, R8[r]); }
        return 1;
    }
    if (op == 0x76) { pon(t, 40, &k, "halt"); return 1; }
    if (op >= 0x40 && op < 0x80) { pon(t, 40, &k, "ld "); pon(t, 40, &k, R8[(op >> 3) & 7]); pon(t, 40, &k, ", "); pon(t, 40, &k, R8[op & 7]); return 1; }
    if (op >= 0x80 && op < 0xC0) { pon(t, 40, &k, ALU[(op >> 3) & 7]); pon(t, 40, &k, R8[op & 7]); return 1; }
    if (!P[op]) return 0;
    pon(t, 40, &k, P[op]);
    return 1;
}
static int largo_plantilla(const char *t, int cb)
{
    int n = cb ? 2 : 1;
    for (; *t; t++) if (*t == '%') { char c = t[1]; n += c == 'w' ? 2 : 1; }
    return n;
}

int lr_largo(const uint8_t *p, uint32_t n)
{
    if (!n) return 0;
    char t[40];
    if (p[0] == 0xCB) return n >= 2 ? 2 : 0;
    if (!plantilla(0, p[0], t)) return 0;
    if (p[0] == 0x10) return n >= 2 && p[1] == 0 ? 2 : 0;           /* stop lleva un 00 detras */
    int l = largo_plantilla(t, 0);
    return (uint32_t)l <= n ? l : 0;
}

int lr_dis(const uint8_t *p, uint32_t n, uint16_t pc, char *o, uint32_t cap, deco_etiq_fn et, void *ctx)
{
    int l = lr_largo(p, n);
    if (!l) return 0;
    char t[40]; int cb = p[0] == 0xCB;
    plantilla(cb, cb ? p[1] : p[0], t);
    uint32_t k = 0; if (cap) o[0] = 0;
    const uint8_t *a = p + (cb ? 2 : 1);
    for (const char *s = t; *s; s++) {
        if (*s != '%') { char c[2] = { *s, 0 }; pon(o, cap, &k, c); continue; }
        char f = *++s;
        if (f == 'b') hex(o, cap, &k, a[0], 2);
        else if (f == 'h') hex(o, cap, &k, 0xFF00u | a[0], 4);
        else if (f == 's') dec(o, cap, &k, (int8_t)a[0], 1);
        else if (f == 'w' || f == 'r') {
            uint16_t v = f == 'w' ? (uint16_t)(a[0] | a[1] << 8) : (uint16_t)(pc + 2 + (int8_t)a[0]);
            int salto = f == 'r' || t[0] == 'j' || t[0] == 'c';          /* jp, jr, call: el destino es codigo */
            const char *e = et ? et(ctx, v, salto) : 0;
            if (e) pon(o, cap, &k, e); else hex(o, cap, &k, v, 4);
        }
    }
    if (p[0] == 0x10) { /* stop: el 00 va implicito */ }
    return l;
}

int lr_flujo(const uint8_t *p, uint32_t n, uint16_t pc, uint16_t *destino)
{
    int l = lr_largo(p, n);
    if (!l) return DECO_FL_FIN;
    uint8_t op = p[0];
    if (op == 0xC3) { *destino = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_SALTO; }
    if (op == 0x18) { *destino = (uint16_t)(pc + 2 + (int8_t)p[1]); return DECO_FL_SALTO; }
    if (op == 0xC2 || op == 0xCA || op == 0xD2 || op == 0xDA) { *destino = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_SI; }
    if (op == 0x20 || op == 0x28 || op == 0x30 || op == 0x38) { *destino = (uint16_t)(pc + 2 + (int8_t)p[1]); return DECO_FL_SI; }
    if (op == 0xCD || op == 0xC4 || op == 0xCC || op == 0xD4 || op == 0xDC) { *destino = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_LLAMA; }
    if ((op & 0xC7) == 0xC7) { *destino = (uint16_t)(op & 0x38); return DECO_FL_LLAMA; }
    if (op == 0xC9 || op == 0xD9 || op == 0xE9) return DECO_FL_FIN;
    if (op == 0xC0 || op == 0xC8 || op == 0xD0 || op == 0xD8) return DECO_FL_SIGUE;
    if (op == 0x76 || op == 0x10) return DECO_FL_SIGUE;
    return DECO_FL_SIGUE;
}

/* ---------------------------------------------------------------- ensamblar */
static int es_esp(char c) { return c == ' ' || c == '\t'; }
static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int reservada(const char *s, uint32_t n)
{
    static const char *const R[] = { "a", "b", "c", "d", "e", "h", "l", "af", "bc", "de", "hl", "sp", "nz", "z", "nc", "hl+", "hl-", "hli", "hld", 0 };
    for (int i = 0; R[i]; i++) { uint32_t m = sl(R[i]); if (m != n) continue; uint32_t j = 0; while (j < n && minus(s[j]) == R[i][j]) j++; if (j == n) return 1; }
    return 0;
}
/* lee una expresion: numero o etiqueta, con +n/-n detras. Avanza *s; 0 bien */
int deco_expr(const char **ps, deco_sim_fn sim, void *ctx, int32_t *v, int *sin_resolver)
{
    const char *s = *ps; int32_t acc = 0; int primero = 1, signo = 1;
    while (es_esp(*s)) s++;
    for (;;) {
        while (es_esp(*s)) s++;
        if (*s == '+' || *s == '-') { signo = *s == '-' ? -1 : 1; s++; while (es_esp(*s)) s++; }
        else if (!primero) break;
        int32_t x = 0;
        if (*s == '$') { s++; int d = 0; while (1) { int c = minus(*s); int h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (h < 0) break; x = (int32_t)((uint32_t)x * 16u + (uint32_t)h); /* SOMA_734: $FFFF0000 de 32 bits sin desbordar */ s++; d++; } if (!d) return -1; }
        else if (*s == '%') { s++; int d = 0; while (*s == '0' || *s == '1') { x = (int32_t)((uint32_t)x * 2u + (uint32_t)(*s - '0')); s++; d++; } if (!d) return -1; }
        else if (*s >= '0' && *s <= '9') { while (*s >= '0' && *s <= '9') { x = (int32_t)((uint32_t)x * 10u + (uint32_t)(*s - '0')); s++; } }
        else if ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || *s == '_' || *s == '.') {
            const char *a = s; while ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '.') s++;
            if (reservada(a, (uint32_t)(s - a))) return -1;
            char nm[64]; uint32_t n = (uint32_t)(s - a); if (n >= sizeof nm) return -1;
            for (uint32_t i = 0; i < n; i++) nm[i] = a[i];
            nm[n] = 0;
            if (!sim || sim(ctx, nm, &x)) { if (sin_resolver) *sin_resolver = 1; x = 0; }
        }
        else return -1;
        acc = (int32_t)((uint32_t)acc + (signo < 0 ? 0u - (uint32_t)x : (uint32_t)x)); primero = 0; signo = 1;
    }
    *v = acc; *ps = s;
    return 0;
}
/* las 512 plantillas, ya hechas: la palabra (ld, jr...) y los operandos sin espacios ("a,[hl+]"), agrupadas por palabra */
struct pl { char m[6]; char ops[20]; uint8_t cb, op; };
static struct pl PL[512]; static uint16_t NPL;
struct grupo { char m[6]; uint16_t desde, n; };
static struct grupo GR[64]; static int NGR, PL_LISTO;
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void prepara(void)
{
    if (PL_LISTO) return;
    NPL = 0; NGR = 0;
    /* por palabra: se recorre la tabla una vez por cada palabra nueva, en orden de aparicion */
    static struct pl tmp[512]; uint16_t nt = 0;
    for (int cb = 0; cb < 2; cb++)
        for (int op = 0; op < 256; op++) {
            char t[40]; if (!plantilla(cb, (uint8_t)op, t) || (!cb && op == 0xCB)) continue;
            struct pl *q = &tmp[nt++]; q->cb = (uint8_t)cb; q->op = (uint8_t)op;
            int i = 0; while (t[i] && t[i] != ' ' && i < 5) { q->m[i] = t[i]; i++; } q->m[i] = 0;
            int k = 0; for (const char *s = t + i; *s && k < 19; s++) if (*s != ' ') q->ops[k++] = *s;
            q->ops[k] = 0;
        }
    for (uint16_t i = 0; i < nt; i++) {
        int g = -1; for (int j = 0; j < NGR; j++) if (igual(GR[j].m, tmp[i].m)) { g = j; break; }
        if (g >= 0) continue;
        if (NGR >= 64) break;
        struct grupo *G = &GR[NGR++]; int k = 0; while ((G->m[k] = tmp[i].m[k]) != 0) k++;
        G->desde = NPL; G->n = 0;
        for (uint16_t j = i; j < nt; j++) if (igual(tmp[j].m, tmp[i].m)) { PL[NPL++] = tmp[j]; G->n++; }
    }
    PL_LISTO = 1;
}
/* compara los operandos (sin espacios) con los de una plantilla; deja los valores. 0 si encaja */
static int encaja(const char *t, const char *l, deco_sim_fn sim, void *ctx, int32_t *val, char *tipo, int *nval, int *sinres)
{
    *nval = 0;
    while (*t) {
        if (*t == '%') {
            char f = t[1]; t += 2;
            if (f == 's' && *l != '+' && *l != '-') return -1;
            int32_t v; if (deco_expr(&l, sim, ctx, &v, sinres)) return -1;
            val[*nval] = v; tipo[*nval] = f; (*nval)++;
            continue;
        }
        if (minus(*l) != *t) return -1;
        l++; t++;
    }
    return *l ? -1 : 0;
}
/* una linea (sin etiqueta ni comentario) -> bytes. Devuelve el tamano, 0 si no es una instruccion; *err si encaja pero no cabe */
int lr_ensambla(const char *l, uint16_t pc, deco_sim_fn sim, void *ctx, uint8_t *o, const char **err)
{
    if (err) *err = 0;
    prepara();
    while (es_esp(*l)) l++;
    char m[8]; int i = 0; while (l[i] && !es_esp(l[i]) && i < 7) { m[i] = (char)minus(l[i]); i++; } m[i] = 0;
    if (l[i] && !es_esp(l[i])) return 0;
    char ops[160]; int k = 0;                                           /* los operandos, sin espacios */
    for (const char *s = l + i; *s && k < 159; s++) if (!es_esp(*s)) ops[k++] = *s;
    ops[k] = 0;
    for (int g = 0; g < NGR; g++) {
        if (!igual(GR[g].m, m)) continue;
        for (uint16_t j = GR[g].desde; j < GR[g].desde + GR[g].n; j++) {
            const struct pl *q = &PL[j];
            int32_t v[2]; char ti[2]; int nv = 0, sr = 0;
            if (encaja(q->ops, ops, sim, ctx, v, ti, &nv, &sr)) continue;
            int n = 0;
            if (q->cb) o[n++] = 0xCB;
            o[n++] = q->op;
            for (int x = 0; x < nv; x++) {
                int32_t y = v[x];
                switch (ti[x]) {
                case 'b': if (!sr && (y < -128 || y > 255) && err) *err = "el numero no cabe en un byte"; o[n++] = (uint8_t)y; break;
                case 'h': if (!sr && !((y >= 0xFF00 && y <= 0xFFFF) || (y >= 0 && y <= 0xFF)) && err) *err = "ldh solo llega a $FF00-$FFFF"; o[n++] = (uint8_t)y; break;
                case 's': if (!sr && (y < -128 || y > 127) && err) *err = "el desplazamiento no cabe (-128..127)"; o[n++] = (uint8_t)y; break;
                case 'w': if (!sr && (y < -32768 || y > 65535) && err) *err = "el numero no cabe en 16 bits"; o[n++] = (uint8_t)y; o[n++] = (uint8_t)(y >> 8); break;
                case 'r': { int32_t d = y - (int32_t)(uint16_t)(pc + 2); if (!sr && (d < -128 || d > 127) && err) *err = "el salto jr esta demasiado lejos (usa jp)"; o[n++] = (uint8_t)d; break; }
                }
            }
            if (!q->cb && q->op == 0x10) o[n++] = 0;                    /* stop 00 */
            return n;
        }
        return 0;
    }
    return 0;
}
