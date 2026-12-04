#include <assert.h>
#include "../../runtime/bios.c"

int main(void)
{
    static const uint8_t scans[] = {0x52,0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49};
    for (int i = 0; i < 10; i++) {
        uint16_t physical = (scans[i] << 8) | ('0' + i);
        uint16_t number_row = ((i ? i + 1 : 0x0b) << 8) | ('0' + i);
        g_keyboard_irq = 0;
        assert(ui_key_word(physical) == physical);
        g_keyboard_irq = 1;
        assert(ui_key_word(physical) == number_row);
        assert(ui_key_word(number_row) == number_row);
        assert(ui_key_word(scans[i] << 8) == scans[i] << 8);
    }
    assert(ui_key_word(0x1c0d) == 0x1c0d);
    return 0;
}
