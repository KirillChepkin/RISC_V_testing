#include <gtest/gtest.h>
#include <riscv_vector.h>
#include <array>
#include <cstdint>

TEST(SubsamplingTest, H1V2_Basic) {
    std::array<uint8_t, 64> input1{};
    std::array<uint8_t, 64> input2{};
    std::array<uint8_t, 64> expected{};

    // Заполняем первый блок.
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input1[y * 8 + x] = static_cast<uint8_t>(y * 20 + x);
        }
    }

    // Заполняем второй блок другими значениями.
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input2[y * 8 + x] = static_cast<uint8_t>(150 + y * 10 + x);
        }
    }

    // Эталонный результат.
    for (size_t y = 0; y < 4; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            expected[y * 8 + x] =
                (input1[(2 * y) * 8 + x] +
                 input1[(2 * y + 1) * 8 + x]) / 2;

            expected[(y + 4) * 8 + x] =
                (input2[(2 * y) * 8 + x] +
                 input2[(2 * y + 1) * 8 + x]) / 2;
        }
    }

    // Загружаем входные блоки.
    vuint8m2_t block1 = __riscv_vle8_v_u8m2(input1.data(), 64);
    vuint8m2_t block2 = __riscv_vle8_v_u8m2(input2.data(), 64);

    vuint8m2_t result;

    jpeg_compressor compressor;
    compressor.subsample_and_merge_H1V2(block1, block2, &result);

    // Сохраняем результат.
    std::array<uint8_t, 64> actual{};
    __riscv_vse8_v_u8m2(actual.data(), result, 64);

    EXPECT_EQ(actual, expected);
}
