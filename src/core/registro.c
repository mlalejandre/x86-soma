/* SOMA_610_REGISTRO: registro del sistema persistente (ver registro.h) */
#include "registro.h"
#include "console.h"
#include "fs.h"
#include "mem.h"
#include "thread.h"
#include "idt.h"
#include "clipboard.h"

uint64_t klog_written(void);
#define CAP (256u * 1024u)
static uint64_t g_guardado = (uint64_t)-1;          /* klog_written() de la ultima copia */
static int g_fallo, g_listo;

static int contiene(const char *l, uint32_t n, const char *p)
{
    uint32_t m = 0; while (p[m]) m++;
    for (uint32_t i = 0; i + m <= n; i++) { uint32_t k = 0; while (k < m && l[i + k] == p[k]) k++; if (k == m) return 1; }
    return 0;
}
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int contiene_ci(const char *l, uint32_t n, const char *p)
{
    uint32_t m = 0; while (p[m]) m++;
    for (uint32_t i = 0; i + m <= n; i++) { uint32_t k = 0; while (k < m && baja(l[i + k]) == baja(p[k])) k++; if (k == m) return 1; }
    return 0;
}
int registro_nivel(const char *l, uint32_t n)
{
    static const char *const ERR[] = { "error", "fallo", "panic", "panico", "no se pudo", "excepcion", "corrupto", "estropead", "fatal", "failed", 0 };
    static const char *const AVI[] = { "aviso", "warning", "atencion", "no hay", "sin ", "reintent", "tarda", "lento", "no contesto", "falta", "no se carg", 0 };
    for (int i = 0; ERR[i]; i++) if (contiene_ci(l, n, ERR[i])) return REG_ERROR;
    for (int i = 0; AVI[i]; i++) if (contiene_ci(l, n, AVI[i])) return REG_AVISO;
    return REG_INFO;
}

#define ESTADO "/etc/registro.estado"                    /* "en marcha" al arrancar, "apagado" al apagar o reiniciar bien */
static void guarda_(void);
void registro_guarda(void)                               /* apagar o reiniciar: la ultima copia y la marca de que acabo bien */
{
    if (!g_listo) return;
    guarda_();
    (void)vfs_write(ESTADO, "apagado\n", 8);
}
static void guarda_(void)
{
    if (!g_listo) return;
    uint64_t w = klog_written();
    if (w == g_guardado) return;
    char *b = (char *)kmalloc(CAP);
    if (!b) return;
    uint32_t n = klog_snapshot(b, CAP);
    if (vfs_write(REGISTRO_ACTUAL, b, n) >= 0) g_guardado = w;
    kfree(b);
}
int registro_fallo_anterior(void) { return g_fallo; }
char *registro_texto(int anterior, uint32_t *n)
{
    *n = 0;
    if (!anterior) {
        char *b = (char *)kmalloc(CAP);
        if (!b) return 0;
        *n = klog_snapshot(b, CAP);
        return b;
    }
    return vfs_read_alloc(REGISTRO_ANTERIOR, n);
}

static void hilo(void *a)
{
    (void)a;
    thread_sleep(20000);                                 /* que acabe de arrancar (el aviso de un fallo, con el escritorio ya puesto) */
    if (g_fallo) clip_toast_ms("La sesi\xC3\xB3n anterior no se cerr\xC3\xB3 bien (un fallo, un corte de luz o se colg\xC3\xB3): Monitor del sistema > Registro > Anterior", 8000);
    for (;;) {
        guarda_();
        thread_sleep(60000);
    }
}
void registro_inicia(void)
{
    uint32_t n = 0;
    char *b = vfs_read_alloc(REGISTRO_ACTUAL, &n);
    if (b) {
        if (n) {
            (void)vfs_write(REGISTRO_ANTERIOR, b, n);
        }
        kfree(b);
        /* acabo de golpe si no dejo la marca de apagado (un fallo del nucleo, un corte de luz o se quedo colgado) */
        char e[16]; int k = vfs_read(ESTADO, e, sizeof e - 1);
        g_fallo = !(k >= 7 && e[0] == 'a' && e[1] == 'p');
    }
    (void)vfs_write(ESTADO, "en marcha\n", 10);
    g_listo = 1;
    thread_create("registro", hilo, 0);
}

/* ---------------------------------------------------------------- orden "registro" */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s, uint32_t n) { for (uint32_t i = 0; i < n && s[i] && *p + 1 < cap; i++) o[(*p)++] = s[i]; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void puts_(char *o, uint32_t cap, uint32_t *p, const char *s) { uint32_t n = 0; while (s[n]) n++; put(o, cap, p, s, n); }
int registro_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    int anterior = 0, nivel = REG_INFO; uint32_t max = 40; char busca[64]; busca[0] = 0;
    while (a && *a) {
        while (*a == ' ') a++;
        const char *w = a; uint32_t l = 0; while (w[l] && w[l] != ' ') l++;
        if (!l) break;
        if (l == 8 && contiene(w, l, "anterior")) anterior = 1;
        else if ((l == 7 && contiene(w, l, "errores")) || (l == 5 && contiene(w, l, "error"))) nivel = REG_ERROR;
        else if ((l == 6 && contiene(w, l, "avisos")) || (l == 5 && contiene(w, l, "aviso"))) nivel = REG_AVISO;
        else if (l == 5 && contiene(w, l, "todo")) max = 100000;
        else if (w[0] >= '0' && w[0] <= '9') { max = 0; for (uint32_t i = 0; i < l && w[i] >= '0' && w[i] <= '9'; i++) max = max * 10 + (uint32_t)(w[i] - '0'); }
        else if (l == 5 && contiene(w, l, "ayuda")) { puts_(o, cap, &p, "uso: registro [anterior] [errores|avisos] [N | todo] [texto]\n"); return 1; }
        else { uint32_t k = 0; for (; k < l && k + 1 < sizeof busca; k++) busca[k] = w[k]; busca[k] = 0; }
        a = w + l;
    }
    uint32_t n = 0; char *b = registro_texto(anterior, &n);
    if (!b) { puts_(o, cap, &p, anterior ? "registro: no hay registro del arranque anterior\n" : "registro: sin memoria\n"); return 1; }
    /* de atras adelante: las ultimas `max` lineas que pasan el filtro */
    uint32_t ini[512], fin[512], k = 0;
    uint32_t e = n;
    while (e > 0 && k < 512 && k < max) {
        uint32_t s = e; while (s > 0 && b[s - 1] != '\n') s--;
        uint32_t len = e - s; while (len && (b[s + len - 1] == '\n' || b[s + len - 1] == '\r')) len--;
        if (len && registro_nivel(b + s, len) >= nivel && (!busca[0] || contiene_ci(b + s, len, busca))) { ini[k] = s; fin[k] = s + len; k++; }
        e = s ? s - 1 : 0;
        if (!s) break;
    }
    puts_(o, cap, &p, anterior ? "registro del arranque anterior" : "registro de este arranque");
    if (anterior && g_fallo) puts_(o, cap, &p, " (no se cerro bien: termino con un fallo, un corte de luz o se colgo)");
    puts_(o, cap, &p, nivel == REG_ERROR ? ", solo errores" : nivel == REG_AVISO ? ", avisos y errores" : "");
    puts_(o, cap, &p, ":\n");
    if (!k) puts_(o, cap, &p, "  (nada)\n");
    for (uint32_t i = k; i-- > 0;) {
        int nv = registro_nivel(b + ini[i], fin[i] - ini[i]);
        puts_(o, cap, &p, nv == REG_ERROR ? "E " : nv == REG_AVISO ? "A " : "  ");
        put(o, cap, &p, b + ini[i], fin[i] - ini[i]); puts_(o, cap, &p, "\n");
    }
    kfree(b);
    return 1;
}
