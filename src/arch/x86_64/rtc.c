#include "rtc.h"
#include "io.h"
#include "arch.h"

static uint8_t cmos_read(uint8_t reg)
{
    outb(0x70, reg);
    return inb(0x71);
}

static int cmos_is_updating(void)
{
    outb(0x70, 0x0A);
    return (inb(0x71) & 0x80);
}

static uint8_t bcd2bin(uint8_t val)
{
    return ((val >> 4) * 10) + (val & 0x0F);
}

void rtc_leer_hw(struct rtc_time *t)          /* SOMA_332_HORA: antes rtc_get_datetime */
{
    while (cmos_is_updating()) cpu_pause();
    t->sec   = cmos_read(0x00);
    t->min   = cmos_read(0x02);
    t->hour  = cmos_read(0x04);
    t->day   = cmos_read(0x07);
    t->month = cmos_read(0x08);
    uint8_t yr = cmos_read(0x09);
    uint8_t reg_b = cmos_read(0x0B);

    if (!(reg_b & 0x04)) {
        t->sec   = bcd2bin(t->sec);
        t->min   = bcd2bin(t->min);
        t->hour  = bcd2bin(t->hour & 0x7F) | (t->hour & 0x80);
        t->day   = bcd2bin(t->day);
        t->month = bcd2bin(t->month);
        yr       = bcd2bin(yr);
    }
    if (!(reg_b & 0x02) && (t->hour & 0x80)) {
        t->hour = (uint8_t)(((t->hour & 0x7F) + 12) % 24);
    }
    t->year = 2000 + yr;
}

/* SOMA_587_HORA_RED: escribe la hora en el reloj del equipo, en el formato que ya use (BCD o binario, 12 o 24 horas). Se para
 * la actualizacion (bit SET del registro B) mientras se escribe, como hace Linux. Solo el ano de dos cifras: el siglo es 20xx. */
static void cmos_write(uint8_t reg, uint8_t v) { outb(0x70, reg); outb(0x71, v); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
void rtc_escribir_hw(const struct rtc_time *t)
{
    if (!t || t->year < 2000 || t->year > 2099) return;
    uint8_t b = cmos_read(0x0B), sec = t->sec, min = t->min, hour = t->hour, day = t->day, mon = t->month, yr = (uint8_t)(t->year - 2000), pm = 0;
    if (!(b & 0x02)) { pm = hour >= 12 ? 0x80 : 0; hour = (uint8_t)(hour % 12); if (!hour) hour = 12; }
    if (!(b & 0x04)) { sec = bin2bcd(sec); min = bin2bcd(min); hour = bin2bcd(hour); day = bin2bcd(day); mon = bin2bcd(mon); yr = bin2bcd(yr); }
    hour |= pm;
    unsigned long f; __asm__ volatile ("pushfq; cli; popq %0" : "=r"(f) :: "memory");   /* nadie toca el puerto 0x70 a medias */
    cmos_write(0x0B, (uint8_t)(b | 0x80));
    cmos_write(0x00, sec); cmos_write(0x02, min); cmos_write(0x04, hour);
    cmos_write(0x07, day); cmos_write(0x08, mon); cmos_write(0x09, yr);
    cmos_write(0x0B, b);
    __asm__ volatile ("pushq %0; popfq" :: "r"(f) : "memory", "cc");
}
