#ifndef SOMA_CPUPOWER_H
#define SOMA_CPUPOWER_H
/* SOMA_166_T480S: energia y temperatura del procesador (ver cpupower.c) */
#include <stdint.h>
enum { CP_RENDIMIENTO = 0, CP_EQUILIBRADO = 1, CP_AHORRO = 2 };
#define CP_MAXCORE 16
struct cpupower_info {
    int ready, intel, dts, ptm, arat, aperf, hwp, epp_ok, hwp_on, mwait, rapl, rapl_pp0, rapl_pp1, pkg_cst_known;
    int tjmax, deep_c, profile, msr_fix_ok, msr_unknown_gp, hypervisor;
    uint32_t deep_hint, energy_shift, hwp_highest, hwp_guaranteed, hwp_efficient, hwp_lowest, pkg_cst_limit;
};
struct cpupower_sample {
    int ncores, temp[CP_MAXCORE], temp_max, pkg_temp;           /* grados; -1000 = no disponible */
    uint32_t mhz[CP_MAXCORE], busy_pm[CP_MAXCORE];             /* frecuencia real; tiempo despierto (por mil) */
    uint32_t pkg_mw, cores_mw, gfx_mw, ms;
};
void cpupower_init(void);                         /* tras smp_init y el sistema de archivos */
const struct cpupower_info *cpupower_info(void);
int  cpupower_set_profile(int p, int save);
void cpupower_empuja(int on);                       /* SOMA_1279_FRECUENCIA: 1, hace falta toda la frecuencia (un ordenador emulado en marcha); 0, ya no. Se cuentan. En ahorro no hace nada */
int  cpupower_empujando(void);
const char *cpupower_profile_name(int p);
int  cpupower_measure(struct cpupower_sample *o, uint32_t ms);     /* espera ms y mide (todos los nucleos) */
int  cpupower_live(int *temp_c, uint32_t *mhz, uint32_t *pkg_mw);  /* lectura rapida (Monitor) */
void cpupower_ap_al_dia(uint32_t *visto);           /* SOMA_862_NUCLEOS: desde el bucle de cada secundario */
int  cpupower_hondo(void);
uint64_t cpupower_contador(void);                  /* SOMA_1642: el contador de energia del paquete, en crudo (0 = no hay) */
uint64_t cpupower_microjulios(uint64_t c0, uint64_t c1);
int  cpupower_pon_hondo(int c);                     /* SOMA_1642_AHORRO_A_PRUEBA: 6, 8 o 10; -1 = no se puede */
extern volatile uint32_t cpu_idle_ms;              /* lo que va a dormir el nucleo 0, si se sabe (reloj sin tic) */
void cpu_idle(void);                               /* hilo inactivo del nucleo 0 */
void cpu_idle_ap(volatile uint32_t *seq, uint32_t last);
#endif
