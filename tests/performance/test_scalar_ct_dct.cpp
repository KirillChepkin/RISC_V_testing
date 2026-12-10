#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "jpge_internal_modules.h"

namespace {
constexpr std::size_t BLOCK_SIZE = 8;
constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;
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

void transform_scalar(const PixelBlock& source, CoefficientBlock& coefficients)
{
    for (std::size_t i = 0; i < PIXELS; ++i) {
        coefficients[i] = static_cast<std::int32_t>(source[i]) - 128;
    }
    jpge::DCT2D(coefficients.data());
}
}

int main()
{
    PixelBlock red{}, green{}, blue{};

    for (std::size_t i = 0; i < PIXELS; ++i) {
        red[i] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        green[i] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        blue[i] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }


    RgbImage rgb{}, ycbcr{};
    for (std::size_t i = 0; i < PIXELS; ++i) {
        rgb[i * 3 + 0] = red[i];
        rgb[i * 3 + 1] = green[i];
        rgb[i * 3 + 2] = blue[i];
    }

    jpge::RGB_to_YCC(ycbcr.data(), rgb.data(), static_cast<int>(PIXELS));

    PixelBlock y{}, cb{}, cr{};
    for (std::size_t i = 0; i < PIXELS; ++i) {
        y[i] = ycbcr[i * 3 + 0];
        cb[i] = ycbcr[i * 3 + 1];
        cr[i] = ycbcr[i * 3 + 2];
    }

    CoefficientBlock y_coefficients{}, cb_coefficients{}, cr_coefficients{};
    transform_scalar(y, y_coefficients);
    transform_scalar(cb, cb_coefficients);
    transform_scalar(cr, cr_coefficients);

    print_block("Y DCT coefficients", y_coefficients);
    print_block("Cb DCT coefficients", cb_coefficients);
    print_block("Cr DCT coefficients", cr_coefficients);
    return 0;
}
