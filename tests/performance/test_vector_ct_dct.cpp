#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <riscv_vector.h>

#include "jpge.h"
#include "jpge_register_only_forward_dct.h"

namespace {
constexpr std::size_t BLOCK_SIZE = 8;
constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;
using PixelBlock = std::array<std::uint8_t, PIXELS>;
using CoefficientBlock = std::array<std::int32_t, PIXELS>;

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

    // Keep the widening-with-addition sequence used by the library code.
    volatile int zero = 0;
    const vuint16mf2_t values16 = __riscv_vwaddu_vx_u16mf2(values8, zero, vl);
    const vuint32m1_t values32 = __riscv_vwaddu_vx_u32m1(values16, zero, vl);
    const vint32m1_t values = __riscv_vreinterpret_i32m1(values32);
    return __riscv_vsub_vx_i32m1(values, 128, vl);
}

template <int Component>
void transform_component_vector(
    rvv_jpge::jpeg_encoder& encoder,
    const PixelBlock& red,
    const PixelBlock& green,
    const PixelBlock& blue,
    CoefficientBlock& coefficients,
    std::size_t input_vl)
{
    // The library converter handles 32 pixels per call: two calls cover 8x8.
    const vuint8m1_t r_top = __riscv_vle8_v_u8m1(red.data(), input_vl);
    const vuint8m1_t g_top = __riscv_vle8_v_u8m1(green.data(), input_vl);
    const vuint8m1_t b_top = __riscv_vle8_v_u8m1(blue.data(), input_vl);
    const vuint8m1_t r_bottom = __riscv_vle8_v_u8m1(red.data() + 32, input_vl);
    const vuint8m1_t g_bottom = __riscv_vle8_v_u8m1(green.data() + 32, input_vl);
    const vuint8m1_t b_bottom = __riscv_vle8_v_u8m1(blue.data() + 32, input_vl);

    vuint8m1_t y_top, cb_top, cr_top;
    vuint8m1_t y_bottom, cb_bottom, cr_bottom;
    encoder.convert_RGB_block_to_YCC(r_top, g_top, b_top, &y_top, &cb_top, &cr_top);
    encoder.convert_RGB_block_to_YCC(
        r_bottom, g_bottom, b_bottom, &y_bottom, &cb_bottom, &cr_bottom);

    vuint8m1_t first_component;
    vuint8m1_t second_component;
    if constexpr (Component == 0) {
        first_component = y_top;
        second_component = y_bottom;
    } else if constexpr (Component == 1) {
        first_component = cb_top;
        second_component = cb_bottom;
    } else {
        static_assert(Component == 2);
        first_component = cr_top;
        second_component = cr_bottom;
    }

    vint32m1_t row0 = widen_component_row(first_component, 0);
    vint32m1_t row1 = widen_component_row(first_component, 1);
    vint32m1_t row2 = widen_component_row(first_component, 2);
    vint32m1_t row3 = widen_component_row(first_component, 3);
    vint32m1_t row4 = widen_component_row(second_component, 0);
    vint32m1_t row5 = widen_component_row(second_component, 1);
    vint32m1_t row6 = widen_component_row(second_component, 2);
    vint32m1_t row7 = widen_component_row(second_component, 3);

    rvv_jpge::DCT2D(row0, row1, row2, row3, row4, row5, row6, row7);

    constexpr std::size_t dct_vl = 8;
    __riscv_vse32_v_i32m1(coefficients.data() + 0, row0, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 8, row1, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 16, row2, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 24, row3, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 32, row4, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 40, row5, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 48, row6, dct_vl);
    __riscv_vse32_v_i32m1(coefficients.data() + 56, row7, dct_vl);
}
} // namespace

int main()
{
    PixelBlock red{}, green{}, blue{};
    // Generate one deterministic 8x8 RGB block.
    for (std::size_t i = 0; i < PIXELS; ++i) {
        red[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        green[i] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        blue[i] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

    CoefficientBlock y_coefficients{}, cb_coefficients{}, cr_coefficients{};

    // e8m1 must hold 32 pixels; e32m1 must hold 8 DCT lanes.
    const std::size_t input_vl = __riscv_vsetvl_e8m1(32);
    if (input_vl != 32) {
        std::fprintf(stderr, "RVV vector length is insufficient\n");
        return 1;
    }

    rvv_jpge::jpeg_encoder encoder;
    transform_component_vector<0>(
        encoder, red, green, blue, y_coefficients, input_vl);
    transform_component_vector<1>(
        encoder, red, green, blue, cb_coefficients, input_vl);
    transform_component_vector<2>(
        encoder, red, green, blue, cr_coefficients, input_vl);

    print_block("Y DCT coefficients", y_coefficients);
    print_block("Cb DCT coefficients", cb_coefficients);
    print_block("Cr DCT coefficients", cr_coefficients);
    return 0;
}
