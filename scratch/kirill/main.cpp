#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef VECTOR

#include <riscv_vector.h>

#define HALF 32768 // half of 65536 (2^16)
#define YR 19595 // 19595/65536 approximately equals 0.299
#define YG 38470 // 38470/65536 approximately equals 0.587
#define YB 7471 // 7471/65536 approximately equals 0.114

#define CB_R -11059 // 11059/65536 approximately equals 0.168736
#define CB_G -21709 // 21709/65536 approximately equals 0.331264
#define CB_B HALF // 32768/65536 equals 0.5

#define CR_R HALF // 32768/65536 equals 0.5
#define CR_G -27439 // 27439/65536 approximately equals 0.418688
#define CR_B -5329 // 5329/65536 approximately equals 0.081312

namespace rvv_jpge {
    volatile unsigned int zero = 0;

    void jpeg_encoder :: convert_RGB_block_to_YCC(
        vuint8m1_t r_group, vuint8m1_t g_group, vuint8m1_t b_group,
        vuint8m1_t *y_group, vuint8m1_t *cb_group, vuint8m1_t *cr_group) {
        
        const int pixels = 32;
        const size_t vl = 8;

        vuint8m1_t y_result = __riscv_vundefined_u8m1();
        vuint8m1_t cb_result = __riscv_vundefined_u8m1();
        vuint8m1_t cr_result = __riscv_vundefined_u8m1();
        
        for (size_t part = 0; part < 4; part++) {
            const size_t offset = part * vl;

            // Truncate lmul from 1 to 1/4
            // no problem
            vuint8mf4_t r8mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(r_group);
            vuint8mf4_t g8mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(g_group);
            vuint8mf4_t b8mf4 = __riscv_vlmul_trunc_v_u8m1_u8mf4(b_group);
            
            // Widen 8-bit values to 16-bit values.
            // problem - widening-with-addition operation forbids reusing the register
            // problem unreported because there is no obvious solution
            vuint16mf2_t r16 = __riscv_vwaddu_vx_u16mf2(r8mf4, zero, vl);
            vuint16mf2_t g16 = __riscv_vwaddu_vx_u16mf2(g8mf4, zero, vl);
            vuint16mf2_t b16 = __riscv_vwaddu_vx_u16mf2(b8mf4, zero, vl);

            // Widen 16-bit values to 32-bit values.
            vuint32m1_t ru = __riscv_vwaddu_vx_u32m1(r16, zero, vl);
            vuint32m1_t gu = __riscv_vwaddu_vx_u32m1(g16, zero, vl);
            vuint32m1_t bu = __riscv_vwaddu_vx_u32m1(b16, zero, vl);

            vint32m1_t r = __riscv_vreinterpret_i32m1(ru);
            vint32m1_t g = __riscv_vreinterpret_i32m1(gu);
            vint32m1_t b = __riscv_vreinterpret_i32m1(bu);

            // calculate Y Cb and Cr
            // Y = 0.299R + 0.587G + 0.114B
            vint32m1_t y = __riscv_vmul_vx_i32m1(r, YR, vl);
            y = __riscv_vmacc_vx_i32m1(y, YG, g, vl);
            y = __riscv_vmacc_vx_i32m1(y, YB, b, vl);

            y = __riscv_vadd_vx_i32m1(y, HALF, vl);
            y = __riscv_vsra_vx_i32m1(y, 16, vl);

            // Cb = 128 - 0.168736R - 0.331264G + 0.5B
            vint32m1_t cb = __riscv_vmul_vx_i32m1(r, CB_R, vl);
            cb = __riscv_vmacc_vx_i32m1(cb, CB_G, g, vl);
            cb = __riscv_vmacc_vx_i32m1(cb, CB_B, b, vl);

            cb = __riscv_vadd_vx_i32m1(cb, HALF, vl);
            cb = __riscv_vsra_vx_i32m1(cb, 16, vl);
            cb = __riscv_vadd_vx_i32m1(cb, 128, vl);

            cb = __riscv_vmax_vx_i32m1(cb, 0, vl);
            cb = __riscv_vmin_vx_i32m1(cb, 255, vl);

            // Cr = 128 + 0.5R - 0.418688G - 0.081312B
            vint32m1_t cr = __riscv_vmul_vx_i32m1(r, CR_R, vl);
            cr = __riscv_vmacc_vx_i32m1(cr, CR_G, g, vl);
            cr = __riscv_vmacc_vx_i32m1(cr, CR_B, b, vl);

            cr = __riscv_vadd_vx_i32m1(cr, HALF, vl);
            cr = __riscv_vsra_vx_i32m1(cr, 16, vl);
            cr = __riscv_vadd_vx_i32m1(cr, 128, vl);

            cr = __riscv_vmax_vx_i32m1(cr, 0, vl);
            cr = __riscv_vmin_vx_i32m1(cr, 255, vl);

            // convert to unsised 8bit int
            // problem - shortening operations take extra registers
            // problem unreported because this registers will likely be the reused registers from widening.
            // registers used for widening are also a problem but as long as it is impossible to solve, this
            // problem is not a problem.
            vuint32m1_t yu = __riscv_vreinterpret_u32m1(y);
            vuint16mf2_t y16 = __riscv_vnclipu_wx_u16mf2(yu, 0, vl);
            vuint8mf4_t y8 = __riscv_vnclipu_wx_u8mf4(y16, 0, vl);

            vuint32m1_t cbu = __riscv_vreinterpret_u32m1(cb);
            vuint16mf2_t cb16 = __riscv_vnclipu_wx_u16mf2(cbu, 0, vl);
            vuint8mf4_t cb8 = __riscv_vnclipu_wx_u8mf4(cb16, 0, vl);

            vuint32m1_t cru = __riscv_vreinterpret_u32m1(cr);
            vuint16mf2_t cr16 = __riscv_vnclipu_wx_u16mf2(cru, 0, vl);
            vuint8mf4_t cr8 = __riscv_vnclipu_wx_u8mf4(cr16, 0, vl);

            // Extend lmul
            vuint8m1_t y8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(y8);
            vuint8m1_t cb8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(cb8);
            vuint8m1_t cr8m1 = __riscv_vlmul_ext_v_u8mf4_u8m1(cr8);


            y_result = __riscv_vslideup_vx_u8m1(y_result, y8m1, offset, offset + 8);
            cb_result = __riscv_vslideup_vx_u8m1(cb_result, cb8m1, offset, offset + 8);
            cr_result = __riscv_vslideup_vx_u8m1(cr_result, cr8m1, offset, offset + 8);


            r_group = __riscv_vslidedown_vx_u8m1(r_group, vl, pixels);
            g_group = __riscv_vslidedown_vx_u8m1(g_group, vl, pixels);
            b_group = __riscv_vslidedown_vx_u8m1(b_group, vl, pixels);
        }

        *y_group = y_result;
        *cb_group = cb_result;
        *cr_group = cr_result;
    }
}





#else





namespace jpge {
static const int YR=19595, YG=38470, YB=7471, CB_R=-11059, CB_G=-21709, CB_B=32768, CR_R=32768, CR_G=-27439, CR_B=-5329;
static inline uint8_t clamp(int i) {
  if (static_cast<uint>(i) > 255U) {
    if (i < 0) {
      i = 0;
    }
    else if (i > 255) {
      i = 255;
    }
  }
  return static_cast<uint8_t>(i);
}

void RGB_to_YCC(uint8_t* pDst, const uint8_t *pSrc, int num_pixels) {
  for ( ; num_pixels; pDst += 3, pSrc += 3, num_pixels--)
  {
    const int r = pSrc[0], g = pSrc[1], b = pSrc[2];
    pDst[0] = static_cast<uint8_t>((r * YR + g * YG + b * YB + 32768) >> 16);
    pDst[1] = clamp(128 + ((r * CB_R + g * CB_G + b * CB_B + 32768) >> 16));
    pDst[2] = clamp(128 + ((r * CR_R + g * CR_G + b * CR_B + 32768) >> 16));
  }
}
}





#endif









constexpr int PIXELS = 32;
constexpr int ITERATIONS = 1000000;

volatile std::uint64_t checksum_sink = 0;

std::uint64_t calculate_checksum(
    const std::array<std::uint8_t, PIXELS * 3>& data)
{
    std::uint64_t result = 0;

    for (std::uint8_t value : data) {
        result = result * 31 + value;
    }

    return result;
}

int main()
{
    // One half of an 8x8 RGB block: 32 pixels.
    std::array<std::uint8_t, PIXELS * 3> rgb{};
    std::array<std::uint8_t, PIXELS * 3> selected_output{};

    // Generate deterministic input.
    for (int i = 0; i < PIXELS; ++i) {
        rgb[i * 3 + 0] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        rgb[i * 3 + 1] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        rgb[i * 3 + 2] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

#ifdef VECTOR

    // Prepare planar input for the RVV implementation.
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

    // Run the RVV conversion repeatedly.
    for (int i = 0; i < ITERATIONS; ++i) {
        rvv_jpge::jpeg_encoder::convert_RGB_block_to_YCC(
            r_group,
            g_group,
            b_group,
            &y_group,
            &cb_group,
            &cr_group);

        // Prevent the compiler from eliminating repeated output writes.
        asm volatile("" ::: "memory");
    }

    // Store the final vector results.
    std::array<std::uint8_t, PIXELS> y{};
    std::array<std::uint8_t, PIXELS> cb{};
    std::array<std::uint8_t, PIXELS> cr{};

    __riscv_vse8_v_u8m1(y.data(), y_group, vl);
    __riscv_vse8_v_u8m1(cb.data(), cb_group, vl);
    __riscv_vse8_v_u8m1(cr.data(), cr_group, vl);

    // Reconstruct interleaved YCbCr output.
    for (int i = 0; i < PIXELS; ++i) {
        selected_output[i * 3 + 0] = y[i];
        selected_output[i * 3 + 1] = cb[i];
        selected_output[i * 3 + 2] = cr[i];
    }

    // Calculate the scalar reference output for verification.
    std::array<std::uint8_t, PIXELS * 3> scalar_output{};

    jpge::RGB_to_YCC(
        scalar_output.data(),
        rgb.data(),
        PIXELS);

    // Compare the results.
    bool equal = true;

    for (int i = 0; i < PIXELS * 3; ++i) {
        if (selected_output[i] != scalar_output[i]) {
            std::printf(
                "Mismatch at byte %d: RVV=%u, scalar=%u\n",
                i,
                selected_output[i],
                scalar_output[i]);

            equal = false;
        }
    }

    if (!equal) {
        std::printf("Output verification FAILED\n");
        return EXIT_FAILURE;
    }

    std::printf("Output verification PASSED\n");

#else

    // Run the original scalar conversion repeatedly.
    for (int i = 0; i < ITERATIONS; ++i) {
        jpge::RGB_to_YCC(
            selected_output.data(),
            rgb.data(),
            PIXELS);

        // Prevent the compiler from eliminating repeated output writes.
        asm volatile("" ::: "memory");
    }

#endif

    // Keep the final result observable.
    checksum_sink = calculate_checksum(selected_output);

    std::printf("Checksum: %llu\n",
        static_cast<unsigned long long>(checksum_sink));

    // Print the converted pixels.
    for (int i = 0; i < PIXELS; ++i) {
        std::printf(
            "%3u %3u %3u\n",
            selected_output[i * 3 + 0],
            selected_output[i * 3 + 1],
            selected_output[i * 3 + 2]);
    }

    return EXIT_SUCCESS;
}
