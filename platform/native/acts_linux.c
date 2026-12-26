// On Linux programs do all of it.
#include <stdint.h>

uint32_t orlok_act(uint32_t number, uint32_t value) {
    (void)number;
    (void)value;
    return 0;
}

// Core Audio's questions are a Mac's alone. A status of 1 says so.
uint64_t orlok_mic(uint32_t op, uint32_t device, uint32_t value) {
    (void)op;
    (void)device;
    (void)value;
    return (uint64_t)1 << 32;
}
