/* SOMA_434_APAGADO: ver acpi_s5.h */
#include "acpi_s5.h"

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32; }
static void gas(const uint8_t *p, struct s5_gas *g) { g->space = p[0]; g->bits = p[1]; g->off = p[2]; g->acc = p[3]; g->addr = le64(p + 4); }

int s5_fadt_parse(const uint8_t *t, uint32_t len, struct s5_fadt *o)
{
    uint8_t *z = (uint8_t *)o; for (uint32_t i = 0; i < sizeof *o; i++) z[i] = 0;
    if (!t || len < 116 || t[0] != 'F' || t[1] != 'A' || t[2] != 'C' || t[3] != 'P') return -1;
    uint32_t L = le32(t + 4); if (L < len) len = L;
    if (len < 116) return -1;
    o->dsdt = le32(t + 40);
    o->smi_cmd = le32(t + 48); o->acpi_enable = t[52];
    uint32_t ea = le32(t + 56), eb = le32(t + 60), a = le32(t + 64), b = le32(t + 68);
    if (ea) { o->evta.space = 1; o->evta.bits = 16; o->evta.addr = ea; }
    if (eb) { o->evtb.space = 1; o->evtb.bits = 16; o->evtb.addr = eb; }
    if (a) { o->pm1a.space = 1; o->pm1a.bits = 16; o->pm1a.addr = a; }
    if (b) { o->pm1b.space = 1; o->pm1b.bits = 16; o->pm1b.addr = b; }
    o->hw_reduced = (le32(t + 112) >> 20) & 1;
    if (len >= 148) { uint64_t x = le64(t + 140); if (x) o->dsdt = x; }
    if (len >= 160) { struct s5_gas g; gas(t + 148, &g); if (g.addr && (g.space == 0 || g.space == 1)) o->evta = g; }
    if (len >= 172) { struct s5_gas g; gas(t + 160, &g); if (g.addr && (g.space == 0 || g.space == 1)) o->evtb = g; }
    if (len >= 184) { struct s5_gas g; gas(t + 172, &g); if (g.addr && (g.space == 0 || g.space == 1)) o->pm1a = g; }
    if (len >= 196) { struct s5_gas g; gas(t + 184, &g); if (g.addr && (g.space == 0 || g.space == 1)) o->pm1b = g; }
    if (len >= 256) { struct s5_gas g; gas(t + 244, &g); if (g.addr && (g.space == 0 || g.space == 1)) o->sleep_ctl = g; }
    return 0;
}

/* un entero AML: ZeroOp, OneOp, OnesOp, BytePrefix, WordPrefix, DWordPrefix, QWordPrefix. Devuelve los bytes usados (0 = no es) */
static uint32_t aml_int(const uint8_t *p, const uint8_t *e, uint64_t *v)
{
    if (p >= e) return 0;
    switch (p[0]) {
    case 0x00: *v = 0; return 1;
    case 0x01: *v = 1; return 1;
    case 0xFF: *v = ~0ULL; return 1;
    case 0x0A: if (e - p < 2) return 0; *v = p[1]; return 2;
    case 0x0B: if (e - p < 3) return 0; *v = (uint64_t)p[1] | (uint64_t)p[2] << 8; return 3;
    case 0x0C: if (e - p < 5) return 0; *v = le32(p + 1); return 5;
    case 0x0E: if (e - p < 9) return 0; *v = le64(p + 1); return 9;
    default: return 0;
    }
}
int s5_aml_find(const uint8_t *aml, uint32_t len, uint8_t *typa, uint8_t *typb)
{
    if (!aml || len < 8) return 0;
    const uint8_t *e = aml + len;
    for (const uint8_t *p = aml; p + 4 < e; p++) {
        if (p[0] != '_' || p[1] != 'S' || p[2] != '5' || p[3] != '_') continue;
        /* delante: NameOp (0x08), quiza con '\' o '^' en medio */
        const uint8_t *q = p - 1;
        while (q >= aml && (*q == '\\' || *q == '^')) q--;
        if (q < aml || *q != 0x08) continue;
        const uint8_t *k = p + 4;
        if (k >= e || *k != 0x12) continue;                                   /* PackageOp */
        k++;
        if (k >= e) continue;
        uint32_t nb = (uint32_t)(k[0] >> 6);                                  /* PkgLength: 1 a 4 bytes */
        if (k + 1 + nb > e) continue;
        k += 1 + nb;
        if (k >= e) continue;
        uint32_t n = *k++;                                                    /* NumElements */
        if (n < 1) continue;
        uint64_t va = 0, vb = 0; uint32_t u = aml_int(k, e, &va);
        if (!u) continue;
        k += u;
        if (n >= 2) { u = aml_int(k, e, &vb); if (!u) vb = va; } else vb = va;
        *typa = (uint8_t)(va & 7); *typb = (uint8_t)(vb & 7);
        return 1;
    }
    return 0;
}
uint16_t s5_pm1_valor(uint16_t antes, uint8_t typ, int con_en)
{
    uint16_t v = (uint16_t)((antes & ~(uint16_t)(7u << 10 | 1u << 13)) | (uint16_t)((typ & 7u) << 10));
    if (con_en) v |= (uint16_t)(1u << 13);
    return v;
}
uint8_t s5_sleepctl_valor(uint8_t typ) { return (uint8_t)(((typ & 7u) << 2) | (1u << 5)); }
