#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef VECTOR
#include <riscv_vector.h>
#endif

namespace {

constexpr int PIXELS = 32;

constexpr int HALF = 32768;

constexpr int YR = 19595;
constexpr int YG = 38470;
constexpr int YB = 7471;

constexpr int CB_R = -11059;
constexpr int CB_G = -21709;
constexpr int CB_B = 32768;

constexpr int CR_R = 32768;
constexpr int CR_G = -27439;
constexpr int CR_B = -5329;

std::uint8_t clamp_to_u8(int value)
{
    if (value < 0) {
        value = 0;
    } else if (value > 255) {
        value = 255;
    }

    return static_cast<std::uint8_t>(value);
}

} // namespace

#ifdef VECTOR

namespace rvv_jpge {

// Keep volatile: it is intentionally used as the scalar operand of the
// widening-with-addition instructions on the target platform.
volatile int zero = 0;

void convert_RGB_block_to_YCC(
    vuint8m1_t r_group,
    vuint8m1_t g_group,
    vuint8m1_t b_group,
    vuint8m1_t* y_group,
    vuint8m1_t* cb_group,
    vuint8m1_t* cr_group)
{
    constexpr std::size_t pixels = PIXELS;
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

        // Y = (YR*R + YG*G + YB*B + HALF) >> 16.
        vint32m1_t y = __riscv_vmul_vx_i32m1(r, YR, vl);
        y = __riscv_vmacc_vx_i32m1(y, YG, g, vl);
        y = __riscv_vmacc_vx_i32m1(y, YB, b, vl);
        y = __riscv_vadd_vx_i32m1(y, HALF, vl);
        y = __riscv_vsra_vx_i32m1(y, 16, vl);

        // Cb = 128 + (CB_R*R + CB_G*G + CB_B*B + HALF) >> 16.
        vint32m1_t cb = __riscv_vmul_vx_i32m1(r, CB_R, vl);
        cb = __riscv_vmacc_vx_i32m1(cb, CB_G, g, vl);
        cb = __riscv_vmacc_vx_i32m1(cb, CB_B, b, vl);
        cb = __riscv_vadd_vx_i32m1(cb, HALF, vl);
        cb = __riscv_vsra_vx_i32m1(cb, 16, vl);
        cb = __riscv_vadd_vx_i32m1(cb, 128, vl);
        cb = __riscv_vmax_vx_i32m1(cb, 0, vl);
        cb = __riscv_vmin_vx_i32m1(cb, 255, vl);

        // Cr = 128 + (CR_R*R + CR_G*G + CR_B*B + HALF) >> 16.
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

#else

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

#endif

int main()
{
    // One half of an 8x8 RGB block: 32 pixels.
    std::array<std::uint8_t, PIXELS * 3> rgb{};
    std::array<std::uint8_t, PIXELS * 3> ycbcr{};

    // Generate deterministic RGB input pixels.
    for (int i = 0; i < PIXELS; ++i) {
        rgb[i * 3 + 0] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        rgb[i * 3 + 1] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        rgb[i * 3 + 2] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

#ifdef VECTOR

    // The RVV implementation accepts separate R, G and B vectors.
    std::array<std::uint8_t, PIXELS> r{};
    std::array<std::uint8_t, PIXELS> g{};
    std::array<std::uint8_t, PIXELS> b{};

    for (int i = 0; i < PIXELS; ++i) {
        r[i] = rgb[i * 3 + 0];
        g[i] = rgb[i * 3 + 1];
        b[i] = rgb[i * 3 + 2];
    }

    const std::size_t vl = __riscv_vsetvl_e8m1(PIXELS);
    if (vl != PIXELS) {
        std::fprintf(stderr, "RVV vector length is insufficient\n");
        return EXIT_FAILURE;
    }

    const vuint8m1_t r_group = __riscv_vle8_v_u8m1(r.data(), vl);
    const vuint8m1_t g_group = __riscv_vle8_v_u8m1(g.data(), vl);
    const vuint8m1_t b_group = __riscv_vle8_v_u8m1(b.data(), vl);

    vuint8m1_t y_group;
    vuint8m1_t cb_group;
    vuint8m1_t cr_group;

    rvv_jpge::convert_RGB_block_to_YCC(
        r_group, g_group, b_group,
        &y_group, &cb_group, &cr_group);

    std::array<std::uint8_t, PIXELS> y{};
    std::array<std::uint8_t, PIXELS> cb{};
    std::array<std::uint8_t, PIXELS> cr{};

    __riscv_vse8_v_u8m1(y.data(), y_group, vl);
    __riscv_vse8_v_u8m1(cb.data(), cb_group, vl);
    __riscv_vse8_v_u8m1(cr.data(), cr_group, vl);

    // Reconstruct interleaved YCbCr output for printing.
    for (int i = 0; i < PIXELS; ++i) {
        ycbcr[i * 3 + 0] = y[i];
        ycbcr[i * 3 + 1] = cb[i];
        ycbcr[i * 3 + 2] = cr[i];
    }

#else

    RGB_to_YCC(ycbcr.data(), rgb.data(), PIXELS);

#endif

    // Print each input pixel and its converted YCbCr values.
    std::printf("Pixel       RGB             YCbCr\n");
    for (int i = 0; i < PIXELS; ++i) {
        std::printf(
            "%5d    (%3u, %3u, %3u)    (%3u, %3u, %3u)\n",
            i,
            static_cast<unsigned int>(rgb[i * 3 + 0]),
            static_cast<unsigned int>(rgb[i * 3 + 1]),
            static_cast<unsigned int>(rgb[i * 3 + 2]),
            static_cast<unsigned int>(ycbcr[i * 3 + 0]),
            static_cast<unsigned int>(ycbcr[i * 3 + 1]),
            static_cast<unsigned int>(ycbcr[i * 3 + 2]));
    }

    return EXIT_SUCCESS;
}
