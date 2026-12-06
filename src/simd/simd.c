#include "simd/simd.h"

_Static_assert(sizeof(Vec8x3) == 96, "Vec8x3: три массива по 8 float подряд");

bool simd_available(void)
{
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
}
