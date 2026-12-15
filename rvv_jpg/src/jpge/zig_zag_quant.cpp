#include <riscv_vector.h>
#include <cstdint>
#include <cstddef>
#include "jpge.h"

static const uint32_t zig_zag_indices[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

vint32m8_t zig_zag_mem(
    vint32m1_t row0,
    vint32m1_t row1,
    vint32m1_t row2,
    vint32m1_t row3,
    vint32m1_t row4,
    vint32m1_t row5,
    vint32m1_t row6,
    vint32m1_t row7
) {
    size_t vl = 64;
    vint32m8_t result = __riscv_vundefined_i32m8();
    result = __riscv_vset_v_i32m1_i32m8(result, 0, row0);
    result = __riscv_vset_v_i32m1_i32m8(result, 1, row1);
    result = __riscv_vset_v_i32m1_i32m8(result, 2, row2);
    result = __riscv_vset_v_i32m1_i32m8(result, 3, row3);
    result = __riscv_vset_v_i32m1_i32m8(result, 4, row4);
    result = __riscv_vset_v_i32m1_i32m8(result, 5, row5);
    result = __riscv_vset_v_i32m1_i32m8(result, 6, row6);
    result = __riscv_vset_v_i32m1_i32m8(result, 7, row7);
    vuint32m8_t indices = __riscv_vle32_v_u32m8(zig_zag_indices, vl);
    result = __riscv_vrgather_vv_i32m8(result, indices, vl);
    return result;
}

vint32m8_t quantize_block(
    vint32m8_t block,
    vint32m8_t constants
) {
    size_t vl = 64;
    return __riscv_vdiv_vv_i32m8(block, constants, vl);
}

// a function that receives a block of pixels (as a vint32m8_t group), a pointer to some memory, a 0 <= count < 8 of bits. 
void rvv_jpge::jpeg_encoder::write_block(
    vint32m8_t block,
    std::int32_t previous_amplitude)
{
    
}