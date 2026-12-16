#include <array>
#include <riscv_vector.h>

#include "jpge_forward_dct.h"

constexpr std::size_t BLOCKS = 10000;
constexpr std::size_t BLOCK_SIZE = 64;
constexpr std::size_t TOTAL_PIXELS = BLOCK_SIZE * BLOCKS;

using PixelArray = std::array<std::uint8_t, PIXELS>;

PixelArray red;
PixelArray green;
PixelArray blue;

void populate_array(PixelArray& array) {
    std::size_t size = array.size();
    for (std::size_t i = 0; i < size; ++i) {
        array[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
    }
}

int main(int argc, char* argv[]) {
    only_overhead = argc == 2 && strcmp(argv[1], "--only-overhead");
    volatile int zero = 0;

    populate_array(red);
    populate_array(green);
    populate_array(blue);
    
    std::size_t size = array.size();
    std::size_t vl = __riscv_vsetvl_e8m1(32);
    if (!only_overhead) {
        for (int i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data(), vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data(), vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data(), vl);

            vuint8m1_t reg_red16 = __riscv_vwadd_vx_u16m2(reg_red8, zero, vl);
            vuint8m1_t reg_green16 = __riscv_vwadd_vx_u16m2(reg_green8, zero, vl);
            vuint8m1_t reg_blue16 = __riscv_vwadd_vx_u16m2(reg_blue8, zero, vl);

            vuint8m1_t reg_red32 = __riscv_vwadd_vx_u32m1(reg_red16, zero, vl);
            vuint8m1_t reg_green32 = __riscv_vwadd_vx_u32m1(reg_green16, zero, vl);
            vuint8m1_t reg_blue32 = __riscv_vwadd_vx_u32m1(reg_blue16, zero, vl);
        }
    }
    else {
        for (int i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data(), vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data(), vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data(), vl);

            vuint8m1_t reg_red32 = __riscv_vwadd_vx_u32m1(reg_red16, zero, vl);
            vuint8m1_t reg_green32 = __riscv_vwadd_vx_u32m1(reg_green16, zero, vl);
            vuint8m1_t reg_blue32 = __riscv_vwadd_vx_u32m1(reg_blue16, zero, vl);

            
        }
    }
}