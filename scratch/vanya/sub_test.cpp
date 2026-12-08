#include <cassert>
#include <array>
#include <cstdint>
#include <iostream>
#include <riscv_vector.h>
#include "jpge.h"

void test_H1V2() {
    std::array<uint8_t, 64> input1{};
    std::array<uint8_t, 64> input2{};
    std::array<uint8_t, 64> expected{};
    std::array<uint8_t, 64> actual{};

    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input1[y * 8 + x] = y * 20 + x;
            input2[y * 8 + x] = 150 + y * 10 + x;
        }
    }

    for (size_t y = 0; y < 4; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            expected[y * 8 + x] =
                (input1[2 * y * 8 + x] +
                 input1[(2 * y + 1) * 8 + x]) / 2;

            expected[(y + 4) * 8 + x] =
                (input2[2 * y * 8 + x] +
                 input2[(2 * y + 1) * 8 + x]) / 2;
        }
    }

    vuint8m2_t block1 = __riscv_vle8_v_u8m2(input1.data(), 64);
    vuint8m2_t block2 = __riscv_vle8_v_u8m2(input2.data(), 64);

    vuint8m2_t result;

    rvv_jpge::jpeg_compressor compressor;
    compressor.subsample_and_merge_H1V2(block1, block2, &result);

    __riscv_vse8_v_u8m2(actual.data(), result, 64);

    for (size_t i = 0; i < 64; ++i) {
        if (actual[i] != expected[i]) {
            std::cerr << "Mismatch at index " << i
                      << ": expected " << static_cast<int>(expected[i])
                      << ", got " << static_cast<int>(actual[i])
                      << '\n';
            assert(false);
        }
    }

    std::cout << "H1V2 test passed\n";
}

int main() {
    test_H1V2();
    return 0;
}