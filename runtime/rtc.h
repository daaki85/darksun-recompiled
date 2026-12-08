/* The real-time clock on ports 70h/71h (rtc.c): the host's date and time, as a PC's CMOS gives them. */
#ifndef RTC_H
#define RTC_H
#include <stdint.h>

void rtc_select(uint8_t index);   /* port 70h: the register the next read of 71h gives */
uint8_t rtc_read(void);           /* port 71h */

#endif
