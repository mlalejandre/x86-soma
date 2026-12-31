/* SOMA_1603_VIRTIO_GPU: controlador de pantalla para virtio-gpu en 2D.
 *
 * Es el primer controlador de SOMA que lleva la pantalla el solo: ni la deja puesta el firmware ni es la tarjeta Bochs. Pone el modo
 * (una imagen del tamano pedido en el anfitrion, enganchada a la salida 0), pone la memoria (del nucleo; el anfitrion la lee cuando se
 * le dice) y recibe de fb.c las zonas que cambian en cada cuadro: por cada una, una orden de pasar esa zona a la imagen y otra de que
 * se vea. Es la capacidad «salida propia con envio por zonas» de pantalla_ctl.h, y el camino que abrira despues cualquier otra
 * grafica con controlador propio (docs/GRAFICA_PLAN.md, fases B y D).
 *
 * Solo se usa si el dispositivo esta (1AF4:1050) y no se ha quitado con soma.virtiogpu=off. Si algo falla al poner el modo, fb.c
 * sigue con lo que hubiera (la tarjeta Bochs de -device virtio-vga, o nada). El puntero lo sigue pintando SOMA (el puntero por
 * hardware de virtio-gpu es el parche siguiente). */
#include "virtio_gpu.h"
#include "virtio_pci.h"
#include "vg_orden.h"
#include "fb.h"
#include "pmm.h"
#include "console.h"
#include "fwcfg.h"
extern int bootinfo_disabled(const char *name);

enum { VG_MAX_ZONAS = 6, VG_ESPERA_MS = 400 };
static struct vp_disp vd; static struct vp_cola vq;
static int vg_vivo;                                                   /* 1 = arrancado; 0 = no; -1 = dejo de contestar */
static const char *vg_mal;
static uint32_t *vg_mem; static uint32_t vg_w, vg_h, vg_id, vg_pags;
static uint32_t vg_n_ord, vg_n_zonas, vg_n_enteras, vg_n_fallos;
static struct vg_cab vg_resp[2 * VG_MAX_ZONAS];
static struct vg_pasa vg_op[VG_MAX_ZONAS]; static struct vg_vuelca vg_ov[VG_MAX_ZONAS];

/* una orden sola, esperando su respuesta. 0 = el dispositivo dijo que bien */
static int orden(const void *o, uint32_t n, void *resp, uint32_t nr, uint32_t espera_tipo)
{
    struct vp_trozo t[2] = { { o, n }, { resp, nr } };
    ((struct vg_cab *)resp)->tipo = 0;
    vp_lote(&vq);
    if (vp_pon(&vq, t, 1, 1) != 0 || vp_envia(&vq, VG_ESPERA_MS) != 0) { vg_vivo = -1; vg_mal = "el dispositivo no contesta"; return -1; }
    vg_n_ord++;
    if (((struct vg_cab *)resp)->tipo != espera_tipo) { vg_n_fallos++; vg_mal = "el dispositivo rechazo una orden"; return -2; }
    return 0;
}

static int ctl_modo(uint32_t ancho, uint32_t alto, volatile uint32_t **mem, uint32_t *paso)
{
    static struct vg_crea oc; static struct vg_memoria om; static struct vg_salida os; static struct vg_suelta ou; static struct vg_cab r;
    if (vg_vivo <= 0 || !ancho || !alto || ancho > 8192u || alto > 8192u) return -1;
    if (vg_mem && (ancho != vg_w || alto != vg_h)) {                  /* otro tamano: se suelta la imagen de antes */
        vg_o_salida(&os, 0, 0, 0); (void)orden(&os, sizeof os, &r, sizeof r, VG_OK_NODATA);
        vg_o_suelta(&ou, vg_id); (void)orden(&ou, sizeof ou, &r, sizeof r, VG_OK_NODATA);
        pmm_free_contig((uintptr_t)vg_mem, vg_pags); vg_mem = 0;
    }
    if (!vg_mem) {
        const uint32_t bytes = ancho * alto * 4u;
        vg_pags = (bytes + 4095u) / 4096u;
        vg_mem = (uint32_t *)pmm_alloc_contig(vg_pags);               /* memoria fisica seguida: el anfitrion la lee por su direccion */
        if (!vg_mem) { vg_mal = "sin memoria seguida para la pantalla"; return -2; }
        for (uint32_t i = 0; i < ancho * alto; i++) vg_mem[i] = 0;
        vg_id++; vg_w = ancho; vg_h = alto;
        vg_o_crea(&oc, vg_id, ancho, alto);
        vg_o_memoria(&om, vg_id, (uint64_t)(uintptr_t)vg_mem, bytes);
        if (orden(&oc, sizeof oc, &r, sizeof r, VG_OK_NODATA) != 0 || orden(&om, sizeof om, &r, sizeof r, VG_OK_NODATA) != 0) { pmm_free_contig((uintptr_t)vg_mem, vg_pags); vg_mem = 0; return -3; }
    }
    vg_o_salida(&os, vg_id, ancho, alto);
    if (orden(&os, sizeof os, &r, sizeof r, VG_OK_NODATA) != 0) return -4;
    *mem = (volatile uint32_t *)vg_mem; *paso = ancho * 4u;
    return 0;
}

static void ctl_envia(const struct pc_zona *z, int n)
{
    struct pc_zona r[VG_MAX_ZONAS];
    if (vg_vivo <= 0 || !vg_mem) return;
    const int k = vg_reduce(z, n, (int32_t)vg_w, (int32_t)vg_h, r, VG_MAX_ZONAS);
    if (!k) return;
    if (n <= 0) vg_n_enteras++;
    vp_lote(&vq);
    for (int i = 0; i < k; i++) {
        struct vp_trozo t[2];
        vg_o_pasa(&vg_op[i], vg_id, &r[i], vg_w); vg_o_vuelca(&vg_ov[i], vg_id, &r[i]);
        vg_resp[2 * i].tipo = vg_resp[2 * i + 1].tipo = 0;
        t[0].p = &vg_op[i]; t[0].n = sizeof vg_op[i]; t[1].p = &vg_resp[2 * i]; t[1].n = sizeof vg_resp[0];
        if (vp_pon(&vq, t, 1, 1) != 0) break;
        t[0].p = &vg_ov[i]; t[0].n = sizeof vg_ov[i]; t[1].p = &vg_resp[2 * i + 1]; t[1].n = sizeof vg_resp[0];
        if (vp_pon(&vq, t, 1, 1) != 0) break;
    }
    if (vp_envia(&vq, VG_ESPERA_MS) != 0) { vg_vivo = -1; vg_mal = "el dispositivo no contesta"; return; }
    vg_n_ord += 2u * (uint32_t)k; vg_n_zonas += (uint32_t)k;
    for (int i = 0; i < 2 * k; i++) if (vg_resp[i].tipo != VG_OK_NODATA) vg_n_fallos++;
}

static const struct pantalla_salida ctl = { "virtio-gpu 2D", ctl_modo, ctl_envia };

int virtio_gpu_activa(void)
{
    static struct vg_cab pide; static struct vg_pantallas hay;
    char fx[4];
    if (bootinfo_disabled("virtiogpu")) return 1;
    if (fwcfg_read_file("opt/soma/sin_virtiogpu", fx, sizeof fx)) return 1;   /* lo mismo que soma.virtiogpu=off, para las pruebas en QEMU */
    const int r = vp_busca(0x1050, &vd);
    if (r > 0) return 1;                                              /* no hay dispositivo: nada que decir */
    if (r < 0) { vg_mal = vd.por_que; return -1; }
    if (vp_arranca(&vd) != 0 || vp_cola_pon(&vd, 0, &vq) != 0) { vg_mal = vd.por_que; return -1; }
    vp_listo(&vd);
    vg_vivo = 1;
    vg_cero(&pide, sizeof pide); pide.tipo = VG_GET_DISPLAY_INFO;
    if (orden(&pide, sizeof pide, &hay, sizeof hay, VG_OK_DISPLAY_INFO) != 0) { vg_vivo = 0; return -1; }
    kprint("Pantalla: virtio-gpu, salida 0 de "); kprint_dec(hay.p[0].z.w); kprint("x"); kprint_dec(hay.p[0].z.h); kprint(hay.p[0].puesta ? "" : " (apagada)");
    kprint("; SOMA lleva la pantalla con su controlador (soma.virtiogpu=off lo quita)\n");
    fb_salida_pon(&ctl);
    return 0;
}
const char *virtio_gpu_por_que(void) { return vg_mal ? vg_mal : ""; }

static void tx(char *o, uint32_t cap, uint32_t *p, const char *t) { while (*t && *p + 1u < cap) o[(*p)++] = *t++; }
static void tn(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char b[12]; int n = 0; do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n && *p + 1u < cap) o[(*p)++] = b[--n]; }
uint32_t virtio_gpu_texto(char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap) return 0;
    if (!vg_vivo && !vg_mal) { o[0] = 0; return 0; }
    tx(o, cap, &p, "  virtio-gpu: "); tx(o, cap, &p, vg_vivo > 0 ? "en marcha" : vg_vivo < 0 ? "dejo de contestar" : "no arranco");
    if (vg_mal) { tx(o, cap, &p, " ("); tx(o, cap, &p, vg_mal); tx(o, cap, &p, ")"); }
    tx(o, cap, &p, "; imagen "); tn(o, cap, &p, vg_w); tx(o, cap, &p, "x"); tn(o, cap, &p, vg_h);
    tx(o, cap, &p, ", "); tn(o, cap, &p, vg_n_ord); tx(o, cap, &p, " ordenes, "); tn(o, cap, &p, vg_n_zonas); tx(o, cap, &p, " zonas enviadas, ");
    tn(o, cap, &p, vg_n_enteras); tx(o, cap, &p, " pantallas enteras, "); tn(o, cap, &p, vg_n_fallos); tx(o, cap, &p, " rechazadas\n");
    o[p < cap ? p : cap - 1u] = 0;
    return p;
}
