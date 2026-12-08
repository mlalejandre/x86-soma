/* SOMA_619_HUELLA: lectores de huellas (ver huella.h) */
#include "huella.h"
#if !defined(SOMA_HOST_TEST)
#include "console.h"
#include "idt.h"
#if defined(__x86_64__)
#include "xhci.h"
#endif
#endif

static const struct huella_modelo MODELOS[] = {
    { 0x06CB, 0x009A, "Synaptics (Validity) Prometheus", "ThinkPad T480s, T480, X1 Carbon 6, X1 Yoga 3, X280, P52, L380...",
      "emparejamiento cifrado con el equipo y firmware propietario de Lenovo; las huellas se guardan y comparan en el chip" },
    { 0x138A, 0x0090, "Validity VFS7500", "ThinkPad T460s, T470s, X260...", "emparejamiento cifrado y firmware propietario" },
    { 0x138A, 0x0097, "Validity (Synaptics) 0097", "ThinkPad T470, T470s, X270, X1 Carbon 5...", "emparejamiento cifrado y firmware propietario" },
    { 0x138A, 0x009D, "Validity (Synaptics) 009D", "ThinkPad E470, E570...", "emparejamiento cifrado y firmware propietario" },
    { 0x06CB, 0x00BD, "Synaptics Prometheus MIS", "ThinkPad T490, T490s, X390, X1 Carbon 7...", "protocolo de Synaptics con sesion cifrada" },
    { 0x06CB, 0x00DF, "Synaptics Prometheus MIS", "ThinkPad de 2020", "protocolo de Synaptics con sesion cifrada" },
    { 0x06CB, 0x00F9, "Synaptics Prometheus MIS", "ThinkPad de 2021", "protocolo de Synaptics con sesion cifrada" },
};
const struct huella_modelo *huella_modelo(uint16_t vid, uint16_t pid)
{
    for (unsigned i = 0; i < sizeof MODELOS / sizeof MODELOS[0]; i++) if (MODELOS[i].vid == vid && MODELOS[i].pid == pid) return &MODELOS[i];
    return 0;
}

/* ---------------------------------------------------------------- politica */
int huella_politica_permite(const struct huella_politica *p, uint64_t ahora, const char **por_que)
{
    const char *r = 0;
    if (!p->clave_ok) r = "tras encender hay que escribir la contrase\303\261a una vez";
    else if (p->fallos >= HU_MAX_FALLOS) r = "demasiados intentos con el dedo: escribe la contrase\303\261a";
    else if (ahora < p->clave_ms || ahora - p->clave_ms > HU_MAX_MS) r = "hace m\303\241s de 48 horas de la \303\272ltima contrase\303\261a";
    if (por_que) *por_que = r;
    return r == 0;
}
void huella_politica_clave(struct huella_politica *p, uint64_t ahora) { p->clave_ok = 1; p->clave_ms = ahora; p->fallos = 0; }
void huella_politica_fallo(struct huella_politica *p) { if (p->fallos < 0xFFFFu) p->fallos++; }
void huella_politica_acierto(struct huella_politica *p) { p->fallos = 0; }

#if !defined(SOMA_HOST_TEST)
static const struct huella_controlador *g_ctl;
static struct huella_politica g_pol;
static int g_esperando;

int huella_registra(const struct huella_controlador *c)
{
    if (!c || !c->huellas || !c->empieza || !c->mira || !c->para) return -1;
    g_ctl = c;
    return 0;
}
int huella_estado(const struct huella_modelo **m, uint16_t *vid, uint16_t *pid)
{
    if (m) *m = 0;
    int hay = 0; uint16_t v = 0, p = 0;
#if defined(__x86_64__)
    const struct xhci_info *o = xhci_last();
    for (int i = 0; o && i < o->ndev; i++) {
        const struct usb_dev_info *d = &o->dev[i];
        if (d->err) continue;
        const struct huella_modelo *mo = huella_modelo(d->vid, d->pid);
        if (mo) { hay = 1; v = d->vid; p = d->pid; if (m) *m = mo; break; }
    }
#endif
    if (vid) *vid = v;
    if (pid) *pid = p;
    if (!hay) return HUELLA_NO_HAY;
    if (!g_ctl || g_ctl->vid != v || g_ctl->pid != p) return HUELLA_SIN_CONTROLADOR;
    return g_ctl->huellas() > 0 ? HUELLA_LISTA : HUELLA_SIN_HUELLAS;
}
static void put(char *o, uint32_t cap, uint32_t *q, const char *s) { while (s && *s && *q + 1 < cap) o[(*q)++] = *s++; if (cap) o[*q] = 0; }
static void hex4(char *o, uint32_t cap, uint32_t *q, uint16_t v) { static const char H[] = "0123456789abcdef"; char t[5] = { H[v >> 12], H[(v >> 8) & 15], H[(v >> 4) & 15], H[v & 15], 0 }; put(o, cap, q, t); }
void huella_texto(char *o, uint32_t cap)
{
    const struct huella_modelo *m; uint16_t v, p; uint32_t q = 0; if (cap) o[0] = 0;
    int e = huella_estado(&m, &v, &p);
    if (e == HUELLA_NO_HAY) { put(o, cap, &q, "No hay lector de huellas (o no es uno conocido)."); return; }
    put(o, cap, &q, m->nombre); put(o, cap, &q, " ("); hex4(o, cap, &q, v); put(o, cap, &q, ":"); hex4(o, cap, &q, p); put(o, cap, &q, "): ");
    if (e == HUELLA_SIN_CONTROLADOR) { put(o, cap, &q, "detectado. SOMA a\303\272n no sabe hablar con \303\251l (le falta: "); put(o, cap, &q, m->falta); put(o, cap, &q, ")."); }
    else if (e == HUELLA_SIN_HUELLAS) put(o, cap, &q, "listo, sin huellas guardadas.");
    else put(o, cap, &q, "listo: desbloquea la pantalla con el dedo.");
}
int huella_cmd(const char *args, char *out, uint32_t cap)
{
    (void)args;
    char t[320]; huella_texto(t, sizeof t);
    uint32_t q = 0; if (cap) out[0] = 0;
    put(out, cap, &q, "Lector de huellas: "); put(out, cap, &q, t); put(out, cap, &q, "\n");
    const struct huella_modelo *m; huella_estado(&m, 0, 0);
    if (m) { put(out, cap, &q, "  equipos con este lector: "); put(out, cap, &q, m->equipos); put(out, cap, &q, "\n"); }
    const char *pq = 0; int ok = huella_politica_permite(&g_pol, timer_get_uptime_ms(), &pq);
    put(out, cap, &q, "  pantalla de bloqueo: "); put(out, cap, &q, ok ? "se puede usar el dedo (si hay huellas)" : pq); put(out, cap, &q, "\n");
    kprint(out);
    return 1;
}

/* ---------------------------------------------------------------- pantalla de bloqueo */
void huella_bloqueo_clave_ok(void) { huella_politica_clave(&g_pol, timer_get_uptime_ms()); }
int huella_bloqueo_disponible(const char **por_que)
{
    if (huella_estado(0, 0, 0) != HUELLA_LISTA) { if (por_que) *por_que = 0; return 0; }
    return huella_politica_permite(&g_pol, timer_get_uptime_ms(), por_que);
}
int huella_bloqueo_empieza(void)
{
    if (!huella_bloqueo_disponible(0)) return -1;
    if (g_esperando) return 0;
    if (g_ctl->empieza()) return -1;
    g_esperando = 1;
    return 0;
}
int huella_bloqueo_mira(void)
{
    if (!g_esperando || !g_ctl) return HU_ERROR;
    int r = g_ctl->mira();
    if (r == HU_ESPERA) return r;
    g_esperando = 0;
    if (r == HU_COINCIDE) { huella_politica_acierto(&g_pol); kprint("[BLOQUEO] desbloqueado con la huella\n"); }
    else if (r == HU_NO_COINCIDE) { huella_politica_fallo(&g_pol); kprint("[BLOQUEO] huella que no coincide\n"); }
    return r;
}
void huella_bloqueo_para(void) { if (g_esperando && g_ctl) g_ctl->para(); g_esperando = 0; }
#endif
