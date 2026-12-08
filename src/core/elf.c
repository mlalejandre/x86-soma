/* SOMA_PARCHE_016_EXEC: ver elf.h */
#include "elf.h"

#define PT_LOAD    1u
#define PT_DYNAMIC 2u
#define PT_INTERP  3u
#define ET_EXEC    2u
#define ET_DYN     3u
#define EM_X86_64  62u
#define PAGE       4096ULL

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }

const char *elf_strerror(int c)
{
    switch (c) {
    case ELF_OK: return "ok";
    case ELF_E_SIZE: return "archivo demasiado corto";
    case ELF_E_MAGIC: return "no es un ELF (firma incorrecta)";
    case ELF_E_FORMAT: return "formato no soportado (se exige ELF64 little-endian, ET_EXEC o PIE estatico, x86-64)";
    case ELF_E_PHDR: return "tabla de cabeceras de programa invalida";
    case ELF_E_UNSUPPORTED: return "enlazado dinamico/interprete no soportado";
    case ELF_E_SEGMENT: return "segmento fuera del archivo o de la ventana de usuario";
    case ELF_E_WX: return "segmento escribible y ejecutable a la vez (W^X)";
    case ELF_E_OVERLAP: return "segmentos que comparten pagina";
    case ELF_E_TOOBIG: return "programa demasiado grande";
    case ELF_E_ENTRY: return "punto de entrada fuera del codigo";
    case ELF_E_NOLOAD: return "sin segmentos cargables";
    default: return "error desconocido";
    }
}

int elf_parse(const uint8_t *img, size_t len, const struct elf_limits *lim, struct elf_image *out)
{
    if (!img || !lim || !out) return ELF_E_SIZE;
    out->entry = 0; out->nsegs = 0;
    if (len < 64) return ELF_E_SIZE;
    if (img[0] != 0x7F || img[1] != 'E' || img[2] != 'L' || img[3] != 'F') return ELF_E_MAGIC;
    if (img[4] != 2 /*64 bits*/ || img[5] != 1 /*little endian*/ || img[6] != 1 /*version*/) return ELF_E_FORMAT;
    uint16_t et = rd16(img + 16);
    if ((et != ET_EXEC && et != ET_DYN) || rd16(img + 18) != EM_X86_64) return ELF_E_FORMAT;
    int pie = et == ET_DYN;                     /* SOMA_576_DIRECCIONES_AZAR */
    out->pie = pie; out->span = 0; out->rela_off = 0; out->rela_n = 0;
    uint64_t base = pie ? 0 : lim->base;        /* un PIE va de 0 a span; se comprueba que quepa en el area */
    uint64_t dyn_off = 0, dyn_sz = 0; int ndyn = 0;
    if (rd32(img + 20) != 1) return ELF_E_FORMAT;

    uint64_t entry = rd64(img + 24);
    uint64_t phoff = rd64(img + 32);
    uint16_t phentsize = rd16(img + 54);
    uint16_t phnum = rd16(img + 56);
    if (phentsize != 56 || phnum == 0 || phnum > 16) return ELF_E_PHDR;
    uint64_t ph_bytes = (uint64_t)phnum * 56u;
    if (phoff > len || ph_bytes > len - phoff) return ELF_E_PHDR;

    if (pie) {                                  /* SOMA_576: un ET_DYN sin PT_DYNAMIC no es un PIE de los nuestros */
        int hay = 0;
        for (uint16_t i = 0; i < phnum; ++i) if (rd32(img + phoff + (uint64_t)i * 56u) == PT_DYNAMIC) hay = 1;
        if (!hay) return ELF_E_FORMAT;
    }
    uint64_t total_pages = 0;
    for (uint16_t i = 0; i < phnum; ++i) {
        const uint8_t *ph = img + phoff + (uint64_t)i * 56u;
        uint32_t type = rd32(ph);
        if (type == PT_INTERP) return ELF_E_UNSUPPORTED;
        if (type == PT_DYNAMIC) {
            if (!pie) return ELF_E_UNSUPPORTED;
            dyn_off = rd64(ph + 8); dyn_sz = rd64(ph + 32); ndyn++;
            if (ndyn > 1 || dyn_off > len || dyn_sz > len - dyn_off || (dyn_sz % 16) || dyn_sz > 4096) return ELF_E_UNSUPPORTED;
            continue;
        }
        if (type != PT_LOAD) continue;

        uint32_t flags  = rd32(ph + 4);
        uint64_t offset = rd64(ph + 8);
        uint64_t vaddr  = rd64(ph + 16);
        uint64_t filesz = rd64(ph + 32);
        uint64_t memsz  = rd64(ph + 40);

        if (memsz == 0) {                       /* PT_LOAD vacio (ld lo emite si no hay datos): se ignora */
            if (filesz != 0) return ELF_E_SEGMENT;
            continue;
        }
        if (out->nsegs >= ELF_MAX_SEGS) return ELF_E_TOOBIG;
        if (filesz > memsz) return ELF_E_SEGMENT;
        if (offset > len || filesz > len - offset) return ELF_E_SEGMENT;
        if (vaddr < base || vaddr - base > lim->area || memsz > lim->area - (vaddr - base)) return ELF_E_SEGMENT;
        if (pie && (vaddr % PAGE) != (offset % PAGE)) return ELF_E_SEGMENT;
        if (pie) { uint64_t e = (vaddr + memsz + PAGE - 1) & ~(PAGE - 1); if (e > out->span) out->span = e; }
        if ((flags & ELF_PF_W) && (flags & ELF_PF_X)) return ELF_E_WX;

        uint64_t first = vaddr / PAGE, last = (vaddr + memsz - 1) / PAGE;   /* sin desborde: vaddr+memsz <= base+area */
        for (int k = 0; k < out->nsegs; ++k) {
            uint64_t f2 = out->seg[k].vaddr / PAGE, l2 = (out->seg[k].vaddr + out->seg[k].memsz - 1) / PAGE;
            if (first <= l2 && f2 <= last) return ELF_E_OVERLAP;
        }
        total_pages += last - first + 1;
        if (total_pages > lim->max_pages) return ELF_E_TOOBIG;

        struct elf_seg *s = &out->seg[out->nsegs++];
        s->vaddr = vaddr; s->memsz = memsz; s->filesz = filesz; s->offset = offset; s->flags = flags;
    }
    if (out->nsegs == 0) return ELF_E_NOLOAD;

    int ok = 0;
    for (int k = 0; k < out->nsegs; ++k) {
        const struct elf_seg *s = &out->seg[k];
        if ((s->flags & ELF_PF_X) && entry >= s->vaddr && entry - s->vaddr < s->memsz) ok = 1;
    }
    if (!ok) return ELF_E_ENTRY;
    out->entry = entry;
    if (!pie) return ELF_OK;
    /* SOMA_576_DIRECCIONES_AZAR: solo reubicaciones RELATIVE (RELA), dentro de los segmentos; nada de bibliotecas ni simbolos */
    if (!ndyn || out->span > lim->area) return ELF_E_UNSUPPORTED;
    uint64_t rela = 0, relasz = 0, relaent = 24; int hay_rela = 0;
    for (uint64_t o = 0; o + 16 <= dyn_sz; o += 16) {
        uint64_t tag = rd64(img + dyn_off + o), val = rd64(img + dyn_off + o + 8);
        if (tag == 0) break;
        if (tag == 1 || tag == 3 || tag == 17 || tag == 18 || tag == 35 || tag == 36) {   /* NEEDED, PLTGOT, REL, RELSZ, RELRSZ, RELR */
            if (tag == 3 || ((tag == 18 || tag == 35) && val == 0)) continue;
            return ELF_E_UNSUPPORTED;
        }
        if (tag == 2 || tag == 23) { if (val) return ELF_E_UNSUPPORTED; continue; }   /* PLTRELSZ, JMPREL */
        if (tag == 7) { rela = val; hay_rela = 1; }
        else if (tag == 8) relasz = val;
        else if (tag == 9) relaent = val;
    }
    if (!hay_rela || !relasz) return ELF_OK;
    if (relaent != 24 || relasz % 24 || relasz > len) return ELF_E_UNSUPPORTED;
    int dentro = 0;                             /* la tabla tiene que estar en el archivo, dentro de un segmento */
    for (int k = 0; k < out->nsegs && !dentro; ++k) {
        const struct elf_seg *s = &out->seg[k];
        if (rela >= s->vaddr && rela - s->vaddr <= s->filesz && relasz <= s->filesz - (rela - s->vaddr)) { out->rela_off = s->offset + (rela - s->vaddr); dentro = 1; }
    }
    if (!dentro) return ELF_E_UNSUPPORTED;
    out->rela_n = relasz / 24;
    for (uint64_t i = 0; i < out->rela_n; ++i) {
        const uint8_t *r = img + out->rela_off + i * 24;
        uint64_t off = rd64(r), info = rd64(r + 8);
        uint32_t t = (uint32_t)info;
        if (t == 0) continue;                                      /* R_X86_64_NONE */
        if (t != 8 || (info >> 32)) return ELF_E_UNSUPPORTED;     /* solo R_X86_64_RELATIVE, sin simbolo */
        int ok2 = 0;
        for (int k = 0; k < out->nsegs && !ok2; ++k) { const struct elf_seg *s = &out->seg[k]; if (off >= s->vaddr && off - s->vaddr <= s->memsz && 8 <= s->memsz - (off - s->vaddr)) ok2 = 1; }
        if (!ok2) return ELF_E_SEGMENT;
    }
    return ELF_OK;
}

void elf_reubica(const uint8_t *img, const struct elf_image *im, uint64_t carga, void (*escribe)(void *ctx, uint64_t rel, uint64_t v), void *ctx)
{
    if (!im->pie) return;
    for (uint64_t i = 0; i < im->rela_n; ++i) {
        const uint8_t *r = img + im->rela_off + i * 24;
        if ((uint32_t)rd64(r + 8) != 8) continue;
        escribe(ctx, rd64(r), carga + rd64(r + 16));
    }
}
