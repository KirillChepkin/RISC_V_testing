#include <riscv_vector.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "jpge.h"

namespace {

using uint8 = std::uint8_t;

constexpr int MCU_WIDTH = 16;
constexpr int MCU_HEIGHT = 16;
constexpr int RGB_CHANNELS = 3;
constexpr int BLOCK_SIZE = 64;

constexpr int YR = 19595;
constexpr int YG = 38470;
constexpr int YB = 7471;

constexpr int CB_R = -11059;
constexpr int CB_G = -21709;
constexpr int CB_B = 32768;

constexpr int CR_R = 32768;
constexpr int CR_G = -27439;
constexpr int CR_B = -5329;

uint8 clamp_to_byte(int value)
{
    if (value < 0) {
        value = 0;
    } else if (value > 255) {
        value = 255;
    }

    return static_cast<uint8>(value);
}

// Scalar reference: fixed-point RGB -> YCbCr conversion.
void rgb_to_ycbcr(
    const uint8* rgb,
    uint8& y,
    uint8& cb,
    uint8& cr
)
{
    const int r = rgb[0];
    const int g = rgb[1];
    const int b = rgb[2];

    y = clamp_to_byte(
        (r * YR + g * YG + b * YB + 32768) >> 16
    );

    cb = clamp_to_byte(
        128 + ((r * CB_R + g * CB_G + b * CB_B + 32768) >> 16)
    );

    cr = clamp_to_byte(
        128 + ((r * CR_R + g * CR_G + b * CR_B + 32768) >> 16)
    );
}

void make_input(uint8* rgb)
{
    // Deterministic non-uniform pattern: neighboring pixels have
    // different colors, so conversion and subsampling are exercised.
    for (int y = 0; y < MCU_HEIGHT; ++y) {
        for (int x = 0; x < MCU_WIDTH; ++x) {
            uint8* pixel = rgb + (y * MCU_WIDTH + x) * RGB_CHANNELS;

            pixel[0] = static_cast<uint8>((17 * x + 11 * y + 23) & 255);
            pixel[1] = static_cast<uint8>((7 * x + 19 * y + 91) & 255);
            pixel[2] = static_cast<uint8>((13 * x + 5 * y + 157) & 255);
        }
    }
}

void make_scalar_reference(
    const uint8* rgb,
    uint8* expected_y1,
    uint8* expected_y2,
    uint8* expected_y3,
    uint8* expected_y4,
    uint8* expected_cb,
    uint8* expected_cr
)
{
    uint8 y_pixels[MCU_HEIGHT][MCU_WIDTH];
    uint8 cb_pixels[MCU_HEIGHT][MCU_WIDTH];
    uint8 cr_pixels[MCU_HEIGHT][MCU_WIDTH];

    // Convert all 256 source pixels independently.
    for (int y = 0; y < MCU_HEIGHT; ++y) {
        for (int x = 0; x < MCU_WIDTH; ++x) {
            const uint8* pixel =
                rgb + (y * MCU_WIDTH + x) * RGB_CHANNELS;

            rgb_to_ycbcr(
                pixel,
                y_pixels[y][x],
                cb_pixels[y][x],
                cr_pixels[y][x]
            );
        }
    }

    // Y is not subsampled. Split the 16x16 component plane into
    // four 8x8 blocks in MCU order: top-left, top-right,
    // bottom-left, bottom-right.
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int index = y * 8 + x;

            expected_y1[index] = y_pixels[y][x];
            expected_y2[index] = y_pixels[y][x + 8];
            expected_y3[index] = y_pixels[y + 8][x];
            expected_y4[index] = y_pixels[y + 8][x + 8];
        }
    }

    // Scalar H2V2 reference: average each 2x2 group.
    // The rounding bias alternates 0, 2 horizontally and changes
    // phase on every output row, matching the scalar implementation.
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int bias = ((x + y) % 2 == 0) ? 0 : 2;

            const int cb_sum =
                cb_pixels[2 * y][2 * x] +
                cb_pixels[2 * y][2 * x + 1] +
                cb_pixels[2 * y + 1][2 * x] +
                cb_pixels[2 * y + 1][2 * x + 1];

            const int cr_sum =
                cr_pixels[2 * y][2 * x] +
                cr_pixels[2 * y][2 * x + 1] +
                cr_pixels[2 * y + 1][2 * x] +
                cr_pixels[2 * y + 1][2 * x + 1];

            expected_cb[y * 8 + x] =
                static_cast<uint8>((cb_sum + bias) >> 2);

            expected_cr[y * 8 + x] =
                static_cast<uint8>((cr_sum + bias) >> 2);
        }
    }
}

int compare_blocks(
    const char* name,
    const uint8* actual,
    const uint8* expected
)
{
    int mismatch_count = 0;
    int max_difference = 0;

    for (int i = 0; i < BLOCK_SIZE; ++i) {
        const int difference =
            static_cast<int>(actual[i]) - static_cast<int>(expected[i]);

        const int absolute_difference =
            difference < 0 ? -difference : difference;

        if (absolute_difference > max_difference) {
            max_difference = absolute_difference;
        }

        if (difference != 0) {
            if (mismatch_count < 12) {
                std::printf(
                    "%s mismatch at (row=%d, col=%d): "
                    "RVV=%u, scalar=%u, diff=%d\n",
                    name,
                    i / 8,
                    i % 8,
                    static_cast<unsigned>(actual[i]),
                    static_cast<unsigned>(expected[i]),
                    difference
                );
            }

            ++mismatch_count;
        }
    }

    std::printf(
        "%s: %d mismatches out of %d, max absolute difference = %d\n",
        name,
        mismatch_count,
        BLOCK_SIZE,
        max_difference
    );

    return mismatch_count;
}

} // namespace

int main()
{
    uint8 rgb[MCU_WIDTH * MCU_HEIGHT * RGB_CHANNELS];

    uint8 expected_y1[BLOCK_SIZE];
    uint8 expected_y2[BLOCK_SIZE];
    uint8 expected_y3[BLOCK_SIZE];
    uint8 expected_y4[BLOCK_SIZE];
    uint8 expected_cb[BLOCK_SIZE];
    uint8 expected_cr[BLOCK_SIZE];

    uint8 actual_y1[BLOCK_SIZE];
    uint8 actual_y2[BLOCK_SIZE];
    uint8 actual_y3[BLOCK_SIZE];
    uint8 actual_y4[BLOCK_SIZE];
    uint8 actual_cb[BLOCK_SIZE];
    uint8 actual_cr[BLOCK_SIZE];

    make_input(rgb);

    make_scalar_reference(
        rgb,
        expected_y1,
        expected_y2,
        expected_y3,
        expected_y4,
        expected_cb,
        expected_cr
    );

    rvv_jpge::jpeg_encoder encoder;

    // Keep RVV values as separate variables; do not make an array
    // of sizeless RVV vector types.
    vuint8m2_t y1_vector;
    vuint8m2_t y2_vector;
    vuint8m2_t y3_vector;
    vuint8m2_t y4_vector;
    vuint8m2_t cb_vector;
    vuint8m2_t cr_vector;

    const std::size_t vl = __riscv_vsetvl_e8m2(BLOCK_SIZE);

    if (vl != BLOCK_SIZE) {
        std::printf(
            "ERROR: requested VL=%d, but hardware provided VL=%zu\n",
            BLOCK_SIZE,
            vl
        );
        return 2;
    }

    // The source is one tightly packed 16x16 RGB MCU.
    // Each source row occupies 16 * 3 = 48 bytes.
    encoder.process_mcu_with_y_for_test(
        rgb,
        MCU_WIDTH * RGB_CHANNELS,
        &y1_vector,
        &y2_vector,
        &y3_vector,
        &y4_vector,
        &cb_vector,
        &cr_vector
    );

    __riscv_vse8_v_u8m2(actual_y1, y1_vector, vl);
    __riscv_vse8_v_u8m2(actual_y2, y2_vector, vl);
    __riscv_vse8_v_u8m2(actual_y3, y3_vector, vl);
    __riscv_vse8_v_u8m2(actual_y4, y4_vector, vl);
    __riscv_vse8_v_u8m2(actual_cb, cb_vector, vl);
    __riscv_vse8_v_u8m2(actual_cr, cr_vector, vl);

    int total_mismatches = 0;

    total_mismatches += compare_blocks("Y1", actual_y1, expected_y1);
    total_mismatches += compare_blocks("Y2", actual_y2, expected_y2);
    total_mismatches += compare_blocks("Y3", actual_y3, expected_y3);
    total_mismatches += compare_blocks("Y4", actual_y4, expected_y4);
    total_mismatches += compare_blocks("Cb", actual_cb, expected_cb);
    total_mismatches += compare_blocks("Cr", actual_cr, expected_cr);

    if (total_mismatches == 0) {
        std::puts("PASS: all six RVV MCU blocks match the scalar reference.");
        return 0;
    }

    std::printf(
        "FAIL: %d mismatches across the six MCU blocks.\n",
        total_mismatches
    );
    return 1;
}
