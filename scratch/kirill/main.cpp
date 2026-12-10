#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#ifdef VECTOR
#include <riscv_vector.h>
#else
// The scalar DCT implementation is included because the scalar build command
// compiles main.cpp without listing jpge_forward_dct.cpp separately.
#include "jpge_forward_dct.cpp"
#endif

#ifdef VECTOR
namespace rvv_jpge {
void DCT2D(
    vint32m1_t& s0, vint32m1_t& s1,
    vint32m1_t& s2, vint32m1_t& s3,
    vint32m1_t& s4, vint32m1_t& s5,
    vint32m1_t& s6, vint32m1_t& s7);
}
#endif

namespace {

constexpr std::size_t BLOCK_SIZE = 8;
constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;

constexpr std::int32_t HALF = 32768;

constexpr std::int32_t YR = 19595;
constexpr std::int32_t YG = 38470;
constexpr std::int32_t YB = 7471;

constexpr std::int32_t CB_R = -11059;
constexpr std::int32_t CB_G = -21709;
constexpr std::int32_t CB_B = 32768;

constexpr std::int32_t CR_R = 32768;
constexpr std::int32_t CR_G = -27439;
constexpr std::int32_t CR_B = -5329;

using PixelBlock = std::array<std::uint8_t, PIXELS>;
using RgbImage = std::array<std::uint8_t, PIXELS * 3>;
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

#ifndef VECTOR

std::uint8_t clamp_to_u8(std::int32_t value)
{
    if (value < 0) {
        value = 0;
    } else if (value > 255) {
        value = 255;
    }

    return static_cast<std::uint8_t>(value);
}

#endif

} // namespace

#ifndef VECTOR

// Scalar color transform from the original main.cpp.
void RGB_to_YCC(
    std::uint8_t* destination,
    const std::uint8_t* source,
    int num_pixels)
{
    for (int i = 0; i < num_pixels;
         ++i, destination += 3, source += 3) {
        const int r = source[0];
        const int g = source[1];
        const int b = source[2];

        destination[0] = static_cast<std::uint8_t>(
            (r * YR + g * YG + b * YB + HALF) >> 16);

        destination[1] = clamp_to_u8(
            128 + ((r * CB_R + g * CB_G + b * CB_B + HALF) >> 16));

        destination[2] = clamp_to_u8(
            128 + ((r * CR_R + g * CR_G + b * CR_B + HALF) >> 16));
    }
}

#else

namespace rvv_jpge {

// Keep volatile: it is intentionally used as the scalar operand of the
// widening-with-addition instructions from the original vector converter.
volatile int zero = 0;

// RVV counterpart of RGB_to_YCC from the original main.cpp.
// It converts 32 pixels per call, producing three 32-byte vectors.
void convert_RGB_block_to_YCC(
    vuint8m1_t r_group,
    vuint8m1_t g_group,
    vuint8m1_t b_group,
    vuint8m1_t* y_group,
    vuint8m1_t* cb_group,
    vuint8m1_t* cr_group)
{
    constexpr std::size_t pixels = 32;
    constexpr std::size_t vl = 8;

    vuint8m1_t y_result = __riscv_vundefined_u8m1();
    vuint8m1_t cb_result = __riscv_vundefined_u8m1();
    vuint8m1_t cr_result = __riscv_vundefined_u8m1();

    for (std::size_t part = 0; part < 4; ++part) {
        const std::size_t offset = part * vl;

        const vuint8mf4_t r8 = __riscv_vlmul_trunc_v_u8m1_u8mf4(r_group);
        const vuint8mf4_t g8 = __riscv_vlmul_trunc_v_u8m1_u8mf4(g_group);
        const vuint8mf4_t b8 = __riscv_vlmul_trunc_v_u8m1_u8mf4(b_group);

        const vuint16mf2_t r16 = __riscv_vwaddu_vx_u16mf2(r8, zero, vl);
        const vuint16mf2_t g16 = __riscv_vwaddu_vx_u16mf2(g8, zero, vl);
        const vuint16mf2_t b16 = __riscv_vwaddu_vx_u16mf2(b8, zero, vl);

        const vuint32m1_t ru = __riscv_vwaddu_vx_u32m1(r16, zero, vl);
        const vuint32m1_t gu = __riscv_vwaddu_vx_u32m1(g16, zero, vl);
        const vuint32m1_t bu = __riscv_vwaddu_vx_u32m1(b16, zero, vl);

        const vint32m1_t r = __riscv_vreinterpret_i32m1(ru);
        const vint32m1_t g = __riscv_vreinterpret_i32m1(gu);
        const vint32m1_t b = __riscv_vreinterpret_i32m1(bu);

        vint32m1_t y = __riscv_vmul_vx_i32m1(r, YR, vl);
        y = __riscv_vmacc_vx_i32m1(y, YG, g, vl);
        y = __riscv_vmacc_vx_i32m1(y, YB, b, vl);
        y = __riscv_vadd_vx_i32m1(y, HALF, vl);
        y = __riscv_vsra_vx_i32m1(y, 16, vl);

        vint32m1_t cb = __riscv_vmul_vx_i32m1(r, CB_R, vl);
        cb = __riscv_vmacc_vx_i32m1(cb, CB_G, g, vl);
        cb = __riscv_vmacc_vx_i32m1(cb, CB_B, b, vl);
        cb = __riscv_vadd_vx_i32m1(cb, HALF, vl);
        cb = __riscv_vsra_vx_i32m1(cb, 16, vl);
        cb = __riscv_vadd_vx_i32m1(cb, 128, vl);
        cb = __riscv_vmax_vx_i32m1(cb, 0, vl);
        cb = __riscv_vmin_vx_i32m1(cb, 255, vl);

        vint32m1_t cr = __riscv_vmul_vx_i32m1(r, CR_R, vl);
        cr = __riscv_vmacc_vx_i32m1(cr, CR_G, g, vl);
        cr = __riscv_vmacc_vx_i32m1(cr, CR_B, b, vl);
        cr = __riscv_vadd_vx_i32m1(cr, HALF, vl);
        cr = __riscv_vsra_vx_i32m1(cr, 16, vl);
        cr = __riscv_vadd_vx_i32m1(cr, 128, vl);
        cr = __riscv_vmax_vx_i32m1(cr, 0, vl);
        cr = __riscv_vmin_vx_i32m1(cr, 255, vl);

        const vuint32m1_t yu = __riscv_vreinterpret_u32m1(y);
        const vuint16mf2_t y16 = __riscv_vnclipu_wx_u16mf2(yu, 0, vl);
        const vuint8mf4_t y8 = __riscv_vnclipu_wx_u8mf4(y16, 0, vl);

        const vuint32m1_t cbu = __riscv_vreinterpret_u32m1(cb);
        const vuint16mf2_t cb16 = __riscv_vnclipu_wx_u16mf2(cbu, 0, vl);
        const vuint8mf4_t cb8 = __riscv_vnclipu_wx_u8mf4(cb16, 0, vl);

        const vuint32m1_t cru = __riscv_vreinterpret_u32m1(cr);
        const vuint16mf2_t cr16 = __riscv_vnclipu_wx_u16mf2(cru, 0, vl);
        const vuint8mf4_t cr8 = __riscv_vnclipu_wx_u8mf4(cr16, 0, vl);

        const vuint8m1_t y8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(y8);
        const vuint8m1_t cb8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(cb8);
        const vuint8m1_t cr8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(cr8);

        y_result = __riscv_vslideup_vx_u8m1(
            y_result, y8m1, offset, offset + vl);
        cb_result = __riscv_vslideup_vx_u8m1(
            cb_result, cb8m1, offset, offset + vl);
        cr_result = __riscv_vslideup_vx_u8m1(
            cr_result, cr8m1, offset, offset + vl);

        if (part < 3) {
            r_group = __riscv_vslidedown_vx_u8m1(r_group, vl, pixels);
            g_group = __riscv_vslidedown_vx_u8m1(g_group, vl, pixels);
            b_group = __riscv_vslidedown_vx_u8m1(b_group, vl, pixels);
        }
    }

    *y_group = y_result;
    *cb_group = cb_result;
    *cr_group = cr_result;
}

} // namespace rvv_jpge

// Extract one row (8 bytes) from a 32-pixel component vector and widen it
// directly into the signed 32-bit lanes consumed by the register-only DCT.
inline vint32m1_t widen_component_row(
    vuint8m1_t component,
    std::size_t row_in_half)
{
    constexpr std::size_t vl = 8;

    vuint8m1_t indices = __riscv_vid_v_u8m1(vl);
    indices = __riscv_vadd_vx_u8m1(
        indices, static_cast<std::uint8_t>(row_in_half * BLOCK_SIZE), vl);

    const vuint8m1_t gathered =
        __riscv_vrgather_vv_u8m1(component, indices, vl);
    const vuint8mf4_t values8 =
        __riscv_vlmul_trunc_v_u8m1_u8mf4(gathered);

    const vuint16mf2_t values16 =
        __riscv_vwaddu_vx_u16mf2(values8, rvv_jpge::zero, vl);
    const vuint32m1_t values32 =
        __riscv_vwaddu_vx_u32m1(values16, rvv_jpge::zero, vl);

    const vint32m1_t values = __riscv_vreinterpret_i32m1(values32);
    return __riscv_vsub_vx_i32m1(values, 128, vl);
}

template <int Component>
void transform_component_vector(
    const PixelBlock& red,
    const PixelBlock& green,
    const PixelBlock& blue,
    CoefficientBlock& coefficients,
    std::size_t input_vl)
{
    // The converter processes 32 pixels per call. Two calls cover the
    // top and bottom four rows of this 8x8 block.
    const vuint8m1_t r_top =
        __riscv_vle8_v_u8m1(red.data(), input_vl);
    const vuint8m1_t g_top =
        __riscv_vle8_v_u8m1(green.data(), input_vl);
    const vuint8m1_t b_top =
        __riscv_vle8_v_u8m1(blue.data(), input_vl);

    const vuint8m1_t r_bottom =
        __riscv_vle8_v_u8m1(red.data() + 32, input_vl);
    const vuint8m1_t g_bottom =
        __riscv_vle8_v_u8m1(green.data() + 32, input_vl);
    const vuint8m1_t b_bottom =
        __riscv_vle8_v_u8m1(blue.data() + 32, input_vl);

    vuint8m1_t y_top, cb_top, cr_top;
    vuint8m1_t y_bottom, cb_bottom, cr_bottom;

    rvv_jpge::convert_RGB_block_to_YCC(
        r_top, g_top, b_top, &y_top, &cb_top, &cr_top);
    rvv_jpge::convert_RGB_block_to_YCC(
        r_bottom, g_bottom, b_bottom,
        &y_bottom, &cb_bottom, &cr_bottom);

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

#endif

#ifndef VECTOR

void transform_scalar(
    const PixelBlock& source,
    CoefficientBlock& coefficients)
{
    // JPEG's forward DCT operates on samples level-shifted by 128.
    for (std::size_t i = 0; i < PIXELS; ++i) {
        coefficients[i] = static_cast<std::int32_t>(source[i]) - 128;
    }

    jpge::DCT2D(coefficients.data());
}

#endif

int main()
{
    PixelBlock red{};
    PixelBlock green{};
    PixelBlock blue{};

    // Generate one deterministic 8x8 RGB block.
    for (std::size_t i = 0; i < PIXELS; ++i) {
        red[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        green[i] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        blue[i] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

    CoefficientBlock y_coefficients{};
    CoefficientBlock cb_coefficients{};
    CoefficientBlock cr_coefficients{};

#ifdef VECTOR

    // The vector color-transform routine handles 32 pixels per invocation.
    // VLEN >= 256 is required: e8m1 must hold 32 pixels and e32m1 8 lanes.
    const std::size_t input_vl = __riscv_vsetvl_e8m1(32);
    if (input_vl != 32) {
        std::fprintf(stderr, "RVV vector length is insufficient\n");
        return 1;
    }

    transform_component_vector<0>(
        red, green, blue, y_coefficients, input_vl);
    transform_component_vector<1>(
        red, green, blue, cb_coefficients, input_vl);
    transform_component_vector<2>(
        red, green, blue, cr_coefficients, input_vl);

#else

    RgbImage rgb{};
    RgbImage ycbcr{};

    for (std::size_t i = 0; i < PIXELS; ++i) {
        rgb[i * 3 + 0] = red[i];
        rgb[i * 3 + 1] = green[i];
        rgb[i * 3 + 2] = blue[i];
    }

    // Use the original scalar RGB_to_YCC function.
    RGB_to_YCC(
        ycbcr.data(), rgb.data(), static_cast<int>(PIXELS));

    PixelBlock y{};
    PixelBlock cb{};
    PixelBlock cr{};

    for (std::size_t i = 0; i < PIXELS; ++i) {
        y[i] = ycbcr[i * 3 + 0];
        cb[i] = ycbcr[i * 3 + 1];
        cr[i] = ycbcr[i * 3 + 2];
    }

    transform_scalar(y, y_coefficients);
    transform_scalar(cb, cb_coefficients);
    transform_scalar(cr, cr_coefficients);

#endif

    print_block("Y DCT coefficients", y_coefficients);
    print_block("Cb DCT coefficients", cb_coefficients);
    print_block("Cr DCT coefficients", cr_coefficients);

    return 0;
}
