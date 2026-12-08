/* rtc.c - the real-time clock (CMOS, ports 70h/71h), from the host's clock (rtc.h).
 *
 * The mod's helpers (SHARED_rtc_second) read register 0, the seconds, to bound their
 * waits for the Loader when the BIOS tick stands still: two changes of the second
 * end a wait. With no clock here every read gave FFh, the second never changed, and
 * such a wait ran on until its BIOS-tick limit. Registers 0/2/4/6-9 (seconds,
 * minutes, hours, weekday, day, month, year) come from the host's clock in BCD;
 * A: no update in progress, 32.768 kHz base, 1024 Hz rate; B: 24-hour, BCD, no
 * interrupts; C: no interrupt pending; D: battery good; 32h: the century. */
#include "rtc.h"
#include <time.h>

static uint8_t g_cmos_index;

static uint8_t bcd(int v) { return (uint8_t)(((v / 10) % 10) << 4 | (v % 10)); }

static uint8_t cmos_read(uint8_t reg)
{
    time_t now = time(NULL);
    struct tm t;
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    switch (reg) {
    case 0x00: return bcd(t.tm_sec > 59 ? 59 : t.tm_sec);
    case 0x02: return bcd(t.tm_min);
    case 0x04: return bcd(t.tm_hour);
    case 0x06: return bcd(t.tm_wday + 1);
    case 0x07: return bcd(t.tm_mday);
    case 0x08: return bcd(t.tm_mon + 1);
    case 0x09: return bcd(t.tm_year % 100);
    case 0x0A: return 0x26;
    case 0x0B: return 0x02;
    case 0x0C: return 0x00;
    case 0x0D: return 0x80;
    case 0x32: return bcd(1900 + t.tm_year >= 2000 ? 20 : 19);
    default:   return 0x00;   /* alarms and the configuration bytes: nothing set */
    }
}

void rtc_select(uint8_t index) { g_cmos_index = index & 0x7F; }   /* (bit 7: the NMI mask) */
uint8_t rtc_read(void) { return cmos_read(g_cmos_index); }
