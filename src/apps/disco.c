/* SOMA_715_NEOGEO_CD: ver disco.h */
#include "disco.h"

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static char may(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static const char MAGIA[8] = { 'S', 'O', 'M', 'A', 'C', 'D', '0', '1' };

int disco_es_ext(const char *r)
{
    if (!r) return 0;
    const char *e = 0;
    for (const char *p = r; *p; p++) if (*p == '.') e = p;
    if (!e || !e[1] || !e[2] || !e[3] || e[4]) return 0;
    char a = may(e[1]), b = may(e[2]), c = may(e[3]);
    return (a == 'C' && b == 'U' && c == 'E') || (a == 'I' && b == 'S' && c == 'O');
}

/* ================================================================ el .cue */
static int palabra(const char **pp, const char *fin, char *o, int cap)   /* una palabra o algo "entre comillas" */
{
    const char *p = *pp; int k = 0;
    while (p < fin && (*p == ' ' || *p == '\t')) p++;
    if (p < fin && *p == '"') {
        p++;
        while (p < fin && *p != '"') { if (k + 1 < cap) o[k++] = *p; p++; }
        if (p < fin) p++;
    } else while (p < fin && *p != ' ' && *p != '\t') { if (k + 1 < cap) o[k++] = *p; p++; }
    o[k] = 0; *pp = p;
    return k;
}
static int igual(const char *a, const char *b) { while (*a && *b && may(*a) == may(*b)) { a++; b++; } return !*a && !*b; }
static int tiempo(const char *s, uint32_t *f)                            /* mm:ss:ff a sectores (75 por segundo) */
{
    uint32_t v[3] = { 0, 0, 0 }; int k = 0, dig = 0;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') { v[k] = v[k] * 10 + (uint32_t)(*s - '0'); dig = 1; if (v[k] > 100000) return -1; }
        else if (*s == ':' && k < 2 && dig) { k++; dig = 0; }
        else return -1;
    }
    if (k != 2 || !dig || v[1] >= 60 || v[2] >= 75) return -1;
    *f = (v[0] * 60 + v[1]) * 75 + v[2];
    return 0;
}
int disco_cue(const char *txt, uint32_t n, struct disco_cue *c)
{
    for (uint32_t i = 0; i < sizeof *c; i++) ((uint8_t *)c)[i] = 0;
    int pista = -1;
    for (uint32_t i = 0; i < n; ) {
        uint32_t j = i; while (j < n && txt[j] != '\n' && txt[j] != '\r') j++;
        const char *p = txt + i, *fin = txt + j;
        i = j + 1;
        char w[DISCO_NOMBRE], x[DISCO_NOMBRE], y[24];
        if (!palabra(&p, fin, w, sizeof w)) continue;
        if (igual(w, "FILE")) {
            if (c->narch >= DISCO_ARCH || !palabra(&p, fin, x, sizeof x)) return -1;
            for (int k = 0; k < DISCO_NOMBRE; k++) { c->arch[c->narch][k] = x[k]; if (!x[k]) break; }
            c->narch++;
        } else if (igual(w, "TRACK")) {
            if (!c->narch || c->n >= DISCO_PISTAS || !palabra(&p, fin, x, sizeof x) || !palabra(&p, fin, y, sizeof y)) return -1;
            uint32_t num = 0; for (const char *q = x; *q; q++) { if (*q < '0' || *q > '9') return -1; num = num * 10 + (uint32_t)(*q - '0'); }
            if (!num || num > 99) return -1;
            pista = c->n++;
            c->p[pista].num = (uint8_t)num; c->p[pista].archivo = (uint8_t)(c->narch - 1);
            if (igual(y, "AUDIO")) { c->p[pista].tipo = DP_AUDIO; c->p[pista].tam_sector = 2352; }
            else if (igual(y, "MODE1/2048")) { c->p[pista].tipo = DP_DATOS; c->p[pista].tam_sector = 2048; }
            else if (igual(y, "MODE1/2352")) { c->p[pista].tipo = DP_MODO1; c->p[pista].tam_sector = 2352; }
            else if (igual(y, "MODE2/2352")) { c->p[pista].tipo = DP_MODO2; c->p[pista].tam_sector = 2352; }
            else return -1;
            c->p[pista].idx1 = 0xFFFFFFFFu;
        } else if (igual(w, "INDEX")) {
            if (pista < 0 || !palabra(&p, fin, x, sizeof x) || !palabra(&p, fin, y, sizeof y)) return -1;
            uint32_t f;
            if (tiempo(y, &f)) return -1;
            if (igual(x, "01") || igual(x, "1")) c->p[pista].idx1 = f;
        } else if (igual(w, "PREGAP")) {
            uint32_t f;
            if (pista < 0 || !palabra(&p, fin, y, sizeof y) || tiempo(y, &f)) return -1;
            c->p[pista].pregap = f;
        }
    }
    if (!c->n) return -1;
    for (int k = 0; k < c->n; k++) {
        if (c->p[k].idx1 == 0xFFFFFFFFu) return -1;
        if (k && c->p[k].archivo == c->p[k - 1].archivo && (c->p[k].idx1 <= c->p[k - 1].idx1 || c->p[k].tam_sector != c->p[k - 1].tam_sector)) return -1;
        if (k && c->p[k].archivo < c->p[k - 1].archivo) return -1;
    }
    return 0;
}

/* ================================================================ la cabecera del contenedor */
uint64_t disco_arma(const struct disco_cue *c, const uint64_t *tam, uint8_t *cab)
{
    for (uint32_t i = 0; i < DISCO_CAB; i++) cab[i] = 0;
    for (int i = 0; i < 8; i++) cab[i] = (uint8_t)MAGIA[i];
    uint64_t off = DISCO_CAB; uint32_t lba = 0; int n = 0;
    if (!c) {                                                             /* un .iso: una pista de datos de 2048 */
        if (!tam[0] || tam[0] % 2048 || tam[0] > 0xF0000000ull) return 0;
        uint8_t *q = cab + 64;
        q[0] = 1; q[1] = DP_DATOS; q[2] = 0x00; q[3] = 0x08;
        pon32(q + 4, 0); pon32(q + 8, DISCO_CAB); pon32(q + 12, (uint32_t)(tam[0] / 2048));
        pon32(cab + 8, 1); pon32(cab + 12, (uint32_t)(tam[0] / 2048));
        return DISCO_CAB + tam[0];
    }
    for (int f = 0; f < c->narch; f++) {
        int pr = -1;
        for (int k = 0; k < c->n; k++) if (c->p[k].archivo == f) { pr = k; break; }
        if (pr < 0) { off += tam[f]; continue; }                          /* un archivo sin pistas: va igual (no se usa) */
        uint32_t ts = c->p[pr].tam_sector, sect = (uint32_t)(tam[f] / ts);
        if (!sect || tam[f] > 0xF0000000ull) return 0;
        for (int k = pr; k < c->n && c->p[k].archivo == f; k++) {
            lba += c->p[k].pregap;
            uint32_t ini = c->p[k].idx1, sig = k + 1 < c->n && c->p[k + 1].archivo == f ? c->p[k + 1].idx1 : sect;
            if (ini >= sect || sig > sect || sig <= ini) return 0;
            uint8_t *q = cab + 64 + n * 16;
            q[0] = c->p[k].num; q[1] = c->p[k].tipo; q[2] = (uint8_t)ts; q[3] = (uint8_t)(ts >> 8);
            pon32(q + 4, lba + ini); pon32(q + 8, (uint32_t)(off + (uint64_t)ini * ts)); pon32(q + 12, sig - ini);
            n++;
        }
        lba += sect;
        off += tam[f];
        if (off > 0xF0000000ull) return 0;
    }
    if (!n) return 0;
    pon32(cab + 8, (uint32_t)n); pon32(cab + 12, lba);
    return off;
}
int disco_es_cab(const uint8_t *cab, uint32_t n)
{
    if (!cab || n < DISCO_CAB) return 0;
    for (int i = 0; i < 8; i++) if (cab[i] != (uint8_t)MAGIA[i]) return 0;
    uint32_t np = le32(cab + 8);
    return np >= 1 && np <= DISCO_PISTAS;
}
uint32_t disco_marcas(const uint8_t *cab) { return le32(cab + 16); }
const uint8_t *disco_sector0(const uint8_t *cab) { return cab + 2048; }

/* donde estan los datos de un sector en el contenedor (o 0) */
static uint64_t dir_datos(const uint8_t *cab, uint32_t lba)
{
    uint32_t np = le32(cab + 8);
    for (uint32_t i = 0; i < np && i < DISCO_PISTAS; i++) {
        const uint8_t *q = cab + 64 + i * 16;
        uint32_t ini = le32(q + 4), s = le32(q + 12), ts = (uint32_t)(q[2] | q[3] << 8);
        if (lba < ini || lba - ini >= s || q[1] == DP_AUDIO) continue;
        return (uint64_t)le32(q + 8) + (uint64_t)(lba - ini) * ts + (q[1] == DP_MODO1 ? 16u : q[1] == DP_MODO2 ? 24u : 0u);
    }
    return 0;
}
int disco_completa(uint8_t *cab, disco_lee_fn lee, void *ctx)
{
    uint8_t s[2048];
    uint64_t o = dir_datos(cab, 0);
    if (o && !lee(ctx, o, s, 512)) for (int i = 0; i < 512; i++) cab[2048 + i] = s[i];
    o = dir_datos(cab, 16);
    if (!o || lee(ctx, o, s, 2048) || s[0] != 1 || s[1] != 'C' || s[2] != 'D' || s[3] != '0' || s[4] != '0' || s[5] != '1') return 0;   /* no es ISO 9660 */
    for (int i = 0; i < 32; i++) cab[20 + i] = s[40 + i] >= 32 && s[40 + i] < 127 ? s[40 + i] : ' ';
    uint32_t rl = le32(s + 156 + 2), rt = le32(s + 156 + 10), marcas = 0;
    if (rt > 32u * 2048u) rt = 32u * 2048u;
    for (uint32_t k = 0; k * 2048u < rt && !marcas; k++) {
        o = dir_datos(cab, rl + k);
        if (!o || lee(ctx, o, s, 2048)) break;
        for (uint32_t p = 0; p + 33 < 2048 && s[p]; p += s[p]) {
            uint32_t ln = s[p + 32];
            if (s[p] < 33 || p + 33 + ln > 2048) break;
            const char *nm = (const char *)s + p + 33; const char *ipl = "IPL.TXT"; uint32_t j = 0;
            while (j < ln && ipl[j] && may(nm[j]) == ipl[j]) j++;
            if (!ipl[j] && (j == ln || nm[j] == ';')) marcas |= DM_IPL;
        }
    }
    pon32(cab + 16, marcas);
    return 0;
}

/* ================================================================ el disco abierto */
int disco_abre(struct disco *d, const uint8_t *img, uint32_t tam)
{
    if (!disco_es_cab(img, tam)) return -1;
    d->img = img; d->tam = tam; d->n = (int)le32(img + 8); d->fin = le32(img + 12); d->marcas = le32(img + 16);
    int k = 0;
    for (int i = 0; i < 32; i++) d->volumen[i] = (char)img[20 + i];
    k = 32; while (k && d->volumen[k - 1] == ' ') k--;
    d->volumen[k] = 0;
    for (int i = 0; i < d->n; i++) {
        const uint8_t *q = img + 64 + i * 16; struct disco_pista *p = &d->p[i];
        p->num = q[0]; p->tipo = q[1]; p->tam_sector = (uint16_t)(q[2] | q[3] << 8); p->lba = le32(q + 4); p->off = le32(q + 8); p->sectores = le32(q + 12);
        if (p->tipo > DP_AUDIO || (p->tam_sector != 2048 && p->tam_sector != 2352) || (p->tipo == DP_DATOS) != (p->tam_sector == 2048)) return -1;
        if (p->off < DISCO_CAB || p->off > tam) return -1;
        uint32_t cabe = (tam - p->off) / p->tam_sector;
        if (p->sectores > cabe) p->sectores = cabe;                       /* un archivo mas corto de lo que dice: hasta donde llega */
        if (i && p->lba < d->p[i - 1].lba + d->p[i - 1].sectores) return -1;
    }
    if (d->n && d->fin < d->p[d->n - 1].lba + d->p[d->n - 1].sectores) d->fin = d->p[d->n - 1].lba + d->p[d->n - 1].sectores;
    return 0;
}
int disco_pista(const struct disco *d, uint32_t lba)
{
    for (int i = 0; i < d->n; i++) if (lba >= d->p[i].lba && lba - d->p[i].lba < d->p[i].sectores) return i;
    return -1;
}
const uint8_t *disco_datos(const struct disco *d, uint32_t lba)
{
    int i = disco_pista(d, lba);
    if (i < 0 || d->p[i].tipo == DP_AUDIO) return 0;
    const struct disco_pista *p = &d->p[i];
    return d->img + p->off + (uint64_t)(lba - p->lba) * p->tam_sector + (p->tipo == DP_MODO1 ? 16u : p->tipo == DP_MODO2 ? 24u : 0u);
}
const uint8_t *disco_audio(const struct disco *d, uint32_t lba)
{
    int i = disco_pista(d, lba);
    if (i < 0 || d->p[i].tipo != DP_AUDIO) return 0;
    return d->img + d->p[i].off + (uint64_t)(lba - d->p[i].lba) * 2352u;
}
int disco_busca(const struct disco *d, const char *nombre, uint32_t *lba, uint32_t *tam)
{
    const uint8_t *s = disco_datos(d, 16);
    if (!s || s[0] != 1 || s[1] != 'C' || s[2] != 'D' || s[3] != '0' || s[4] != '0' || s[5] != '1') return -1;
    uint32_t rl = le32(s + 156 + 2), rt = le32(s + 156 + 10);
    if (rt > 64u * 2048u) rt = 64u * 2048u;
    uint32_t largo = 0; while (nombre[largo] && nombre[largo] != ';') largo++;
    for (uint32_t k = 0; k * 2048u < rt; k++) {
        const uint8_t *b = disco_datos(d, rl + k);
        if (!b) return -1;
        for (uint32_t p = 0; p + 33 < 2048 && b[p]; p += b[p]) {
            uint32_t ln = b[p + 32];
            if (b[p] < 33 || p + 33 + ln > 2048) break;
            const char *nm = (const char *)b + p + 33;
            uint32_t m = 0; while (m < ln && nm[m] != ';') m++;
            if (m != largo || (b[p + 25] & 2)) continue;                    /* los directorios no */
            uint32_t j = 0; while (j < m && may(nm[j]) == may(nombre[j])) j++;
            if (j == m) { *lba = le32(b + p + 2); *tam = le32(b + p + 10); return 0; }
        }
    }
    return -1;
}
