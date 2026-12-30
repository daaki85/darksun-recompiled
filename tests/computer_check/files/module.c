/* A small piece of C that the test compiles on this computer and loads, as Recompiled does with the
 * code it makes from a player's game. It adds up the numbers 1 to n, and nothing else. */
#include <stdint.h>
#include <string.h>

__declspec(dllexport) int check_answer(int n)
{
    uint8_t part[64];
    int sum = 0;
    memset(part, 0, sizeof part);
    for (int i = 1; i <= n && i < 64; i++) part[i] = (uint8_t)i;
    for (int i = 0; i < 64; i++) sum += part[i];
    return sum;
}
