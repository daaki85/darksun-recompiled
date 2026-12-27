/* SDL input through port 60h and the BIOS typeahead queue. */
#include <assert.h>
#include "../../runtime/host.c"

void irq_raise(int irq) { assert(irq == 1); }
void wide_centre_key(void) {}                    /* (H also brings the wide picture back) */

static void check(SDL_Scancode s, SDL_Keymod mods, unsigned scan, unsigned bios)
{
    uint16_t word;
    key(s, 1, mods);
    if (scan > 255) {
        assert(host_scancode() == 0xe0);
        assert(!host_key_commit());
        assert(!host_key_pop(&word, 0));
    }
    assert(host_scancode() == (scan & 255));
    assert(host_key_commit() == bios);          /* (the word the BIOS puts in its own buffer too) */
    assert(host_key_pop(&word, 0) == !!bios);
    if (bios) assert(word == bios);
    key(s, 0, mods);
    if (scan > 255) assert(host_scancode() == 0xe0);
    assert(host_scancode() == ((scan & 255) | 0x80));
    assert(!host_key_commit());
    assert(!host_key_pop(&word, 0));
}

int main(void)
{
    g_lock = SDL_CreateMutex();
    assert(g_lock);
    check(SDL_SCANCODE_KP_ENTER, KMOD_NONE, 0xe01c, 0x1c0d);
    check(SDL_SCANCODE_RETURN, KMOD_NONE, 0x1c, 0x1c0d);
    check(SDL_SCANCODE_KP_DIVIDE, KMOD_NONE, 0xe035, 0x352f);
    check(SDL_SCANCODE_KP_MULTIPLY, KMOD_NONE, 0x37, 0x372a);
    check(SDL_SCANCODE_KP_MINUS, KMOD_NONE, 0x4a, 0x4a2d);
    check(SDL_SCANCODE_KP_PLUS, KMOD_NONE, 0x4e, 0x4e2b);
    static const unsigned digits[] = {0x52,0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49};
    for (int i = 0; i < 10; i++) {
        SDL_Scancode s = i ? SDL_SCANCODE_KP_1 + i - 1 : SDL_SCANCODE_KP_0;
        check(s, KMOD_NUM, digits[i], digits[i] << 8 | ('0' + i));
        check(s, KMOD_NONE, digits[i], digits[i] << 8);
    }
    check(SDL_SCANCODE_KP_PERIOD, KMOD_NUM, 0x53, 0x532e);
    check(SDL_SCANCODE_KP_PERIOD, KMOD_NONE, 0x53, 0x5300);
    check(SDL_SCANCODE_RCTRL, KMOD_RCTRL, 0xe01d, 0);
    check(SDL_SCANCODE_RALT, KMOD_RALT, 0xe038, 0);
    check(SDL_SCANCODE_F11, KMOD_NONE, 0x57, 0x5700);
    check(SDL_SCANCODE_F12, KMOD_NONE, 0x58, 0x5800);
    check(SDL_SCANCODE_CAPSLOCK, KMOD_CAPS, 0x3a, 0);
    check(SDL_SCANCODE_NUMLOCKCLEAR, KMOD_NUM, 0x45, 0);
    SDL_DestroyMutex(g_lock);
    return 0;
}
