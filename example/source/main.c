#include "board_init.h"
#include "app.h"

/* ICG sector — keep all fields at default (0xFF = unprogrammed Flash) */
#if defined(__ARMCC_VERSION) && (__ARMCC_VERSION >= 6010050)
const uint32_t u32ICG[] __attribute__((section(".ARM.__at_0x400"))) =
#elif defined(__GNUC__) && !defined(__CC_ARM)
const uint32_t u32ICG[] __attribute__((section(".icg_sec"))) =
#elif defined(__CC_ARM)
const uint32_t u32ICG[] __attribute__((at(0x400))) =
#elif defined(__ICCARM__)
#pragma location = 0x400
__root static const uint32_t u32ICG[] =
#else
#error "Unsupported compiler"
#endif
{
    0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL,
    0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL,
};

int main(void)
{
    board_init();
    app_init();

    while (1) {
        app_run();
    }
}
