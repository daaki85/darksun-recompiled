/* host_thread.c: the processor time a thread has had, for a limit that a busy computer must not reach (wide.c). */
#include <stdint.h>
#include "runtime.h"
#ifdef _WIN32
#include <windows.h>

uint64_t host_thread_us(void)
{
    FILETIME made, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &made, &ended, &kernel, &user)) return host_us();
    uint64_t ticks = ((uint64_t)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime)
                   + ((uint64_t)user.dwHighDateTime << 32 | user.dwLowDateTime);   /* (of 100 ns) */
    return ticks / 10;
}
#else
#include <time.h>

uint64_t host_thread_us(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) return host_us();
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
#endif
