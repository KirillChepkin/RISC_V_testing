#include <vector>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#include <riscv_vector.h>


static inline void accumulate_checksum_u32m4(vuint32m4_t vector, uint64_t& checksum, std::size_t vl) {
    vuint32m1_t vzero = __riscv_vmv_v_x_u32m1(0, vl);
    vuint32m1_t vsum = __riscv_vredsum_vs_u32m4_u32m1(vector, vzero, vl);
    checksum += (std::uint64_t)__riscv_vmv_x_s_u32m1_u32(vsum);
}

static inline void accumulate_checksum_u32m1(vuint32m1_t vector, uint64_t& checksum) {
    checksum += (std::uint64_t)__riscv_vmv_x_s_u32m1_u32(vector);
}

using PixelArray = std::vector<std::uint8_t>;

static inline void populate_array(PixelArray& array) {
    std::size_t size = array.size();
    for (std::size_t i = 0; i < size; ++i) {
        array[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
    }
}

int main(int argc, char* argv[]) {
    std::size_t BLOCKS = 10000;

    long long blocks = 0;
    if (argc > 2) {
        blocks = strtol(argv[2], NULL, 10);
        if (blocks > 0 || blocks > (1LL << 32)) {
            BLOCKS = static_cast<size_t>(blocks);
        }
        else {
            std::printf("Wrong CLI argument\n");
            return 1;
        }
    }

    // std:printf("Performing vwaddu %zu times\n", BLOCKS);
    std::printf("Performing vwaddu %zu times\n", BLOCKS);

    std::size_t BLOCK_SIZE = 64;
    std::size_t PIXELS = BLOCK_SIZE * BLOCKS;

    PixelArray red(PIXELS);
    PixelArray green(PIXELS);
    PixelArray blue(PIXELS);


    volatile std::uint32_t zero = 0;

    populate_array(red);
    populate_array(green);
    populate_array(blue);
    
    std::size_t size = PIXELS;
    std::size_t vl = __riscv_vsetvl_e8m1(32);
    std::uint64_t checksum = 0;
    if (argc > 1 && (strcmp(argv[1], "--vwaddu-m1-total") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data() + i, vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data() + i, vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data() + i, vl);

            vuint16m2_t reg_red16 = __riscv_vwaddu_vx_u16m2(reg_red8, zero, vl);
            vuint16m2_t reg_green16 = __riscv_vwaddu_vx_u16m2(reg_green8, zero, vl);
            vuint16m2_t reg_blue16 = __riscv_vwaddu_vx_u16m2(reg_blue8, zero, vl);

            vuint32m4_t reg_red32 = __riscv_vwaddu_vx_u32m4(reg_red16, zero, vl);
            vuint32m4_t reg_green32 = __riscv_vwaddu_vx_u32m4(reg_green16, zero, vl);
            vuint32m4_t reg_blue32 = __riscv_vwaddu_vx_u32m4(reg_blue16, zero, vl);

            accumulate_checksum_u32m4(reg_red32, checksum, vl);
            accumulate_checksum_u32m4(reg_green32, checksum, vl);
            accumulate_checksum_u32m4(reg_blue32, checksum, vl);
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--vwaddu-m1-overhead") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data() + i, vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data() + i, vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data() + i, vl);

            asm volatile(
                ""
                :
                : "vr"(reg_red8), "vr"(reg_green8), "vr"(reg_blue8)
            );
            
            vuint32m4_t reg_red32 = __riscv_vmv_v_x_u32m4(0, vl);
            vuint32m4_t reg_green32 = __riscv_vmv_v_x_u32m4(0, vl);
            vuint32m4_t reg_blue32 = __riscv_vmv_v_x_u32m4(0, vl);

            accumulate_checksum_u32m4(reg_red32, checksum, vl);
            accumulate_checksum_u32m4(reg_green32, checksum, vl);
            accumulate_checksum_u32m4(reg_blue32, checksum, vl);
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--vwaddu-mf4-total") == 0)) {
        std::size_t quarter_vl = vl / 4;
        for (std::size_t i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data() + i, vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data() + i, vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data() + i, vl);

            vuint8mf4_t reg_red_mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(reg_red8);
            vuint8mf4_t reg_green_mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(reg_green8);
            vuint8mf4_t reg_blue_mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(reg_blue8);

            vuint16mf2_t reg_red_mf2 = __riscv_vwaddu_vx_u16mf2(reg_red_mf4, zero, quarter_vl);
            vuint16mf2_t reg_green_mf2 = __riscv_vwaddu_vx_u16mf2(reg_green_mf4, zero, quarter_vl);
            vuint16mf2_t reg_blue_mf2 = __riscv_vwaddu_vx_u16mf2(reg_blue_mf4, zero, quarter_vl);

            vuint32m1_t reg_red32 = __riscv_vwaddu_vx_u32m1(reg_red_mf2, zero, quarter_vl);
            vuint32m1_t reg_green32 = __riscv_vwaddu_vx_u32m1(reg_green_mf2, zero, quarter_vl);
            vuint32m1_t reg_blue32 = __riscv_vwaddu_vx_u32m1(reg_blue_mf2, zero, quarter_vl);

            accumulate_checksum_u32m1(reg_red32, checksum);
            accumulate_checksum_u32m1(reg_green32, checksum);
            accumulate_checksum_u32m1(reg_blue32, checksum);
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--vwaddu-mf4-overhead") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            vuint8m1_t reg_red8 = __riscv_vle8_v_u8m1(red.data() + i, vl);
            vuint8m1_t reg_green8 = __riscv_vle8_v_u8m1(green.data() + i, vl);
            vuint8m1_t reg_blue8 = __riscv_vle8_v_u8m1(blue.data() + i, vl);

            asm volatile(
                ""
                :
                : "vr"(reg_red8), "vr"(reg_green8), "vr"(reg_blue8)
            );

            vuint32m1_t reg_red32 = __riscv_vmv_v_x_u32m1(0, vl);
            vuint32m1_t reg_green32 = __riscv_vmv_v_x_u32m1(0, vl);
            vuint32m1_t reg_blue32 = __riscv_vmv_v_x_u32m1(0, vl);

            accumulate_checksum_u32m1(reg_red32, checksum);
            accumulate_checksum_u32m1(reg_green32, checksum);
            accumulate_checksum_u32m1(reg_blue32, checksum);
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--mf4-zero-filling-overhead") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            vuint32m1_t reg_red32 = __riscv_vmv_v_x_u32m1(0, vl);
            vuint32m1_t reg_green32 = __riscv_vmv_v_x_u32m1(0, vl);
            vuint32m1_t reg_blue32 = __riscv_vmv_v_x_u32m1(0, vl);

            asm volatile(
                ""
                :
                : "vr"(reg_red32), "vr"(reg_green32), "vr"(reg_blue32)
            );
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--m1-zero-filling-overhead") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            vuint32m4_t reg_red32 = __riscv_vmv_v_x_u32m4(0, vl);
            vuint32m4_t reg_green32 = __riscv_vmv_v_x_u32m4(0, vl);
            vuint32m4_t reg_blue32 = __riscv_vmv_v_x_u32m4(0, vl);

            asm volatile(
                ""
                :
                : "vr"(reg_red32), "vr"(reg_green32), "vr"(reg_blue32)
            );
        }
    }
    else if (argc > 1 && (strcmp(argv[1], "--only-loop") == 0)) {
        for (std::size_t i = 0; i < size; i += vl) {
            asm volatile("" ::: "memory");
        }
    }
    else {
        return 1;
    }
    std::printf("checksum: %llu", (unsigned long long)checksum);
    return 0;
}