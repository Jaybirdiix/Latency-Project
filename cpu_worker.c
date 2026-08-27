#include <stdint.h>

int main(void)
{
    volatile uint64_t x = 1;

    while (1) {
        x = x * 1664525 + 1013904223;
    }

    return 0;
}