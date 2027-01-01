/* SOMA_1627_INTEL_PANEL: la conversacion con el panel, con uno simulado al otro lado del canal auxiliar: sigue los bits del manual de Intel y las
 * respuestas de la norma DisplayPort. Lo que llega es lo que hay en su memoria; se insiste cuando dice "luego" o hay ruido; no se escribe en ningun otro
 * registro ni se le manda nada que no sea leer; y siempre acaba. */
#include <stdio.h>
#include <string.h>
#include "pc_intel_panel.c"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 12) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static struct { uint8_t m[0x800]; uint32_t ctl, d[5], conf, ddi; uint64_t us, fin; int luego, ruido, mudo, no, otros, malas, ocupado, corta; uint32_t envios; } s;
static uint32_t lee(void *c, uint32_t r)
{
    (void)c;
    if (r == 0x7F008u) return s.conf;
    if (r == 0x64000u) return s.ddi;
    if (r == 0x64010u) {
        if (s.ocupado) return 1u << 31;
        if ((s.ctl >> 31) && !s.mudo && s.us >= s.fin) {
            const uint32_t q = s.d[0], dir = q >> 8 & 0xFFFFFu, n = (q & 0xFFu) + 1u; uint8_t b[20] = { 0 }; uint32_t hay;
            s.ctl &= ~(1u << 31 | 31u << 20);
            if (s.ruido) { s.ruido--; s.ctl |= 1u << 25; return s.ctl; }
            if (s.luego) { s.luego--; b[0] = 0x20; hay = 1; }
            else if (s.no || dir + n > sizeof s.m) { b[0] = 0x10; hay = 1; }
            else { b[0] = 0; for (uint32_t i = 0; i < n; i++) b[1 + i] = s.m[dir + i]; hay = n + 1u; if (s.corta) { s.corta--; hay = 2; } }
            for (int i = 0; i < 5; i++) s.d[i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
            s.ctl |= 1u << 30 | hay << 20;
        }
        return s.ctl;
    }
    if (r >= 0x64014u && r < 0x64028u) return s.d[(r - 0x64014u) / 4u];
    s.otros++; return 0;
}
static void pon(void *c, uint32_t r, uint32_t v)
{
    (void)c;
    if (r == 0x64014u) { s.d[0] = v; if (v >> 28 != 9u) s.malas++; return; }
    if (r == 0x64010u) {
        s.ctl &= ~(v & (1u << 30 | 1u << 28 | 1u << 25));
        if (v >> 31) { if ((v >> 20 & 31u) != 4u || (v & 31u) != 31u || (v >> 5 & 31u) != 17u || (v & 0x7C00u) || (v & 1u << 29)) s.malas++; s.envios++; s.ctl = (s.ctl & (1u << 30 | 1u << 28 | 1u << 25)) | 1u << 31; s.fin = s.us + 120; }
        return;
    }
    s.otros++;
}
static void espera(void *c, uint32_t n) { (void)c; s.us += n; }
static const struct pi_acceso a = { 0, lee, pon, 0, 0, espera, 0 };
static void nuevo(void) { memset(&s, 0, sizeof s); s.conf = 0xC0000000u; s.ddi = 0x80000003u; for (int i = 0; i < 0x800; i++) s.m[i] = (uint8_t)(i * 7 + 3); s.m[0] = 0x12; s.m[1] = 0x0A; s.m[2] = 0x82; s.m[0x70] = 1; s.m[0x71] = 0x0B; }
int main(void)
{
    uint8_t b[17]; int mal = 0; nuevo();
    for (uint32_t n = 1; n <= 16; n++) for (uint32_t d = 0; d < 0x7F0; d += 37) { memset(b, 0xEE, sizeof b); const int r = pn_lee(&a, d, b, n); mal += r || memcmp(b, s.m + d, n) || b[n] != 0xEE; }
    CK(!mal && !s.otros && !s.malas, "leer: %d mal, %d registros de otro, %d mensajes que no son de leer", mal, s.otros, s.malas);
    nuevo(); s.luego = 3; CK(pn_lee(&a, 0x70, b, 2) == 0 && b[0] == 1 && s.envios == 4, "dice \"luego\" tres veces (%u envios)", s.envios);
    nuevo(); s.ruido = 2; CK(pn_lee(&a, 0x70, b, 2) == 0 && b[1] == 0x0B, "ruido en el cable");
    nuevo(); s.corta = 1; CK(pn_lee(&a, 0x70, b, 4) == 0 && s.envios == 2, "una respuesta corta");
    nuevo(); s.luego = 99; CK(pn_lee(&a, 0x70, b, 2) == PN_NO_CONTESTA && s.envios == 7, "siempre \"luego\"");
    nuevo(); s.no = 1; CK(pn_lee(&a, 0x70, b, 2) == PN_DICE_NO, "dice que no");
    nuevo(); s.mudo = 1; CK(pn_lee(&a, 0x70, b, 2) == PN_NO_CONTESTA && s.us < 20000, "mudo: se deja (%llu us)", (unsigned long long)s.us);
    nuevo(); s.ocupado = 1; CK(pn_lee(&a, 0x70, b, 2) == PN_OCUPADO && !s.envios, "ocupado: no se le habla");
    nuevo(); s.conf = 0; CK(pn_lee(&a, 0, b, 1) == PN_SIN_PANEL && !s.envios, "sin panel"); CK(pn_lee(&a, 0, b, 17) == PN_DICE_NO && pn_lee(&a, 0, b, 0) == PN_DICE_NO, "medidas raras");
    static char o[1200]; nuevo(); (void)pn_texto(&a, o, sizeof o); CK(strstr(o, "DisplayPort 1.2, hasta 27 decimas de Gb/s por 2 hilos") && strstr(o, "autorrefresco: PSR; al despertar sigue sin mas; necesita 55 us"), "el texto: %s", o);
    (void)pn_texto(0, o, sizeof o); CK(strstr(o, "no es una Intel"), "sin Intel"); for (int r = -33; r <= -30; r++) CK(strcmp(pn_motivo(r), "motivo sin nombre"), "motivo %d", r);
    printf("test_intel_panel_1627: %d comprobaciones, %d fallos\n", total, fallos); return fallos != 0;
}
