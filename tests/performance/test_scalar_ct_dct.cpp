#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "jpge_internal_modules.h"

namespace {
constexpr std::size_t BLOCK_SIZE = 8;
constexpr std::size_t BLOCKS = 10000;
constexpr std::size_t PIXELS = BLOCK_SIZE * BLOCK_SIZE;
using PixelBlock = std::array<std::uint8_t, PIXELS>;
using RgbImage = std::array<std::uint8_t, BLOCKS * PIXELS * 3>;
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





int main(int argc, char* argv[]) {
    RgbImage rgb{}, ycbcr{};
    PixelBlock y{}, cb{}, cr{};
    std::uint64_t checksum = 0;

    for (std::size_t i = 0; i < PIXELS * BLOCKS; i++) {
        rgb[i * 3 + 0] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        rgb[i * 3 + 1] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        rgb[i * 3 + 2] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }


    if (argc > 1 && std::strcmp(argv[1], "--input-only") == 0) {
        return 0;
    }

    for (std::size_t i = 0; i < BLOCKS; i++) {

        jpge::RGB_to_YCC(ycbcr.data() + i * PIXELS * 3, rgb.data() + i * PIXELS * 3, static_cast<int>(PIXELS));
        std::size_t offset = PIXELS * 3 * i;
        for (std::size_t j = 0; j < PIXELS; ++j) {
            y[j] = ycbcr[offset + j * 3 + 0];
            cb[j] = ycbcr[offset + j * 3 + 1];
            cr[j] = ycbcr[offset + j * 3 + 2];
        }

        CoefficientBlock y_coefficients{}, cb_coefficients{}, cr_coefficients{};
        transform_scalar(y, y_coefficients);
        transform_scalar(cb, cb_coefficients);
        transform_scalar(cr, cr_coefficients);
        checksum = accumulate_checksum(y_coefficients, cb_coefficients, cr_coefficients, checksum);
    }
    std::printf("checksum: %llu\n", static_cast<unsigned long long>(checksum));
    return 0;
}