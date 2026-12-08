#include "rtc.h"

void rtc_leer_hw(struct rtc_time *t)          /* SOMA_332_HORA: antes rtc_get_datetime */
{
    if (!t) return;
    volatile uint32_t *pl031_dr = (volatile uint32_t *)0x09010000;
    uint32_t epoch = *pl031_dr;

    if (epoch == 0) {
        t->year = 2026; t->month = 10; t->day = 6;
        t->hour = 20; t->min = 0; t->sec = 0;
        return;
    }

    t->sec = (uint8_t)(epoch % 60);
    epoch /= 60;
    t->min = (uint8_t)(epoch % 60);
    epoch /= 60;
    t->hour = (uint8_t)(epoch % 24);
    epoch /= 24;

    uint32_t days = epoch;
    uint32_t year = 1970;
    while (1) {
        uint32_t leap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
        uint32_t dim = leap ? 366 : 365;
        if (days < dim) break;
        days -= dim;
        year++;
    }
    t->year = (uint16_t)year;

    uint32_t leap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
    static const uint8_t days_in_month[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint8_t month = 1;
    for (int m = 0; m < 12; ++m) {
        uint8_t dim = days_in_month[m];
        if (m == 1 && leap) dim = 29;
        if (days < dim) break;
        days -= dim;
        month++;
    }
    t->month = month;
    t->day = (uint8_t)(days + 1);
}

/* SOMA_587_HORA_RED: PL031: el registro LR (0x08) carga los segundos desde 1970 */
void rtc_escribir_hw(const struct rtc_time *t)
{
    if (!t || t->year < 1970 || t->month < 1 || t->month > 12) return;
    static const uint16_t acum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    uint32_t y = t->year, d = (y - 1970) * 365 + (y - 1969) / 4 - (y - 1901) / 100 + (y - 1601) / 400 + acum[t->month - 1] + t->day - 1;
    if (t->month > 2 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0))) d++;
    *(volatile uint32_t *)0x09010008 = ((d * 24 + t->hour) * 60 + t->min) * 60 + t->sec;
}
