
#include <riscv_vector.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "jpge.h"

namespace jpge {
    void DCT2D(std::int32_t* p);
}

namespace {

using uint8 = std::uint8_t;
using int32 = std::int32_t;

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

// Scalar RGB -> YCbCr conversion.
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
    for (int y = 0; y < MCU_HEIGHT; ++y) {
        for (int x = 0; x < MCU_WIDTH; ++x) {
            uint8* pixel =
                rgb + (y * MCU_WIDTH + x) * RGB_CHANNELS;

            pixel[0] = static_cast<uint8>((17 * x + 11 * y + 23) & 255);
            pixel[1] = static_cast<uint8>((7 * x + 19 * y + 91) & 255);
            pixel[2] = static_cast<uint8>((13 * x + 5 * y + 157) & 255);
        }
    }
}

// Builds the six scalar pixel blocks before DCT.
void make_scalar_reference(
    const uint8* rgb,
    uint8* y1,
    uint8* y2,
    uint8* y3,
    uint8* y4,
    uint8* cb,
    uint8* cr
)
{
    uint8 y_pixels[MCU_HEIGHT][MCU_WIDTH];
    uint8 cb_pixels[MCU_HEIGHT][MCU_WIDTH];
    uint8 cr_pixels[MCU_HEIGHT][MCU_WIDTH];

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

    // Four Y blocks: top-left, top-right, bottom-left, bottom-right.
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int index = y * 8 + x;

            y1[index] = y_pixels[y][x];
            y2[index] = y_pixels[y][x + 8];
            y3[index] = y_pixels[y + 8][x];
            y4[index] = y_pixels[y + 8][x + 8];
        }
    }

    // Scalar H2V2 chroma subsampling.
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

            cb[y * 8 + x] =
                static_cast<uint8>((cb_sum + bias) >> 2);

            cr[y * 8 + x] =
                static_cast<uint8>((cr_sum + bias) >> 2);
        }
    }
}

// Converts pixel values to signed samples and runs scalar DCT.
void make_scalar_dct_block(
    const uint8* pixels,
    int32* coefficients
)
{
    for (int i = 0; i < BLOCK_SIZE; ++i) {
        coefficients[i] =
            static_cast<int32>(pixels[i]) - 128;
    }

    jpge::DCT2D(coefficients);
}

int compare_blocks(
    const char* name,
    const int32* actual,
    const int32* expected
)
{
    int mismatch_count = 0;
    int max_difference = 0;

    for (int i = 0; i < BLOCK_SIZE; ++i) {
        const int difference = actual[i] - expected[i];
        const int absolute_difference =
            difference < 0 ? -difference : difference;

        max_difference =
            std::max(max_difference, absolute_difference);

        if (difference != 0) {
            if (mismatch_count < 12) {
                std::printf(
                    "%s mismatch at (row=%d, col=%d): "
                    "RVV=%d, scalar=%d, diff=%d\n",
                    name,
                    i / 8,
                    i % 8,
                    actual[i],
                    expected[i],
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

    // Scalar pixel blocks before DCT.
    uint8 pixels_y1[BLOCK_SIZE];
    uint8 pixels_y2[BLOCK_SIZE];
    uint8 pixels_y3[BLOCK_SIZE];
    uint8 pixels_y4[BLOCK_SIZE];
    uint8 pixels_cb[BLOCK_SIZE];
    uint8 pixels_cr[BLOCK_SIZE];

    // Scalar DCT coefficients.
    int32 expected_y1[BLOCK_SIZE];
    int32 expected_y2[BLOCK_SIZE];
    int32 expected_y3[BLOCK_SIZE];
    int32 expected_y4[BLOCK_SIZE];
    int32 expected_cb[BLOCK_SIZE];
    int32 expected_cr[BLOCK_SIZE];

    // RVV-integrated DCT coefficients.
    int32 actual_y1[BLOCK_SIZE];
    int32 actual_y2[BLOCK_SIZE];
    int32 actual_y3[BLOCK_SIZE];
    int32 actual_y4[BLOCK_SIZE];
    int32 actual_cb[BLOCK_SIZE];
    int32 actual_cr[BLOCK_SIZE];

    make_input(rgb);

    // Build scalar MCU blocks.
    make_scalar_reference(
        rgb,
        pixels_y1,
        pixels_y2,
        pixels_y3,
        pixels_y4,
        pixels_cb,
        pixels_cr
    );

    // Apply scalar DCT to all six blocks.
    make_scalar_dct_block(pixels_y1, expected_y1);
    make_scalar_dct_block(pixels_y2, expected_y2);
    make_scalar_dct_block(pixels_y3, expected_y3);
    make_scalar_dct_block(pixels_y4, expected_y4);
    make_scalar_dct_block(pixels_cb, expected_cb);
    make_scalar_dct_block(pixels_cr, expected_cr);

    // Run the integrated RVV MCU -> DCT pipeline.
    rvv_jpge::jpeg_encoder encoder;

    encoder.process_mcu_with_dct_for_test(
        rgb,
        MCU_WIDTH * RGB_CHANNELS,
        actual_y1,
        actual_y2,
        actual_y3,
        actual_y4,
        actual_cb,
        actual_cr
    );

    // Compare all six blocks.
    int total_mismatches = 0;

    total_mismatches += compare_blocks("Y1", actual_y1, expected_y1);
    total_mismatches += compare_blocks("Y2", actual_y2, expected_y2);
    total_mismatches += compare_blocks("Y3", actual_y3, expected_y3);
    total_mismatches += compare_blocks("Y4", actual_y4, expected_y4);
    total_mismatches += compare_blocks("Cb", actual_cb, expected_cb);
    total_mismatches += compare_blocks("Cr", actual_cr, expected_cr);

    if (total_mismatches == 0) {
        std::puts(
            "PASS: all six integrated RVV MCU DCT blocks "
            "match the scalar reference."
        );
        return 0;
    }

    std::printf(
        "FAIL: %d mismatches across the six MCU DCT blocks.\n",
        total_mismatches
    );

    return 1;
}
