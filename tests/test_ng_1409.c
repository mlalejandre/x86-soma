/* SOMA_1409_NEOSCRIPT: el compilador de NeoScript (neo_ns.c). Los programas se compilan, se montan con neo_ens.c y se ejecutan en el 68000 de SOMA;
 * lo que escriben tiene que ser lo que dicen las reglas del lenguaje, calculado aparte (tests/asm/ng_1409_hace.py). Ademas: los errores, con su
 * linea; lo que cuesta cada rutina tipica de un juego frente a la escrita a mano; y fuentes estropeados al azar.
 *   uso: test_ng_1409 [archivo.ns]   con un archivo, lo ejecuta y escribe lo que sale (para ng_1409_hace.py --busca) */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "neo_ns.h"
#include "md_m68k.h"
#include "ng_ns_1409.h"
static int n_ck, malos;
static void ck(int ok, int lin, const char *f, ...) { n_ck++; if (ok) return; malos++; va_list a; va_start(a, f); printf("FALLO %s:%d: ", __FILE__, lin); vprintf(f, a); va_end(a); printf("\n"); }
#define CK(c, ...) ck((c) != 0, __LINE__, __VA_ARGS__)
void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }

/* ---- los archivos: x.ns, lo generado y el arranque; pal.png no hace falta */
static const char *g_ns, *g_gen; static int g_nsn;
static const char BASE[] = "        seccion p\n        org     0\n        dc.l    $10F300,arranca\n        rept    62\n        dc.l    fallo\n        endr\n        org     $200\narranca: jsr    _inicia\n        jsr     principal\n        move.w  #1,$F00020\nfallo:  move.w  #2,$F00020\n.q:     bra     .q\n";
static int lee(void *c, const char *r, uint8_t **d)
{
    (void)c; const char *t = 0; int n = 0; if (!strcmp(r, "x.ns")) { t = g_ns; n = g_nsn; } else if (!strcmp(r, "base.asm")) { t = BASE; n = (int)sizeof BASE - 1; } else if (!strcmp(r, "gen.asm")) { t = g_gen; n = (int)strlen(t); } else if (!strcmp(r, "otro.ns")) { t = "def doble(a: i16) -> i16:\n    return a * 2\n"; n = (int)strlen(t); }
    if (!t) return -1;
    *d = malloc((size_t)n + 1); memcpy(*d, t, (size_t)n); return n;
}
static const struct deco_es ES = { 0, 0, lee, 0, 0, 0 };
/* ---- el procesador */
static uint8_t M[1 << 24]; static struct m68k C; static int fin; static long ciclos, desde, mide[16]; static int n_mide; static int32_t sale[2000]; static int n_sale; static uint16_t alta;
static uint8_t l8(void *c, uint32_t a) { (void)c; return M[a & 0xFFFFFF]; }
static uint16_t l16(void *c, uint32_t a) { (void)c; a &= 0xFFFFFE; return (uint16_t)(M[a] << 8 | M[a + 1]); }
static void e8(void *c, uint32_t a, uint8_t v) { (void)c; M[a & 0xFFFFFF] = v; }
static void e16(void *c, uint32_t a, uint16_t v)
{
    (void)c; a &= 0xFFFFFE; M[a] = (uint8_t)(v >> 8); M[a + 1] = (uint8_t)v;
    if (a == 0xF00000) alta = v; else if (a == 0xF00002 && n_sale < 2000) sale[n_sale++] = (int32_t)((uint32_t)alta << 16 | v); else if (a == 0xF00010) desde = ciclos; else if (a == 0xF00012 && n_mide < 16) mide[n_mide++] = ciclos - desde - 20; else if (a == 0xF00020 && !fin) fin = v;
}
static char texto_err[4000]; static uint32_t pila0;
static int monta(const char *ns, int n)                                  /* 0 bien; 1 no compila; 2 no monta */
{
    g_ns = ns; g_nsn = n; struct ns_res r; int x = ns_compila(&ES, "x.ns", 0, 0, 0, &r); snprintf(texto_err, sizeof texto_err, "%s", r.err.d ? r.err.d : "");
    CK((x == 0) == (r.nerr == 0) && (x != DECO_E_ENSAMBLA || r.err.n), "errores: %d, %d", x, r.nerr);
    if (x) { ns_libera(&r); return 1; }
    size_t gn = r.sal.n + 100; char *g = malloc(gn); snprintf(g, gn, "        include \"base.asm\"\n%s", r.sal.d); g_gen = g; struct nens_res m; x = nens_monta(&ES, "gen.asm", 0, 0, &m);
    if (!x) { memset(M, 0, sizeof M); memcpy(M, m.neo + 4096, m.p > 1 << 20 ? 1 << 20 : m.p); } else snprintf(texto_err, sizeof texto_err, "%s", m.err.d ? m.err.d : "?");
    nens_libera(&m); ns_libera(&r); free(g); g_gen = 0; return x ? 2 : 0;
}
static int ejecuta(void) { memset(&C, 0, sizeof C); C.lee8 = l8; C.lee16 = l16; C.esc8 = e8; C.esc16 = e16; fin = n_sale = n_mide = 0; ciclos = 0; m68k_reinicia(&C); pila0 = C.a[7]; for (long i = 0; i < 40000000 && !fin; i++) ciclos += m68k_paso(&C); return fin == 1 && C.a[7] == pila0; }

/* ---- lo que cuesta: la rutina en NeoScript y la misma en ensamblador, con lo que haria cualquiera a mano */
static const char BANCO[] =
    "INI: u16 at 0xF00010\nFIN: u16 at 0xF00012\nOUT: i32 at 0xF00000\n"
    "struct Obj:\n    x: fix, y: fix, vx: fix, vy: fix\n    viva: u8, tipo: u8\n    casilla: u16\n"
    "objs: Obj[32]\nlista: u16[200]\norigen: u8[256]\ndestino: u8[256]\nsenos: const i16[64] = [int(sen(i * 4) * 256) for i in range(64)]\nDATO: u16 at 0xE00002\n"
    "def mueve():\n    for o in objs:\n        if o.viva:\n            o.x += o.vx\n            o.y += o.vy\n            if o.x < 0 or o.x > 320:\n                o.viva = 0\n"
    "def choques(px: i16, py: i16) -> i16:\n    n = 0\n    for o in objs:\n        if o.viva and abs(int(o.x) - px) < 16 and abs(int(o.y) - py) < 16:\n            n += 1\n    return n\n"
    "def prepara():\n    p = ptr[u16](&lista)\n    for i in range(32):\n        if objs[i].viva:\n            p[0] = int(objs[i].x) << 7\n            p[1] = (496 - int(objs[i].y)) << 7 | 2\n            p[2] = objs[i].casilla\n            p += 3\n    p[0] = 0\n"
    "def vuelca():\n    for v in lista:\n        DATO = v\n"
    "def desempaqueta(d: ptr[u8], s: ptr[u8], n: u16):\n    while n:\n        c = s[0]\n        s += 1\n        if c & 0x80:\n            v = s[0]\n            s += 1\n            for i in range(c & 0x7F):\n                d[0] = v\n                d += 1\n        else:\n            for i in range(c):\n                d[0] = s[0]\n                s += 1\n                d += 1\n        n -= 1\n"
    "def onda() -> i32:\n    t: i32 = 0\n    for i in range(64):\n        t += senos[i]\n    return t\n"
    "asm:\n"
    "    m_mueve: lea objs,a0\n        moveq #31,d2\n    .l: tst.b 16(a0)\n        beq .n\n        move.l (a0),d0\n        add.l 8(a0),d0\n        move.l d0,(a0)\n        move.l 12(a0),d1\n        add.l d1,4(a0)\n        tst.l d0\n        bmi .f\n        cmp.l #320<<16,d0\n        ble .n\n    .f: clr.b 16(a0)\n    .n: lea 20(a0),a0\n        dbra d2,.l\n        rts\n"
    "    m_choques: movem.l d3-d4,-(sp)\n        lea objs,a0\n        moveq #31,d2\n        moveq #0,d3\n    .l: tst.b 16(a0)\n        beq .n\n        move.w (a0),d4\n        sub.w d0,d4\n        add.w #15,d4\n        cmp.w #30,d4\n        bhi .n\n        move.w 4(a0),d4\n        sub.w d1,d4\n        add.w #15,d4\n        cmp.w #30,d4\n        bhi .n\n        addq.w #1,d3\n    .n: lea 20(a0),a0\n        dbra d2,.l\n        move.w d3,d0\n        movem.l (sp)+,d3-d4\n        rts\n"
    "    m_prepara: lea lista,a1\n        lea objs,a0\n        moveq #31,d2\n    .l: tst.b 16(a0)\n        beq .n\n        move.w (a0),d0\n        lsl.w #7,d0\n        move.w d0,(a1)+\n        move.w #496,d0\n        sub.w 4(a0),d0\n        lsl.w #7,d0\n        addq.w #2,d0\n        move.w d0,(a1)+\n        move.w 18(a0),(a1)+\n    .n: lea 20(a0),a0\n        dbra d2,.l\n        clr.w (a1)\n        rts\n"
    "    m_vuelca: lea lista,a0\n        lea $E00002,a1\n        move.w #199,d0\n    .l: move.w (a0)+,(a1)\n        dbra d0,.l\n        rts\n"
    "    m_desempaqueta: movem.l d3,-(sp)\n        bra .q\n    .g: moveq #0,d1\n        move.b (a1)+,d1\n        bpl .c\n        and.w #$7F,d1\n        move.b (a1)+,d2\n        bra .r\n    .s: move.b d2,(a0)+\n    .r: dbra d1,.s\n        bra .q\n    .t: move.b (a1)+,(a0)+\n    .c: dbra d1,.t\n    .q: dbra d0,.g\n        movem.l (sp)+,d3\n        rts\n"
    "    m_onda: lea senos,a0\n        moveq #63,d1\n        moveq #0,d0\n    .l: move.w (a0)+,a1\n        add.l a1,d0\n        dbra d1,.l\n        rts\n"
    "extern def m_mueve()\nextern def m_choques(px: i16, py: i16) -> i16\nextern def m_prepara()\nextern def m_vuelca()\nextern def m_desempaqueta(d: ptr[u8], s: ptr[u8], n: u16)\nextern def m_onda() -> i32\n"
    "def pon():\n    for i, o in enumerate(objs):\n        o.viva = 1 if i % 5 else 0\n        o.x = i * 9\n        o.y = i * 5\n        o.vx = 1.5\n        o.vy = -0.25\n        o.casilla = i\n    for i in range(0, 60, 6):\n        origen[i] = 0x90\n        origen[i + 1] = i\n        origen[i + 2] = 3\n"
    "def principal():\n"
    "    pon()\n    INI = 1\n    mueve()\n    FIN = 1\n    pon()\n    INI = 1\n    m_mueve()\n    FIN = 1\n"
    "    INI = 1\n    a = choques(100, 60)\n    FIN = 1\n    INI = 1\n    b = m_choques(100, 60)\n    FIN = 1\n    OUT = a - b\n"
    "    INI = 1\n    prepara()\n    FIN = 1\n    INI = 1\n    m_prepara()\n    FIN = 1\n    INI = 1\n    vuelca()\n    FIN = 1\n    INI = 1\n    m_vuelca()\n    FIN = 1\n"
    "    INI = 1\n    desempaqueta(&destino, &origen, 20)\n    FIN = 1\n    INI = 1\n    m_desempaqueta(&destino, &origen, 20)\n    FIN = 1\n"
    "    INI = 1\n    c = onda()\n    FIN = 1\n    INI = 1\n    d = m_onda()\n    FIN = 1\n    OUT = c - d\n";

/* ---- los errores: el cuerpo de principal(), y lo que tiene que decir */
#define CAB "struct P:\n    x: i16\n    y: i16\nps: P[4]\nvida = 3\nT: const u8[3] = [1, 2, 3]\ndef f(a: i16, b: u8) -> i16:\n    return a + b\n"
static const struct { const char *t, *q; } MAL[] = {
    { "x = vdia", "l\303\255nea 10: no conozco vdia. \302\277Quer\303\255as decir vida?" }, { "ps[4].x = 1", "del 0 al 3" }, { "ps[0].z = 1", "tiene: x, y" }, { "x: u8 = 300", "300 no cabe en un u8" }, { "T[0] = 1", "no se puede cambiar" },
    { "f(1)", "falta el argumento b" }, { "f(1, 2, 3)", "sobran argumentos" }, { "f(1, 2, c=3)", "ning\303\272n argumento c" }, { "y = vida / 2", "se divide con //" }, { "x = 1.5\n    vida = x", "usa int(...)" }, { "break", "dentro de un for" },
    { "vida + 1", "no lo guarda" }, { "if vida:\n    x = 1", "falta el bloque" }, { "x = f(1, 2", "falta cerrar" }, { "x = 'hola", "comillas" }, { "x = 5 $ 3", "s\303\255mbolo: $" }, { "return 3", "no devuelve nada" }, { "for i in 5:\n        pass", "for recorre" },
    { "for i in range(1, 2, vida):\n        pass", "paso de range" }, { "ps = 3", "una tabla entera" }, { "x = &3", "en la memoria" }, { "x = vida.x", "no es una estructura" }, { "x = vida[2]", "no es una tabla" }, { "x = min(1)", "argumentos: 2" },
    { "x = imagen(3)", "entre comillas" }, { "x = sen(vida)", "seno()" }, { "match vida:\n        case vida:\n            pass", "n\303\272meros fijos" }, { "x = [1, 2]", "una lista de valores" }, { "def g():\n        pass", "fuera de las funciones" },
    { "ps[0] = 5", "aqu\303\255 va un P" }, { "x: Q", "no conozco el tipo Q" }, { "x = principal()", "no devuelve nada" }, { "f(1.5, 2)", "aqu\303\255 va un i16 y esto es fix" }, { "x = 1 << 40", "0 a 31 bits" }, { "x = vida // 0", "divisi\303\263n por cero" },
    { "a = b = 3", "una asignaci\303\263n" }, { "else:\n        pass", "no tiene su if" }, { "while vida\n        pass", "falta dos puntos" }, { "x = 0x1FFFFFFFF", "no cabe en 32 bits" }, { "asm:\n        moov d0,d1", "x.ns, l\303\255nea 11: no conozco \"moov\"" },
    { "asm:\n        move.w {nada},d0", "no conozco {nada}" }, { "x = 1\n        y = 2", "m\303\241s adentro" }, { "x = 70000.5", "-32768 a 32767" }, { "x = abs(ps)", "abs es para" }, { "if 1 < f(1, 2) < 3:\n        pass", "dos veces" }, { "x = f(ps, 1)", "esto es ptr[P]" } };
static const struct { const char *t, *q; } MAL2[] = {
    { "vida = 3\nvida = 4\ndef principal():\n    pass\n", "ya est\303\241 usado: vida, en la l\303\255nea 1" }, { "def otra():\n    pass\n", "def principal()" }, { "struct A:\n    b: A\ndef principal():\n    pass\n", "se contiene" }, { "struct A:\n    x: u8, x: u8\ndef principal():\n    pass\n", "dos campos" },
    { "A = B\nB = A\ndef principal():\n    x = A\n", "con ella misma" }, { "def f(x):\n    pass\ndef principal():\n    pass\n", "falta el tipo" }, { "def f() -> i16:\n    pass\ndef principal():\n    pass\n", "falta un return" }, { "import nada\ndef principal():\n    pass\n", "nada.ns" },
    { "T: const u8[2] = [1,2,3]\ndef principal():\n    x = T[0]\n", "m\303\241s valores" }, { "@rapido\ndef principal():\n    pass\n", "no conozco @rapido" }, { "@inline\ndef r(a: i16) -> i16:\n    return r(a)\ndef principal():\n    x = r(1)\n", "demasiadas @inline" },
    { "T: const u8[] = [i * 100 for i in range(5)]\ndef principal():\n    x = T[0]\n", "300 no cabe" }, { "T: const u8[4] = [vida]\nvida = 1\ndef principal():\n    x = T[0]\n", "un valor fijo" }, { "@interrupcion\ndef t(a: u8):\n    pass\ndef principal():\n    pass\n", "no lleva argumentos" },
    { "const X = vida\nvida = 2\ndef principal():\n    y = X\n", "un valor fijo" }, { "hola mundo\ndef principal():\n    pass\n", "no lo entiendo" }, { "x = imagen(\"no.png\")\ndef principal():\n    y = x\n", "x.ns, l\303\255nea 1: no encuentro" } };

static uint32_t azar(uint32_t *s) { *s = *s * 1103515245u + 12345u; return (*s >> 16) & 0x7FFF; }
int main(int ac, char **av)
{
    if (ac > 1) { FILE *f = fopen(av[1], "rb"); static char b[1 << 20]; int n = f ? (int)fread(b, 1, sizeof b - 1, f) : 0; if (f) fclose(f); b[n] = 0; int x = monta(b, n); if (x) { printf("%s", texto_err); return x; } x = ejecuta(); for (int i = 0; i < n_sale; i++) printf("%d\n", sale[i]); return x ? 0 : 3; }
    for (size_t i = 0; i < sizeof NS_1409 / sizeof *NS_1409; i++) {
        const char *t = NS_1409[i].ns; int x = monta(t, (int)strlen(t)); CK(!x, "el programa %d no se compila: %s", (int)i, texto_err); if (x) continue;
        CK(ejecuta(), "el programa %d no acaba bien (pila %x)", (int)i, (unsigned)C.a[7]); int k = 0; while (k < n_sale && k < NS_1409[i].n && sale[k] == NS_1409[i].v[k]) k++;
        CK(n_sale == NS_1409[i].n && k == n_sale, "el programa %d: en la salida %d de %d da %d y es %d", (int)i, k, NS_1409[i].n, k < n_sale ? sale[k] : 0, k < NS_1409[i].n ? NS_1409[i].v[k] : 0);
    }
    { const char *t = "from otro import *\nOUT: i32 at 0xF00000\ndef principal():\n    OUT = doble(21)\n"; CK(!monta(t, (int)strlen(t)) && ejecuta() && n_sale == 1 && sale[0] == 42, "import: %s", texto_err); }
    { int x = monta(BANCO, (int)strlen(BANCO)); CK(!x, "el banco no se compila: %s", texto_err); if (!x) { CK(ejecuta() && n_mide == 12, "el banco: %d medidas", n_mide); CK(n_sale == 2 && !sale[0] && !sale[1], "el banco: no da lo mismo que a mano (%d, %d)", sale[0], sale[1]);
        static const char *const Q[] = { "mover", "choques", "lista de sprites", "volcar", "descomprimir", "sumar" }; long a = 0, b = 0;
        for (int i = 0; i < 6; i++) { long p = mide[2 * i] * 100 / mide[2 * i + 1]; printf("   %-18s %6ld ciclos, a mano %6ld (%ld %%)\n", Q[i], mide[2 * i], mide[2 * i + 1], p); a += p; b++; CK(p <= 160, "%s cuesta el %ld %% de lo escrito a mano", Q[i], p); }
        printf("   de media, %ld %%\n", a / b); CK(a / b <= 130, "de media, %ld %% de lo escrito a mano (como mucho 130)", a / b); } }
    for (size_t i = 0; i < sizeof MAL / sizeof *MAL; i++) { char b[2000]; int n = snprintf(b, sizeof b, CAB "def principal():\n    %s\n", MAL[i].t); int x = monta(b, n); CK(x && strstr(texto_err, MAL[i].q), "%s -> %s", MAL[i].t, texto_err); }
    for (size_t i = 0; i < sizeof MAL2 / sizeof *MAL2; i++) { int x = monta(MAL2[i].t, (int)strlen(MAL2[i].t)); CK(x && strstr(texto_err, MAL2[i].q), "%s -> %s", MAL2[i].t, texto_err); }
    {   /* fuentes estropeados: que no se rompa nada */
        uint32_t s = 1409; const char *e = getenv("SEMILLA"); if (e) s = (uint32_t)atoi(e); int vueltas = getenv("VUELTAS") ? atoi(getenv("VUELTAS")) : 1500, bien = 0;
        #define AZ azar(&s)
        for (int v = 0; v < vueltas; v++) {
            const char *t = AZ % 3 ? NS_1409[0].ns : NS_1409[1 + AZ % 20].ns; int n = (int)strlen(t); char *b = malloc((size_t)n * 2 + 200); memcpy(b, t, (size_t)n + 1);
            for (int k = 1 + (int)(AZ % 4); k-- && n > 40; ) { int p = (int)((AZ * 37) % (uint32_t)(n - 20)), l = 1 + (int)(AZ % 12); switch (AZ % 5) { case 0: b[p] = "()[]:,.=+-*/%&|^~<>@#\"'\\\n 0azT"[AZ % 31]; break; case 1: memmove(b + p, b + p + l, (size_t)(n - p - l + 1)); n -= l; break; case 2: { int q = (int)((AZ * 37) % (uint32_t)(n - 20)); char c[16]; memcpy(c, b + q, (size_t)l); memmove(b + p + l, b + p, (size_t)(n - p + 1)); memcpy(b + p, c, (size_t)l); n += l; break; } case 3: b[p] = (char)AZ; if (!b[p]) b[p] = 1; break; default: { static const char *const W[] = { " if ", " for ", "ptr[", "u8", "fix(", "return ", "\n    ", "\n", "0x7FFFFFFF", "-32768", " and ", "[0]", "@inline\n", "&", "len(", "asm:\n" }; const char *w = W[AZ % 16]; int wl = (int)strlen(w); memmove(b + p + wl, b + p, (size_t)(n - p + 1)); memcpy(b + p, w, (size_t)wl); n += wl; } } }
            b[n] = 0; for (int i = 0; i < n; i++) if (!b[i]) b[i] = ' ';
            int m0 = malos; if (!monta(b, n)) bien++; if (malos != m0) { printf("semilla %d, vuelta %d\n", 1409, v); FILE *f = fopen("/tmp/ng_1409_mal.ns", "w"); if (f) { fwrite(b, 1, (size_t)n, f); fclose(f); } }
            free(b);
        }
        CK(bien < vueltas, "ning\303\272n fuente estropeado da error"); printf("   %d fuentes estropeados; %d siguen compilando\n", vueltas, bien);
    }
    printf("%s  Neo Geo, NeoScript (1409): %d comprobaciones, %d fallos\n", malos ? "MAL" : "ok", n_ck, malos); return malos != 0;
}
