/* SOMA_1205_PC_COMPARTIDA: ver pc_red.h. Escrito a partir de la interfaz documentada (lista de Ralf Brown, «Undocumented DOS» y como la llama el
 * nucleo de FreeDOS); vale para MS-DOS 4 a 6.22 y FreeDOS. */
#include "pc_red.h"
#include "pc_cd.h"
#include "pc_red_rom.h"

/* el area de datos de DOS 4 o posterior */
#define SDA_DTA    0x0C
#define SDA_FN1    0x9E
#define SDA_FN2    0x11E
#define SDA_SDB    0x19E
#define SDA_FICHA  0x1B3
#define SDA_ATTR   0x24D
#define SDA_ACCION 0x2DD
#define SDA_XMODO  0x2E1
#define R(i) c->r[i].w

static uint8_t l8(struct pcc *c, uint32_t a) { return pcc_l8(c, a); }
static uint32_t l16(struct pcc *c, uint32_t a) { return pcc_l16(c, a); }
static uint32_t l32(struct pcc *c, uint32_t a) { return l16(c, a) | l16(c, a + 2) << 16; }
static void e16(struct pcc *c, uint32_t a, uint32_t v) { pcc_e16(c, a, (uint16_t)v); }
static void e32(struct pcc *c, uint32_t a, uint32_t v) { e16(c, a, v); e16(c, a + 2, v >> 16); }

void pcn_reinicia(struct pc_red *r) { r->puesta = r->gancho = r->veces = 0; for (int i = 0; i < PCN_ASAS; i++) r->asa[i][0] = 0; for (int i = 0; i < PCN_LISTAS; i++) r->l[i].id = 0; }
static int pide(struct pc_red *r, uint32_t op) { r->o.op = op; r->o.res = -5; if (r->en_cd) return pcd_archivo(r->cd, &r->o, r->d) ? -3 : r->o.res;
    return !r->archivo || r->archivo(r->ctx, &r->o, r->d) ? -3 : r->o.res; }
/* una ruta «S:\...» de DOS a la nuestra (sin la letra); 0 si no es de esta unidad */
static int ruta(struct pc_red *r, struct pcc *c, uint32_t a, char *o)
{
    uint8_t x = l8(c, a); if (x >= 'a') x = (uint8_t)(x - 32);
    if (l8(c, a + 1) != ':') return 0;
    r->en_cd = r->cd && r->cd->letra >= 0 && x == 'A' + r->cd->letra;
    if (!r->en_cd && (r->unidad < 0 || x != 'A' + r->unidad)) return 0;
    uint32_t i = 0; for (; i + 1 < PCR_RUTA; i++) { uint8_t ch = l8(c, a + 2 + i); if (!ch) break; o[i] = (char)(ch >= 'a' && ch <= 'z' ? ch - 32 : ch); }
    o[i] = 0;
    return 1;
}
static void copia(char *d, const char *s) { uint32_t i = 0; for (; i + 1 < PCR_RUTA && s[i]; i++) d[i] = s[i]; d[i] = 0; }
/* separa «\DIR\MASCARA»: deja la carpeta en p y la mascara, de 11 signos con ?, en t */
static void mascara(char *p, uint8_t *t)
{
    int n = 0, b = -1; for (; p[n]; n++) if (p[n] == '\\') b = n;
    const char *s = p + b + 1; int i = 0;
    for (int k = 0; k < 11; k++) t[k] = ' ';
    for (; *s && *s != '.'; s++) { if (*s == '*') while (i < 8) t[i++] = '?'; else if (i < 8) t[i++] = (uint8_t)*s; }
    if (*s == '.') for (i = 8, s++; *s; s++) { if (*s == '*') while (i < 11) t[i++] = '?'; else if (i < 11) t[i++] = (uint8_t)*s; }
    p[b < 0 ? 0 : b] = 0;
}
static int casa(const uint8_t *t, const uint8_t *n) { for (int i = 0; i < 11; i++) if (t[i] != '?' && t[i] != n[i]) return 0; return 1; }
/* una foto de la carpeta: la busqueda sigue sobre ella aunque entre medias se borren archivos (DEL *.*) */
static int foto(struct pc_red *r, const char *p, int k)
{
    if (k < 0) { k = 0; for (int i = 1; i < PCN_LISTAS; i++) if (r->l[i].uso < r->l[k].uso) k = i; }
    copia(r->l[k].ruta, p); r->l[k].n = 0; r->l[k].uso = ++r->uso;
    if (!++r->id) r->id = 1;
    r->l[k].id = r->id;
    while (r->l[k].n < PCR_ENTS) {
        copia(r->o.ruta, p); r->o.off = r->l[k].n; int e = pide(r, PCR_LISTA); if (e < 0) { r->l[k].id = 0; return e; }
        for (int i = 0; i < e && r->l[k].n < PCR_ENTS; i++) __builtin_memcpy(&r->l[k].e[r->l[k].n++], r->d + (uint32_t)i * sizeof(struct pcr_ent), sizeof(struct pcr_ent));
        if (!r->o.mas || !e) break;
    }
    return k;
}
static int sigue(struct pc_red *r, struct pcc *c)
{
    uint32_t s = r->sda + SDA_SDB, f = r->sda + SDA_FICHA, i = l16(c, s + 13), id = l16(c, s + 15); int k = 0;
    uint8_t t[11], at = l8(c, s + 12); for (uint32_t j = 0; j < 11; j++) t[j] = l8(c, s + 1 + j);
    while (k < PCN_LISTAS && (r->l[k].id != id || !id)) k++;
    if (k == PCN_LISTAS) return -18;
    r->l[k].uso = ++r->uso;
    for (; i < r->l[k].n; i++) {
        const struct pcr_ent *e = &r->l[k].e[i];
        if ((e->attr & 0x16 & ~at) || !casa(t, e->nombre)) continue;
        for (uint32_t j = 0; j < 32; j++) pcc_e8(c, f + j, 0);
        for (uint32_t j = 0; j < 11; j++) pcc_e8(c, f + j, e->nombre[j]);
        pcc_e8(c, f + 11, e->attr); e16(c, f + 22, e->hora); e16(c, f + 24, e->fecha); e32(c, f + 28, e->tam);
        e16(c, s + 13, i + 1);
        return 0;
    }
    e16(c, s + 13, i);
    return -18;
}
static int asa_nueva(struct pc_red *r, const char *p) { for (int i = 0; i < PCN_ASAS; i++) if (!r->asa[i][0]) { copia(r->asa[i], p); return i; } return -4; }
static int unidad(const struct pc_red *r) { return r->en_cd ? r->cd->letra : r->unidad; }
/* abre: rellena la SFT que da DOS en ES:DI */
static int abre(struct pc_red *r, struct pcc *c, const char *p, uint32_t s)
{
    const struct pcr_ent *e = &r->o.e; int h;
    if (e->attr & 0x10) return -5;
    if ((h = asa_nueva(r, p)) < 0) return h;
    uint32_t modo = l16(c, s + 2); e16(c, s + 2, modo & 0x8000 ? modo | 0xF0 : modo & 0xFF);
    pcc_e8(c, s + 4, e->attr); e16(c, s + 5, 0x8040u | (uint32_t)unidad(r)); e32(c, s + 7, 0); e16(c, s + 0x0B, (uint32_t)h);
    e16(c, s + 0x0D, e->hora); e16(c, s + 0x0F, e->fecha); e32(c, s + 0x11, e->tam); e32(c, s + 0x15, 0);
    e16(c, s + 0x19, 0xFFFF); e16(c, s + 0x1B, 0xFFFF); e16(c, s + 0x1D, 0); pcc_e8(c, s + 0x1F, 0xFF);
    for (uint32_t i = 0; i < 11; i++) pcc_e8(c, s + 0x20 + i, e->nombre[i]);
    return 0;
}
/* 0 hecho; <0, el error de DOS; 1: no es para nosotros */
static int hace(struct pc_red *r, struct pc_maq *m)
{
    struct pcc *c = &m->c;
    uint32_t al = c->r[PC_AX].b[0], esdi = c->s[PC_ES].base + R(PC_DI), pila = c->s[PC_SS].base + ((R(PC_SP) + 10u) & 0xFFFF);
    char p[PCR_RUTA]; int e, k; uint8_t t[11];
    if (!r->puesta) return 1;
    switch (al) {
    case 0x00: c->r[PC_AX].b[0] = 0xFF; return 0;
    case 0x06: case 0x07: case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x21: {
        uint32_t fl = l16(c, esdi + 5), h = l16(c, esdi + 0x0B), pos = l32(c, esdi + 0x15), tam = l32(c, esdi + 0x11), modo = l16(c, esdi + 2) & 3;
        r->en_cd = r->cd && r->cd->letra >= 0 && (fl & 0x3F) == (uint32_t)r->cd->letra;
        if (!(fl & 0x8000) || (!r->en_cd && (r->unidad < 0 || (fl & 0x3F) != (uint32_t)r->unidad))) return 1;
        if (h >= PCN_ASAS || !r->asa[h][0]) return -6;
        if (al == 0x06) { uint32_t n = l16(c, esdi); if (n) e16(c, esdi, --n); if (!n) r->asa[h][0] = 0; return 0; }
        if (al == 0x07 || al == 0x0A || al == 0x0B) return 0;
        if (al == 0x21) { uint32_t v = tam + ((uint32_t)R(PC_CX) << 16 | R(PC_DX)); R(PC_AX) = (uint16_t)v; R(PC_DX) = (uint16_t)(v >> 16); return 0; }
        uint32_t dta = (l16(c, r->sda + SDA_DTA + 2) << 4) + l16(c, r->sda + SDA_DTA), n = R(PC_CX), hecho = 0;
        if (al == 0x08) {
            if (modo == 1) return -5;
            while (hecho < n) {
                copia(r->o.ruta, r->asa[h]); r->o.off = pos + hecho; r->o.n = n - hecho > PCR_MAX ? PCR_MAX : n - hecho;
                uint32_t q = r->o.n; e = pide(r, PCR_LEE); if (e < 0) return e;
                for (int i = 0; i < e; i++) pcc_e8(c, dta + hecho + (uint32_t)i, r->d[i]);
                hecho += (uint32_t)e; if ((uint32_t)e < q) break;
            }
        } else {
            if (!modo || r->en_cd) return -5;
            if (!n) { copia(r->o.ruta, r->asa[h]); r->o.off = pos; r->o.n = 0; e = pide(r, PCR_ESCRIBE); if (e < 0) return e; e32(c, esdi + 0x11, pos); return 0; }
            while (hecho < n) {
                uint32_t q = n - hecho > PCR_MAX ? PCR_MAX : n - hecho; for (uint32_t i = 0; i < q; i++) r->d[i] = pcc_l8(c, dta + hecho + i);
                copia(r->o.ruta, r->asa[h]); r->o.off = pos + hecho; r->o.n = q; e = pide(r, PCR_ESCRIBE); if (e < 0) return e;
                hecho += (uint32_t)e; if ((uint32_t)e < q) break;
            }
            if (pos + hecho > tam) e32(c, esdi + 0x11, pos + hecho);
        }
        e32(c, esdi + 0x15, pos + hecho); R(PC_CX) = (uint16_t)hecho;
        return 0; }
    case 0x0C: {
        if (!ruta(r, c, esdi, p)) return 1;
        if ((e = pide(r, PCR_SITIO)) < 0) return e;
        if (r->en_cd) { uint32_t s = r->o.total / 2, g = 1; while (s / g > 65535) g *= 2; R(PC_AX) = (uint16_t)g; R(PC_BX) = (uint16_t)(s / g); R(PC_CX) = 2048; R(PC_DX) = 0; return 0; }
        uint32_t a = r->o.total / 32, b = r->o.mas / 32;                    /* grupos de 32 KB: DOS no cuenta mas de 2 GB */
        R(PC_AX) = 1; R(PC_BX) = (uint16_t)(a > 65535 ? 65535 : a); R(PC_CX) = 32768; R(PC_DX) = (uint16_t)(b > 65535 ? 65535 : b);
        return 0; }
    case 0x1C: { int u = l8(c, r->sda + SDA_SDB); r->en_cd = r->cd && r->cd->letra >= 0 && (u & 0x9F) == (0x80 | r->cd->letra); if (!r->en_cd && (r->unidad < 0 || (u & 0x9F) != (0x80 | r->unidad))) return 1; return sigue(r, c); }
    case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x0E: case 0x0F: case 0x11: case 0x13: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1B: case 0x2E: break;
    default: return 1;
    }
    if (!ruta(r, c, r->sda + SDA_FN1, p)) return 1;
    copia(r->o.ruta, p);
    switch (al) {
    case 0x01: case 0x02: return pide(r, PCR_RMDIR);
    case 0x03: case 0x04: return pide(r, PCR_MKDIR);
    case 0x05: e = pide(r, PCR_ATTR); return e ? -3 : r->o.e.attr & 0x10 ? 0 : -3;
    case 0x0E: e = pide(r, PCR_ATTR); return e;                              /* los atributos de DOS no se guardan: se aceptan */
    case 0x0F: if ((e = pide(r, PCR_ATTR))) return e; R(PC_AX) = r->o.e.attr; R(PC_BX) = (uint16_t)(r->o.e.tam >> 16); R(PC_DI) = (uint16_t)r->o.e.tam; R(PC_CX) = r->o.e.hora; R(PC_DX) = r->o.e.fecha; return 0;
    case 0x11: { if (!ruta(r, c, r->sda + SDA_FN2, r->o.a)) return -17; return pide(r, PCR_RENOMBRA); }
    case 0x13: {                                                            /* puede llevar comodines */
        int hay = 0, n = 0; for (int i = 0; p[i]; i++) if (p[i] == '?' || p[i] == '*') hay = 1;
        if (!hay) return pide(r, PCR_BORRA);
        mascara(p, t); if ((k = foto(r, p, -1)) < 0) return k;
        for (uint32_t i = 0; i < r->l[k].n; i++) {
            const struct pcr_ent *x = &r->l[k].e[i]; if ((x->attr & 0x10) || !casa(t, x->nombre)) continue;
            copia(r->o.ruta, p); uint32_t q = 0; while (r->o.ruta[q]) q++;
            if (q + 14 >= PCR_RUTA) return -3;
            r->o.ruta[q++] = '\\'; for (int j = 0; j < 11; j++) { if (j == 8 && x->nombre[8] != ' ') r->o.ruta[q++] = '.'; if (x->nombre[j] != ' ') r->o.ruta[q++] = (char)x->nombre[j]; }
            r->o.ruta[q] = 0; if ((e = pide(r, PCR_BORRA))) return e;
            n++;
        }
        return n ? 0 : -2; }
    case 0x16: if ((e = pide(r, PCR_ATTR))) return e; return abre(r, c, p, esdi);
    case 0x17: case 0x18: if ((e = pide(r, PCR_CREA))) return e; e16(c, esdi + 2, (l16(c, esdi + 2) & 0xFFF0u) | 2); (void)pila; return abre(r, c, p, esdi);
    case 0x2E: {
        uint32_t ac = l16(c, r->sda + SDA_ACCION), mo = l16(c, r->sda + SDA_XMODO), que = 1;
        e = pide(r, PCR_ATTR);
        if (e == -2) { if (!(ac & 0x10)) return -2; que = 2; } else if (e) return e; else if (!(ac & 3)) return -80; else if (ac & 2) que = 3;
        if (que > 1) { copia(r->o.ruta, p); if ((e = pide(r, PCR_CREA))) return e; }
        e16(c, esdi + 2, (l16(c, esdi + 2) & 0xFF00u) | (mo & 0x7F));
        if ((e = abre(r, c, p, esdi))) return e;
        R(PC_CX) = (uint16_t)que; return 0; }
    default: {                                                              /* 19h, 1Bh: la primera de una busqueda */
        uint32_t s = r->sda + SDA_SDB; uint8_t at = l8(c, r->sda + SDA_ATTR);
        if (at == 8) {                                                      /* la etiqueta: solo la tiene un CD */
            struct pcr_ent *x; if (!r->en_cd || (k = foto(r, "", -1)) < 0) return -18;
            x = &r->l[k].e[0]; __builtin_memset(x, 0, sizeof *x); if (pcd_etiqueta(r->cd, x->nombre)) return -18;
            x->attr = 8; r->l[k].n = 1; mascara(p, t); goto guarda;
        }
        mascara(p, t); if ((k = foto(r, p, -1)) < 0) return k == -2 ? -3 : k;
guarda:
        pcc_e8(c, s, (uint8_t)(0x80 | unidad(r))); for (uint32_t i = 0; i < 11; i++) pcc_e8(c, s + 1 + i, t[i]);
        pcc_e8(c, s + 12, at); e16(c, s + 13, 0); e16(c, s + 15, r->l[k].id); e32(c, s + 17, 0);
        return sigue(r, c); }
    }
}
/* SOMA_1261_UNIDADES: D: y S: se ponian con una linea en el AUTOEXEC.BAT de C:, que solo se escribia al encender y si ya habia uno: con un DOS recien instalado, arrancando de
 * un disquete o con el C: de Windows 95, que no trae AUTOEXEC.BAT, no estaban. Ahora las pone la BIOS (tests/asm/pc_s_rom_1261.asm). Aqui se engancha: INT 2Fh e INT 28h, una
 * vez, cuando el interprete de ordenes ya ha puesto sus INT 2Eh, 23h o 24h, que hasta entonces son las del nucleo de DOS. Lo demas pasa dentro, cuando se puede llamar a DOS */
#define ROMS 0xDA00u
void pcn_vigila(struct pc_red *r, struct pc_maq *m)
{
    struct pcc *c = &m->c; if (r->gancho || r->puesta || ((c->cr0 & 1) && !(c->fl & PF_VM)) || (!r->archivo && !(r->cd && r->cd->pide))) return;
    uint32_t s20 = l16(c, 0x82), s21 = l16(c, 0x86), s2e = l16(c, 0xBA), v2f = l32(c, 0xBC), v28 = l32(c, 0xA0);
    uint32_t s23 = l16(c, 0x8E), s24 = l16(c, 0x92); int hay = (s2e && s2e < 0xF000 && s2e != s20) || (s23 && s23 == s24 && s23 < 0xF000 && s23 != s20);      /* FreeCOM no pone la 2Eh, pero si las 23h y 24h */
    if (!s21 || s21 >= 0xF000 || !hay || !v2f || !v28 || v2f >> 16 >= 0xF000) return;
    /* SOMA_1263_EMM386: con un gestor de memoria (EMM386, JEMM386), DOS corre en modo virtual y tambien vale. En Windows no: de eso se cuida la ROM (instala) */
    r->gancho = 1; __builtin_memcpy(m->rom + ROMS, PC_SROM, sizeof PC_SROM); __builtin_memcpy(m->rom + ROMS, &v2f, 4); __builtin_memcpy(m->rom + ROMS + 4, &v28, 4);
    e32(c, 0xBC, 0xF0000000u | (ROMS + 0x20)); e32(c, 0xA0, 0xF0000000u | (ROMS + 0x42));
}
int pcn_servicio(struct pc_red *r, struct pc_maq *m, uint8_t n)
{
    if (n == 0xFE) { pcn_vigila(r, m); return 0; }
    if (n == 0xFF) { pcn_reinicia(r); if (r->cd) pcd_reinicia(r->cd); return 0; }
    struct pcc *c = &m->c; uint32_t f = pcc_flags(c) & ~(uint32_t)(PF_C | PF_Z); int e;
    if (n == 0x82) { pcc_flags_pon(c, f | (r->puesta ? PF_Z : 0) | (r->archivo ? 0 : PF_C)); R(PC_AX) = (uint16_t)r->unidad; R(PC_BX) = r->cd && r->cd->pide ? 1 : 0; return 0; }     /* BX: hay lector de CD */
    if (n == 0x83) { r->pet = (uint32_t)c->s[PC_ES].sel << 16 | R(PC_BX); return 0; }
    if (n == 0x86) { c->s[PC_ES].sel = (uint16_t)(r->pet >> 16); c->s[PC_ES].base = (r->pet >> 16) << 4; R(PC_BX) = (uint16_t)r->pet; R(PC_CX) = (uint16_t)(r->cd ? r->cd->letra : 0); return 0; }
    if (n == 0x87) { int ya = r->puesta || ++r->veces > 40; pcc_flags_pon(c, f | (ya ? PF_Z : 0)); R(PC_BX) = ya ? R(PC_BX) : (uint16_t)((r->cd && r->cd->pide ? 1 : 0) | (r->archivo ? 0x100 : 0)); return 0; }
    if (n == 0x81) {                                                        /* DL: la letra de la carpeta, o FFh; DH: la del CD, o FFh; ES:BX: la cabecera del controlador */
        r->unidad = c->r[PC_DX].b[0] == 0xFF ? -1 : c->r[PC_DX].b[0]; r->sda = c->s[PC_DS].base + R(PC_SI); r->puesta = 1;
        if (r->cd && c->r[PC_DX].b[1] != 0xFF) { r->cd->letra = c->r[PC_DX].b[1]; r->cd->cab = (uint32_t)c->s[PC_ES].sel << 16 | R(PC_BX); if (c->s[PC_ES].sel == 0xF000) m->rom[ROMS + 0x1C] = (uint8_t)(r->cd->letra + 1); }
        return 0; }
    if (c->r[PC_AX].b[1] == 0x15) {                                         /* MSCDEX */
        e = r->cd ? pcd_int2f(r->cd, m) : -1; if (e > 0) R(PC_AX) = (uint16_t)e;
        pcc_flags_pon(c, e < 0 ? f : f | PF_Z | (e ? PF_C : 0)); return 0; }
    e = hace(r, m);                                                         /* Z: atendida. C: con error, en AX */
    if (e == 1) { pcc_flags_pon(c, f); return 0; }
    if (e < 0) R(PC_AX) = (uint16_t)-e;
    pcc_flags_pon(c, f | PF_Z | (e < 0 ? PF_C : 0));
    return 0;
}
