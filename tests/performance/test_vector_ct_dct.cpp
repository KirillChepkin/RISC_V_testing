#include <vector>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#include <riscv_vector.h>

#include "jpge.h"
#include "jpge_register_only_forward_dct.h"

namespace {
// constexpr std::size_t BLOCK_SIZE = 8;
// constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;
// constexpr std::size_t BLOCKS = 10000;
// constexpr std::size_t TOTAL_PIXELS = BLOCKS * PIXELS;
// using PixelBlock = std::array<std::uint8_t, TOTAL_PIXELS>;
// using CoefficientBlock = std::array<std::int32_t, PIXELS>;

using PixelBlock = std::vector<std::uint8_t>;
using CoefficientBlock = std::vector<std::int32_t>;
constexpr std::size_t BLOCK_SIZE = 8;
constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;

void print_block(const char* name, const CoefficientBlock& block)
{
    std::printf("%s:\n", name);
    for (std::size_t row = 0; row < BLOCK_SIZE; ++row) {
        for (std::size_t column = 0; column < BLOCK_SIZE; ++column) {
            std::printf("%8d", block[row * BLOCK_SIZE + column]);
        }
        std::putchar('\n');
    }
    std::putchar('\n');
}

vint32m1_t widen_component_row(vuint8m1_t component, std::size_t row_in_half)
{
    constexpr std::size_t vl = 8;
    vuint8m1_t indices = __riscv_vid_v_u8m1(vl);
    indices = __riscv_vadd_vx_u8m1(
        indices, static_cast<std::uint8_t>(row_in_half * BLOCK_SIZE), vl);

    const vuint8m1_t gathered = __riscv_vrgather_vv_u8m1(component, indices, vl);
    const vuint8mf4_t values8 = __riscv_vlmul_trunc_v_u8m1_u8mf4(gathered);

    volatile int zero = 0;
    const vuint16mf2_t values16 = __riscv_vwaddu_vx_u16mf2(values8, zero, vl);
    const vuint32m1_t values32 = __riscv_vwaddu_vx_u32m1(values16, zero, vl);
    const vint32m1_t values = __riscv_vreinterpret_i32m1(values32);
    return __riscv_vsub_vx_i32m1(values, 128, vl);
}




void DCT_one_component(vuint8m1_t top, vuint8m1_t bottom, CoefficientBlock& coefficients) {
    vint32m1_t row0 = widen_component_row(top, 0);
    vint32m1_t row1 = widen_component_row(top, 1);
    vint32m1_t row2 = widen_component_row(top, 2);
    vint32m1_t row3 = widen_component_row(top, 3);
    vint32m1_t row4 = widen_component_row(bottom, 0);
    vint32m1_t row5 = widen_component_row(bottom, 1);
    vint32m1_t row6 = widen_component_row(bottom, 2);
    vint32m1_t row7 = widen_component_row(bottom, 3);

    rvv_jpge::DCT2D(row0, row1, row2, row3, row4, row5, row6, row7);

    constexpr std::size_t vl = 8;
    __riscv_vse32_v_i32m1(coefficients.data() + 0, row0, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 8, row1, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 16, row2, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 24, row3, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 32, row4, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 40, row5, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 48, row6, vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 56, row7, vl);
}





void transform_component_vector(
    rvv_jpge::jpeg_encoder& encoder,
    const PixelBlock& red,
    const PixelBlock& green,
    const PixelBlock& blue,
    CoefficientBlock& coefficients_y,
    CoefficientBlock& coefficients_cb,
    CoefficientBlock& coefficients_cr,
    std::size_t input_vl, std::size_t offset)
{
    const vuint8m1_t r_top = __riscv_vle8_v_u8m1(red.data() + offset, input_vl);
    const vuint8m1_t g_top = __riscv_vle8_v_u8m1(green.data()  + offset, input_vl);
    const vuint8m1_t b_top = __riscv_vle8_v_u8m1(blue.data()  + offset, input_vl);
    const vuint8m1_t r_bottom = __riscv_vle8_v_u8m1(red.data()  + offset + 32, input_vl);
    const vuint8m1_t g_bottom = __riscv_vle8_v_u8m1(green.data()  + offset + 32, input_vl);
    const vuint8m1_t b_bottom = __riscv_vle8_v_u8m1(blue.data()  + offset + 32, input_vl);

    vuint8m1_t y_top, cb_top, cr_top;
    vuint8m1_t y_bottom, cb_bottom, cr_bottom;
    encoder.convert_RGB_block_to_YCC(r_top, g_top, b_top, &y_top, &cb_top, &cr_top);
    encoder.convert_RGB_block_to_YCC(r_bottom, g_bottom, b_bottom, &y_bottom, &cb_bottom, &cr_bottom);

    DCT_one_component(y_top, y_bottom, coefficients_y);
    DCT_one_component(cb_top, cb_bottom, coefficients_cb);
    DCT_one_component(cr_top, cr_bottom, coefficients_cr);
}
}



std::uint64_t accumulate_checksum(
    const CoefficientBlock& y,
    const CoefficientBlock& cb,
    const CoefficientBlock& cr,
    std::uint64_t checksum) {
    for (const auto value : y) {
        checksum += static_cast<std::uint32_t>(value);
    }

    for (const auto value : cb) {
        checksum += static_cast<std::uint32_t>(value);
    }

    for (const auto value : cr) {
        checksum += static_cast<std::uint32_t>(value);
    }
    return checksum;
}





int main(int argc, char* argv[])
{
    // std::size_t BLOCKS = 10000;

    // long long blocks = 0;
    // if (argc > 2) {
    //     blocks = strtol(argv[2], NULL, 10);
    //     if (blocks > 0 && blocks < (1LL << 32)) {
    //         BLOCKS = static_cast<size_t>(blocks);
    //     }
    //     else {
    //         std::printf("Wrong CLI argument\n");
    //         return 1;
    //     }
    // }



    std::size_t BLOCKS = 10000;
    bool input_only = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--input-only") == 0) {
            input_only = true;
        }
        else {
            char* end = nullptr;
            const long long blocks = std::strtoll(argv[i], &end, 10);

            if (end == argv[i] || *end != '\0' ||
                blocks <= 0 || blocks >= (1LL << 32)) {
                std::fprintf(stderr, "Invalid block count: %s\n", argv[i]);
                return 1;
            }

            BLOCKS = static_cast<std::size_t>(blocks);
        }
    }



    // std::size_t BLOCKS = 10000;
    std::size_t TOTAL_PIXELS = BLOCKS * PIXELS;


    CoefficientBlock y_coefficients(PIXELS), cb_coefficients(PIXELS), cr_coefficients(PIXELS);
    PixelBlock red(TOTAL_PIXELS), green(TOTAL_PIXELS), blue(TOTAL_PIXELS);


    for (std::size_t i = 0; i < TOTAL_PIXELS; ++i) {
        red[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        green[i] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        blue[i] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

    const std::size_t input_vl = __riscv_vsetvl_e8m1(32);
    if (input_vl != 32) {
        std::fprintf(stderr, "RVV vector length is insufficient\n");
        return 1;
    }
    rvv_jpge::jpeg_encoder encoder;
    std::uint64_t checksum = 0;

    // int overhead_only = 0;
    // if (argc > 1 && std::strcmp(argv[1], "--input-only") == 0) {
    //     overhead_only = 1;
    // }

    for (std::size_t i = 0; i < BLOCKS; i++) {
        if (input_only) {
            transform_component_vector(
                encoder, red, green, blue, y_coefficients, cb_coefficients, cr_coefficients, input_vl, i * PIXELS);
        }

        checksum = accumulate_checksum(y_coefficients, cb_coefficients, cr_coefficients, checksum);
        // print_block("Y DCT coefficients", y_coefficients);
        // print_block("Cb DCT coefficients", cb_coefficients);
        // print_block("Cr DCT coefficients", cr_coefficients);
    }
    std::printf("checksum: %llu\n", static_cast<unsigned long long>(checksum));
    return 0;
}