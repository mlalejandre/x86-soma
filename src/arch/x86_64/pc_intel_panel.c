/* SOMA_1627_INTEL_PANEL: preguntar al panel del portatil que sabe hacer (orden `pantalla panel`).
 *
 * Con el escritorio quieto, el panel sigue pidiendo la misma imagen 60 veces por segundo. Muchos paneles saben guardarla y repetirla ellos solos
 * (autorrefresco, PSR): la grafica y la memoria descansan. Antes de usarlo hay que saber si este sabe, en cuanto tiempo se despierta y si hay que volver
 * a ponerse de acuerdo con el al despertarlo. Lo dice el, por el canal auxiliar del cable: un hilo lento aparte del de la imagen.
 * Aqui solo se LEE: se le mandan peticiones de lectura y nada mas. La imagen no se toca.
 * Mensajes y direcciones: norma publica DisplayPort (registros DPCD) y manual publico de Intel (DDI_AUX_CTL y DDI_AUX_DATA). */
#include "pc_intel_panel.h"
#include "soma_str.h"

#define AUX_CTL   0x64010u                                             /* puerto A: el del panel */
#define AUX_DATO  0x64014u                                             /* cinco palabras, el primer octeto arriba */
#define DDI_A     0x64000u
#define CONF_EDP  0x7F008u
#define MANDA     (1u << 31)
#define HECHO     (1u << 30)
#define VENCIDO   (1u << 28)
#define ERROR_    (1u << 25)
#define LIMPIA    (HECHO | VENCIDO | ERROR_)

const char *pn_motivo(int r)
{
    switch (r) {
    case 0: return "bien";
    case PN_SIN_PANEL: return "el panel no va por el puerto A";
    case PN_OCUPADO: return "el canal auxiliar esta ocupado";
    case PN_NO_CONTESTA: return "el panel no contesta";
    case PN_DICE_NO: return "el panel contesta que no";
    default: return "motivo sin nombre";
    }
}
int pn_lee(const struct pi_acceso *a, uint32_t dir, uint8_t *o, uint32_t n)
{
    if (!n || n > 16u || dir > 0xFFFFFu) return PN_DICE_NO;
    if (!(a->lee(a->ctx, CONF_EDP) >> 31) || !(a->lee(a->ctx, DDI_A) >> 31)) return PN_SIN_PANEL;
    int r = PN_NO_CONTESTA;
    for (int v = 0; v < 7; v++) {                                      /* la norma pide insistir: el panel puede estar a otra cosa */
        uint32_t e = 0, t = 0;
        while (a->lee(a->ctx, AUX_CTL) & MANDA) { if (t >= 3000u) return PN_OCUPADO; a->espera_us(a->ctx, 100u); t += 100u; }
        a->pon(a->ctx, AUX_DATO, 0x90000000u | dir << 8 | (n - 1u));  /* leer, la direccion y cuantos */
        a->pon(a->ctx, AUX_CTL, MANDA | LIMPIA | 3u << 26 | 4u << 20 | 17u << 5 | 31u);
        for (t = 0; (e = a->lee(a->ctx, AUX_CTL)) & MANDA; t += 50u) { if (t >= 10000u) return PN_NO_CONTESTA; a->espera_us(a->ctx, 50u); }
        a->pon(a->ctx, AUX_CTL, (e & ~MANDA) | LIMPIA);
        if (e & (VENCIDO | ERROR_)) { a->espera_us(a->ctx, 500u); continue; }
        const uint32_t hay = e >> 20 & 31u; if (!(e & HECHO) || !hay || hay > 20u) { a->espera_us(a->ctx, 500u); continue; }
        uint32_t d[5]; for (uint32_t i = 0; i < 5u; i++) d[i] = a->lee(a->ctx, AUX_DATO + 4u * i);
        const uint32_t resp = d[0] >> 28;
        if (resp & 2u) { r = PN_NO_CONTESTA; a->espera_us(a->ctx, 500u); continue; }   /* "luego" */
        if (resp & 1u) return PN_DICE_NO;
        if (hay < n + 1u) { a->espera_us(a->ctx, 500u); continue; }
        for (uint32_t i = 0; i < n; i++) o[i] = (uint8_t)(d[(i + 1u) / 4u] >> (24u - 8u * ((i + 1u) & 3u)));
        return 0;
    }
    return r;
}
static void linea(char *o, uint32_t cap, uint32_t *p, const char *n, const uint8_t *b, uint32_t c)
{
    static const char H[] = "0123456789abcdef"; char t[4] = { 0, 0, ' ', 0 };
    soma_str_put(o, cap, p, "  "); soma_str_put(o, cap, p, n); soma_str_put(o, cap, p, ": ");
    for (uint32_t i = 0; i < c; i++) { t[0] = H[b[i] >> 4]; t[1] = H[b[i] & 15]; soma_str_put(o, cap, p, t); }
    soma_str_put(o, cap, p, "\n");
}
uint32_t pn_texto(const struct pi_acceso *a, char *o, uint32_t cap)
{
    uint32_t p = 0; uint8_t b[16] = { 0 }, s[16] = { 0 }, e[16] = { 0 };
    if (!cap) return 0;
    o[0] = 0;
    if (!a) { soma_str_put(o, cap, &p, "pantalla panel: esta grafica no es una Intel de generacion 9\n"); return p; }
    int r = pn_lee(a, 0x000u, b, 16);
    if (r) { soma_str_put(o, cap, &p, "pantalla panel: "); soma_str_put(o, cap, &p, pn_motivo(r)); soma_str_put(o, cap, &p, "\n"); return p; }
    soma_str_put(o, cap, &p, "pantalla panel: contesta; DisplayPort "); soma_str_put_dec(o, cap, &p, b[0] >> 4); soma_str_put(o, cap, &p, "."); soma_str_put_dec(o, cap, &p, b[0] & 15u);
    soma_str_put(o, cap, &p, ", hasta "); soma_str_put_dec(o, cap, &p, b[1] * 27u / 10u); soma_str_put(o, cap, &p, " decimas de Gb/s por "); soma_str_put_dec(o, cap, &p, b[2] & 31u); soma_str_put(o, cap, &p, " hilos\n");
    linea(o, cap, &p, "000", b, 16);
    if (pn_lee(a, 0x070u, s, 8) == 0) {
        static const char *const V[5] = { "no sabe", "PSR", "PSR2", "PSR2 con coordenadas", "PSR2 de eDP 1.5" };
        linea(o, cap, &p, "070 (autorrefresco)", s, 8);
        soma_str_put(o, cap, &p, "  autorrefresco: "); soma_str_put(o, cap, &p, s[0] < 5 ? V[s[0]] : "version que no conozco");
        if (s[0]) { const uint32_t k = s[1] >> 1 & 7u; soma_str_put(o, cap, &p, s[1] & 1u ? "; al despertar sigue sin mas" : "; al despertar hay que volver a ponerse de acuerdo");
                    soma_str_put(o, cap, &p, "; necesita "); soma_str_put_dec(o, cap, &p, k < 7u ? 330u - 55u * k : 0u); soma_str_put(o, cap, &p, " us"); }
        soma_str_put(o, cap, &p, "\n");
    }
    if (pn_lee(a, 0x700u, e, 8) == 0) linea(o, cap, &p, "700 (panel integrado)", e, 8);
    if (pn_lee(a, 0x200u, e, 8) == 0) linea(o, cap, &p, "200 (estado)", e, 8);
    if (pn_lee(a, 0x400u, e, 9) == 0) linea(o, cap, &p, "400 (fabricante)", e, 9);
    return p;
}
