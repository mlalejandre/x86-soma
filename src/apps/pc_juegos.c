/* SOMA_1211_PC_JUEGOS: la lista de juegos de DOS (ver pc_juegos.h) */
#include "pc_juegos.h"
static int may(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static uint32_t largo(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void pon(char *o, uint32_t cap, const char *s) { uint32_t n = largo(o); while (*s && n + 1 < cap) o[n++] = *s++; o[n] = 0; }
static int igual(const char *a, const char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) { if (may(a[i]) != may(b[i])) return 0; if (!a[i]) return 1; } return 1; }
static uint32_t raiz(const char *p) { uint32_t n = 0; while (p[n] && p[n] != '.') n++; return n; }        /* sin la extension */
int pcj_puntos(const char *carpeta, const char *p)
{
    static const char *const NO[] = { "INSTAL", "SETUP", "CONFIG", "UNINS", "DEINST", "README", "LEEME", "CATALOG", "ORDER", "REGIST", "HELP", "PKUN", "PKZ", "ARJ", "LHA", "DOS4GW", "CWSDPMI", "SETSOUND", "SNDSET", "SETSND", "SOUNDSET", "VESA", "UNIVBE", "LOADPATS", "ULTRAMID", "MOUSE", "FIXSAVE", "SERSETUP", "IPXSETUP", "DM", "VIEW" };
    static const char *const SI[] = { "GO", "START", "PLAY", "RUN", "GAME", "JUEGO", "JUGAR", "JUEGA", "MAIN", "SIERRA" };
    uint32_t n = raiz(p), c = raiz(carpeta), k = 0; int s;
    if (igual(p + n, ".EXE", 5)) s = 12; else if (igual(p + n, ".COM", 5)) s = 11; else if (igual(p + n, ".BAT", 5)) s = 10; else return -1000;
    for (uint32_t i = 0; i < sizeof NO / sizeof NO[0]; i++) { uint32_t q = largo(NO[i]); if (n >= q && igual(p, NO[i], q) && (q > 2 || n == q)) return -10; }
    for (uint32_t i = 0; i < sizeof SI / sizeof SI[0]; i++) if (n == largo(SI[i]) && igual(p, SI[i], n)) s += 30;
    while (k < n && k < c && carpeta[k] != '~' && may(p[k]) == may(carpeta[k])) k++;
    return s + (k == n && k == c ? 60 : k >= 3 ? 20 + (int)k : 0);
}
static void mete_prog(struct pcj *j, int *pt, const char *p)
{
    int s = pcj_puntos(j->corto, p), i; if (s <= -1000) return;
    if (j->n == PCJ_PROG && s <= pt[PCJ_PROG - 1]) return;
    for (i = j->n < PCJ_PROG ? j->n++ : PCJ_PROG - 1; i > 0 && pt[i - 1] < s; i--) { __builtin_memcpy(j->prog[i], j->prog[i - 1], 13); pt[i] = pt[i - 1]; }
    __builtin_memset(j->prog[i], 0, 13); pon(j->prog[i], 13, p); pt[i] = s;
}
static int antes(const char *a, const char *b) { while (*a && may(*a) == may(*b)) { a++; b++; } return may((uint8_t)*a) < may((uint8_t)*b); }
int pcj_escanea(struct pcf_vol *v, struct pcj *o, int max)
{
    static struct pcf_ent d, e, f; uint32_t i = 0, k; int n = 0, x;           /* grandes para la pila; siempre con el cerrojo de las unidades */
    if (pcf_busca(v, "/JUEGOS", &d) || !d.carpeta) return -1;
    while ((x = pcf_sigue(v, &d, &i, &e)) == 1) {
        if (!e.carpeta || e.nombre[0] == '.' || largo(e.nombre) >= PCJ_NOM || n >= max) continue;
        struct pcj j; int pt[PCJ_PROG]; __builtin_memset(&j, 0, sizeof j); pon(j.nombre, PCJ_NOM, e.nombre); pon(j.corto, 13, e.corto);
        for (k = 0; pcf_sigue(v, &e, &k, &f) == 1; ) if (!f.carpeta) mete_prog(&j, pt, f.corto);
        if (!j.n) continue;                                                  /* sin nada que arrancar */
        int q = n++; while (q > 0 && antes(j.nombre, o[q - 1].nombre)) { o[q] = o[q - 1]; q--; }
        o[q] = j;
    }
    return n;
}
uint32_t pcj_bat(const struct pcj *j, char *o, uint32_t cap)
{
    const char *p = j->prog[j->cual]; o[0] = 0;
    pon(o, cap, "@ECHO OFF\r\nC:\r\nCD \\JUEGOS\\"); pon(o, cap, j->corto); pon(o, cap, "\r\n");
    if (igual(p + raiz(p), ".BAT", 5)) pon(o, cap, "CALL ");
    pon(o, cap, p);
    /* SOMA_1281_INSTALAR: al salir del juego, de vuelta a la lista; con una pausa, por si ha dejado escrito por que no arranca */
    pon(o, cap, "\r\nC:\r\nCD \\\r\nECHO.\r\nECHO Fin del juego. Pulsa una tecla para volver a la lista de juegos,\r\nECHO o Control+C para quedarte en DOS.\r\nPAUSE > NUL\r\nIF EXIST C:\\SOMA\\FIN.COM C:\\SOMA\\FIN\r\n");
    return largo(o);
}
uint32_t pcj_guarda(const struct pcj *j, int n, char *o, uint32_t cap)
{
    o[0] = 0;
    for (int i = 0; i < n; i++) if (j[i].visto) { char q[8] = { ' ', (char)('0' + j[i].per), ' ', (char)('0' + j[i].vel), 0 }; pon(o, cap, j[i].corto); pon(o, cap, " "); pon(o, cap, j[i].prog[j[i].cual]); pon(o, cap, q); pon(o, cap, j[i].oculto ? " -\n" : "\n"); }
    return largo(o);
}
int pcj_aparta(struct pcj *j, int n)
{
    int v = 0; for (int i = 0; i < n; i++) if (!j[i].oculto) { struct pcj t = j[i]; for (int k = i; k > v; k--) j[k] = j[k - 1]; j[v++] = t; }
    return v;
}
void pcj_lee(struct pcj *j, int n, const char *t, int pers, int vels)
{
    while (*t) {
        const char *a = t, *b, *c; while (*t && *t != '\n' && *t != ' ') t++;
        uint32_t la = (uint32_t)(t - a); if (*t != ' ') { if (*t) t++; continue; }
        b = ++t; while (*t && *t != '\n' && *t != ' ') t++;
        uint32_t lb = (uint32_t)(t - b); c = t; while (*t && *t != '\n') t++;
        if (*t) t++;
        if (la > 12 || lb > 12 || t - c < 4 || c[0] != ' ' || c[1] < '0' || c[1] >= '0' + pers || c[2] != ' ' || c[3] < '0' || c[3] >= '0' + vels) continue;
        for (int i = 0; i < n; i++) if (igual(j[i].corto, a, la) && !j[i].corto[la]) {
            for (int k = 0; k < j[i].n; k++) if (igual(j[i].prog[k], b, lb) && !j[i].prog[k][lb]) j[i].cual = k;
            j[i].per = (uint8_t)(c[1] - '0'); j[i].vel = (uint8_t)(c[3] - '0'); j[i].visto = 1; j[i].oculto = t - c > 6 && c[4] == ' ' && c[5] == '-';
        }
    }
}
